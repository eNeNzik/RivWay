#include "PadGameMode.h"
#include "DriveLobby.h"
#include "RoadGame.h"
#include "SprintPhysics.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "RivSurfaceTile.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "EngineUtils.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "PadLayout.h"
#include "Pavement.h"
#include "StreamAhead.h"
#include "ContentStreaming.h"
#include "RenderAssetUpdate.h"
#include "Engine/Texture2D.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "OnlineSubsystem.h"
#include "Interfaces/OnlineIdentityInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogRivWayBot, Log, All);
DEFINE_LOG_CATEGORY_STATIC(LogRivWayDrive, Log, All);

namespace
{
template<class T> T* AddPart(USceneComponent* Parent)
{
    AActor* Owner = Parent->GetOwner();
    T* Part = NewObject<T>(Owner);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetupAttachment(Parent);
    Owner->AddInstanceComponent(Part);
    return Part;
}

struct FPadBuilder
{
    UStaticMesh* Meshes[4] = {
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"))
    };
    UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    TMap<uint32, UMaterialInstanceDynamic*> Paint;

    void Body(USceneComponent* Parent,bool Blue=false)
    {
        auto* BodyMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Models/Vehicles/SM_Sprint.SM_Sprint"));
        if(!ensure(BodyMesh)) return;
        auto* M=AddPart<UStaticMeshComponent>(Parent);
        M->SetStaticMesh(BodyMesh);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCanEverAffectNavigation(false);
        const TMap<FName,uint32> Colors={{TEXT("Paint"),Blue?0x168affu:0xff6219u},
            {TEXT("Glass"),0x243951},{TEXT("Trim"),0x141e28},{TEXT("Lamp"),0xff1334},{TEXT("Ice"),0xf1faff}};
        for(const auto& Pair:Colors)
        {
            const int Index=M->GetMaterialIndex(Pair.Key);
            if(!ensure(Index>=0)) continue;
            const auto C=Pair.Value;
            auto* Mat=UMaterialInstanceDynamic::Create(Base,M);
            Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(C>>16,(C>>8)&255,C&255)));
            M->SetMaterial(Index,Mat);
        }
        M->RegisterComponent();
    }

    void Put(USceneComponent* Parent, const RivWay::Part& P)
    {
        UStaticMesh* Mesh = Meshes[P.kind];
        if (!ensure(Mesh)) return;
        auto* M = AddPart<UStaticMeshComponent>(Parent);
        M->SetStaticMesh(Mesh);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetGenerateOverlapEvents(false);
        M->SetCanEverAffectNavigation(false);
        const FBoxSphereBounds B = Mesh->GetBounds();
        const FVector Scale = FVector(P.length,P.width,P.height)*50.0 / B.BoxExtent;
        const FRotator R(P.pitch,P.yaw,P.roll);
        M->SetRelativeScale3D(Scale);
        M->SetRelativeLocationAndRotation(FVector(P.x,P.y,P.z)*100.0 - R.RotateVector(B.Origin*Scale),R);
        if (Base)
        {
            auto*& Mat = Paint.FindOrAdd(P.rgb);
            if (!Mat)
            {
                Mat = UMaterialInstanceDynamic::Create(Base,Parent->GetOwner());
                const FColor C((P.rgb >> 16)&255,(P.rgb >> 8)&255,P.rgb&255);
                Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(C));
            }
            M->SetMaterial(0,Mat);
        }
        M->RegisterComponent();
    }
};
}

ARivPad::ARivPad()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostUpdateWork;
    auto* Base=CreateDefaultSubobject<USceneComponent>(TEXT("Pad"));
    SetRootComponent(Base);
    Base->SetMobility(EComponentMobility::Static);
    auto* Sky=CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
    Sky->SetupAttachment(Base);
    auto* Sun=CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(Base);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetRelativeRotation(FRotator(-33.5,-46.5,0));
    Sun->SetIntensity(5.34f);
    Sun->SetLightColor(FLinearColor(1.f,.865f,.715f));
    Sun->SetLightSourceAngle(1.67f);
    Sun->SetLightSourceSoftAngle(.42f);
    Sun->SetDynamicShadowCascades(4);
    Sun->SetCascadeDistributionExponent(2.7f);
    Sun->SetShadowBias(.43f);
    Sun->SetShadowSlopeBias(.49f);
    Sun->SetCascadeTransitionFraction(.21f);
    Sun->SetShadowDistanceFadeoutFraction(.21f);
    Sun->SetVolumetricScatteringIntensity(1.27f);
    Sun->ContactShadowLengthInWS=true;
    Sun->ContactShadowLength=22.f;
    Sun->ContactShadowCastingIntensity=.65f;
    Sun->SetAtmosphereSunLight(true);
    auto* Fill=CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
    Fill->SetupAttachment(Base);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(.78f);
    Fill->SetLowerHemisphereColor(FLinearColor(.036f,.032f,.026f));
    auto* Haze=CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
    Haze->SetupAttachment(Base);
    Haze->SetFogDensity(.012f);
    Haze->SetFogHeightFalloff(.003f);
    Haze->SetSecondFogDensity(.014f);
    Haze->SetSecondFogHeightFalloff(.129f);
    Haze->SetSecondFogHeightOffset(-1400.f);
    Haze->SetStartDistance(5400);
    Haze->SetFogMaxOpacity(.798f);
    Haze->SetFogInscatteringColor(FLinearColor(.328f,.48f,.593f));
    Haze->SetDirectionalInscatteringStartDistance(6800.f);
    Haze->SetDirectionalInscatteringExponent(8.5f);
    Haze->SetDirectionalInscatteringColor(FLinearColor(.43f,.31f,.187f));
    Haze->SetVolumetricFog(true);
    Haze->SetVolumetricFogStartDistance(0.f);
    Haze->SetVolumetricFogNearFadeInDistance(870.f);
    Haze->SetVolumetricFogDistance(19100.f);
    Haze->SetVolumetricFogScatteringDistribution(.47f);
    Haze->SetVolumetricFogExtinctionScale(.69f);
    Haze->SetVolumetricFogAlbedo(FColor(216,228,239));

    auto* Film=CreateDefaultSubobject<UPostProcessComponent>(TEXT("Daylight"));
    Film->SetupAttachment(Base);
    Film->bUnbound=true;
    SceneFilm=Film;
    auto& Image=Film->Settings;
    Image.bOverride_AmbientOcclusionIntensity=true;
    Image.AmbientOcclusionIntensity=.94f;
    Image.bOverride_AmbientOcclusionRadiusInWS=true;
    Image.AmbientOcclusionRadiusInWS=1;
    Image.bOverride_AmbientOcclusionRadius=true;
    Image.AmbientOcclusionRadius=96.f;
    Image.bOverride_AmbientOcclusionBias=true;
    Image.AmbientOcclusionBias=1.81f;
    Image.bOverride_AmbientOcclusionPower=true;
    Image.AmbientOcclusionPower=1.36f;
    Image.bOverride_AmbientOcclusionFadeDistance=true;
    Image.AmbientOcclusionFadeDistance=11200.f;
    Image.bOverride_AmbientOcclusionFadeRadius=true;
    Image.AmbientOcclusionFadeRadius=3600.f;
    Image.bOverride_MotionBlurAmount=true;
    Image.bOverride_MotionBlurMax=true;
    Image.bOverride_MotionBlurTargetFPS=true;
    Image.MotionBlurTargetFPS=60;
    Image.MotionBlurAmount=Image.MotionBlurMax=0.f;
    Image.bOverride_AmbientOcclusionQuality=true;
    Image.AmbientOcclusionQuality=78.f;
    Image.bOverride_VignetteIntensity=true;
    Image.VignetteIntensity=.26f;
    Image.bOverride_BloomIntensity=true;
    Image.BloomIntensity=.24f;
    Image.bOverride_BloomThreshold=true;
    Image.BloomThreshold=1.04f;
}
namespace
{
// A new start can show the road before a large procedural level has
// made it through the streamer's first component update. Request only
// the loaded, shared driving surfaces. Their requests overlap the other
// startup work. The residency hint expires on its own within two seconds.
using FStartMaps=TArray<UTexture2D*,TInlineAllocator<24>>;
void PrimeRoadSurface(FStartMaps* Initial=nullptr)
{
    if(!FApp::CanEverRender() || !IStreamingManager::Get().IsTextureStreamingEnabled() ||
       IsAssetStreamingSuspended()) return;
    constexpr const TCHAR* Layers[]={
        TEXT("Haven_Asphalt_Base"),TEXT("Haven_Asphalt_N"),TEXT("Haven_Asphalt_ORM"),
        TEXT("Haven_Racing_Base"),TEXT("Haven_Racing_N"),TEXT("Haven_Racing_ORM"),
        TEXT("RoadWear_N"),TEXT("RoadWear_ORM"),TEXT("Aggregate_N"),TEXT("Aggregate_ORM"),
        TEXT("Botany"),TEXT("Botany_N"),TEXT("Crowns"),TEXT("Meadow"),TEXT("Twill"),
        TEXT("Haven_Apron_Base"),TEXT("Haven_Apron_N"),TEXT("Haven_Apron_ORM"),
        TEXT("Trim_ORM"),TEXT("Hide_N"),TEXT("Lacquer_N")
    };
    int32 Requested=0,Wanted=0;
    for(const TCHAR* Layer:Layers)
    {
        const FString Path=FString::Printf(TEXT("/Game/World/Surfaces/T_%s.T_%s"),Layer,Layer);
        auto* Map=FindObject<UTexture2D>(nullptr,*Path);
        if(!Map || !Map->IsStreamable() || !Map->RenderResourceSupportsStreaming()) continue;
        const auto State=Map->GetStreamableResourceState();
        if(State.bSupportsVirtualStreaming || State.NumResidentLODs>=State.NumNonOptionalLODs) continue;
        ++Wanted;
        Map->SetForceMipLevelsToBeResident(2.f);
        if(Initial) Initial->Add(Map);
        if(!Map->HasPendingInitOrStreaming() && Map->GetResource() &&
           Map->StreamIn(State.NumNonOptionalLODs,true)) ++Requested;
    }
    if(Wanted) UE_LOG(LogTemp,Display,TEXT("RivWay road prefetch | cold=%d requested=%d"),Wanted,Requested);
}
}

void ARivPad::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Controller=GetWorld()->GetFirstPlayerController();
    if(!Controller || !Controller->GetViewTarget()) return;
    WindTime+=DeltaSeconds;
    if(const auto* Driver=Cast<APadCar>(Controller->GetPawn()); Driver && Driver->Game)
    {
        if(Driver->Lobby) WindTime=Driver->Lobby->SceneTime(WindTime);
        const auto Picture=Driver->Game->Picture();
        ReflectionQuality=Picture.water;
        SetGraphics(Picture.distance,Driver->Game->bOptimizeRendering);
        if(Controller->PlayerCameraManager && !Driver->Game->InGarage())
            UpdateCanopy(Driver->Game->UsesShotCamera() ? Driver->Game->ShotEye :
                         Controller->PlayerCameraManager->GetCameraLocation());
        UpdateWeather(*Driver,*Controller,DeltaSeconds,Picture.distance);
        // Use the common phase online. Locally integrate gusts without
        // snapping the blades to a new angle each time the wind changes.
        if(Driver->Lobby && Driver->Lobby->Other()) RotorTime=WindTime;
        else if(WindScale>0.f) RotorTime+=DeltaSeconds*std::sqrt(AirFlow);
        AnimateAir(*Driver,*Controller,DeltaSeconds,Picture.distance);
        auto Sample=Driver->State;
        const RivWay::Point Here{Sample.x,Sample.y};
        const bool Driving=Driver->Game->Page==ERivPage::Road;
        if(Driving && !bHadStreamPoint) PrimeRoadSurface();
        // The repeatable gallery drive is kinematic. Measure its travel
        // between frames, excluding cuts between stations.
        if(Driving && Driver->Game->bDemo && bHadStreamPoint && DeltaSeconds>.0001f && Sample.speed==0.)
        {
            const double Step=(Here-StreamPoint).length();
            if(Step<10.) Sample.speed=FMath::Min(Step/DeltaSeconds,128.);
        }
        // Scene colour is integrated before the native marker layer and Canvas.
        // Never smear paused menus, the map, a stationary camera or vehicle cuts.
        const auto& Game=*Driver->Game;
        const bool Travel=Driving && !Game.bWorldPaused && !Game.Photo.active && !Game.Run.crash.Active()
            && Game.Run.phase!=RivWay::Phase::Intro && !Game.bInspectDepth && Game.CameraMode!=2;
        const RivWay::DriveLight::Exposure Exposure(Sample.speed,Game.MotionStrength,Travel);
        SceneFilm->Settings.MotionBlurAmount=float(Exposure.amount);
        SceneFilm->Settings.MotionBlurMax=float(Exposure.maximum);
        StreamPoint=Here;
        bHadStreamPoint=Driving;
        if(Driving && FMath::Abs(Sample.speed)>3. && IStreamingManager::Get().IsTextureStreamingEnabled())
        {
            int32 Width=0,Height=0;
            Controller->GetViewportSize(Width,Height);
            const float Lens=Controller->PlayerCameraManager ? Controller->PlayerCameraManager->GetFOVAngle() : 74.f;
            const float Pixels=float(Width)/FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Lens,29.f,135.f)*.5f));
            if(Width>0 && Height>0) for(const auto& Ahead:RivWay::Graphics::Predict(Sample))
            {
                if(Ahead.weight==0.f) continue;
                const auto At=Ahead.position;
                const FVector View(At.x*100.,At.y*100.,RivWay::Surface(At,Ahead.main)*100.+166.);
                // Secondary one-frame views. They cannot replace the actual
                // camera or stay resident after a reverse or map teleport.
                IStreamingManager::Get().AddViewInformation(View,float(Width),Pixels,Ahead.weight,
                                                             false,0.f,nullptr,GetWorld());
            }
        }
    }
    UpdateWind();
    ReflectScene(DeltaSeconds,*Controller);
    ClimateTime-=DeltaSeconds;
    if(ClimateTime>0.) return;
    ClimateTime=.23;
    const FVector Eye=Controller->PlayerCameraManager ?
        Controller->PlayerCameraManager->GetCameraLocation() : Controller->GetViewTarget()->GetActorLocation();
    const auto [X,Y]=RivWay::Plan({Eye.X*.01,Eye.Y*.01});
    const double Lowlands=RivWay::Smooth((X-930)/180);
    const double Water=RivWay::Smooth(1-RivWay::LakeDistance({Eye.X*.01,Eye.Y*.01})/2080);
    const double Open=FMath::Max(Lowlands*RivWay::Smooth((866-Y)/105),Water*.78);
    auto* Fog=FindComponentByClass<UExponentialHeightFogComponent>();
    const double Height=Eye.Z*.01-RivWay::Elevation({Eye.X*.01,Eye.Y*.01});
    const double Aerial=RivWay::Smooth((Height-75)/215);
    Fog->SetFogDensity(float((.0119-.0061*Open)*(1-.59*Aerial)*FogMultiplier));
    // Keep the upper spans' silhouettes on the ground as F4 pulls back.
    const bool OverJunction=Height>68 &&
        (RivWay::Point{Eye.X*.01,Eye.Y*.01}-RivWay::CityHub).length()<1550;
    auto* Sun=FindComponentByClass<UDirectionalLightComponent>();
    Sun->SetDynamicShadowDistanceMovableLight(OverJunction ? 145000.f : 26900.f);
}
void ARivPad::OnConstruction(const FTransform& Xform)
{
    Super::OnConstruction(Xform);
    FPadBuilder B;
    CanopyField.Reset();
    RoadMaterials.Reset();
    SeaMaterials.Reset();
    BuildSky(B.Meshes[3]);
    BuildSurface(B.Base);
    // Overlap the first asphalt reads with the assembly of the roadside
    // kits. Editor previews and commandlets do not need this request.
    if(GetWorld() && GetWorld()->IsGameWorld()) PrimeRoadSurface();
    const bool Physics=FParse::Param(FCommandLine::Get(),TEXT("RivWayChaos"));
    TMap<uint32,UInstancedStaticMeshComponent*> Groups;
    RivWay::BuildPad([&](const RivWay::Part& P){
        if(P.physicsOnly && !Physics) return;
        const bool Small=P.height<1.5 && P.length<20;
        // Keep the junction markings and supports visible in a flyover.
        const RivWay::Point Pos{P.x,P.y};
        const bool Junction=(Pos-RivWay::CityHub).length()<775 ||
            (Pos-RivWay::MapPosition(527,112)).length()<385;
        auto*& Group=Groups.FindOrAdd((uint32(Junction)<<30)|(uint32(Small)<<29)|(uint32(P.barrier)<<28)|(uint32(P.physicsOnly)<<27)|(uint32(P.kind)<<24)|P.rgb);
        auto* Mesh=B.Meshes[P.kind];
        if(!Group)
        {
            Group=NewObject<UInstancedStaticMeshComponent>(this);
            Group->CreationMethod=EComponentCreationMethod::UserConstructionScript;
            Group->SetupAttachment(GetRootComponent());
            Group->SetMobility(EComponentMobility::Static);
            Group->SetStaticMesh(Mesh);
            if(Junction)
            {
                Group->SetCullDistances(185000,210000);
                Group->SetCastShadow(!Small);
            }
            else if(Small)
            {
                Group->SetCullDistances(27000,32000);
                Group->SetCastShadow(false);
            }
            else if(P.length<100)
            {
                Group->SetCullDistances(100000,120000);
            }
            else Group->SetCastShadow(false);
            if(P.physicsOnly)
            {
                Group->SetHiddenInGame(true);
                Group->SetVisibility(false);
                Group->SetCastShadow(false);
            }
            if(Physics && P.barrier) Group->SetCollisionProfileName(TEXT("BlockAll"));
            else Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Group->SetGenerateOverlapEvents(false);
            Group->SetCanEverAffectNavigation(false);
            auto* Mat=UMaterialInstanceDynamic::Create(B.Base,Group);
            Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(P.rgb>>16,(P.rgb>>8)&255,P.rgb&255)));
            Group->SetMaterial(0,Mat);
        }
        const auto Bounds=Mesh->GetBounds();
        const FVector Scale=FVector(P.length,P.width,P.height)*50/Bounds.BoxExtent;
        const FRotator Rot(P.pitch,P.yaw,P.roll);
        Group->AddInstance(FTransform(Rot,FVector(P.x,P.y,P.z)*100-Rot.RotateVector(Bounds.Origin*Scale),Scale));
    },Physics);
    for(auto& Entry:Groups) Entry.Value->RegisterComponent();
    BuildScenery();
}
void ARivPad::BeginPlay()
{
    Super::BeginPlay();
    if(!FindComponentByClass<UProceduralMeshComponent>())
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> OldPad(this);
        for(auto* Component:OldPad) Component->DestroyComponent();
        OnConstruction(GetActorTransform());
    }
    FStartMaps Initial;
    PrimeRoadSurface(&Initial);
    // Warm the collision index before handing controls to the player.
    const auto& Fixtures=RivWay::RoadsideContact::World();
    UE_LOG(LogTemp,Display,TEXT("RivWay physical road spans | solids=%d corners=%d"),
           int(Fixtures.blocks.size()),int(RivWay::Intersection::Layout().links.size()));
    UE_LOG(LogTemp,Display,TEXT("RivWay driving surface | triangles=%d"),int(RivWay::Pavement::Mesh().faces.size()));
    BindWater();
    BindWind();
    // The two calibrated probes are filtered once, then blended in the
    // renderer without an expensive real-time sky capture every weather tick.
    if(auto* SkyLight=FindComponentByClass<USkyLightComponent>())
    {
        if(SkyLight->SourceType==SLS_CapturedScene) SkyLight->RecaptureSky();
    }
    // Both the island and the driver's saved graphics settings are ready here.
    // Build ground cover under the loading screen instead of on the first frame.
    GetWorld()->OnWorldBeginPlay.AddWeakLambda(this,[this]()
    {
        const auto* Controller=GetWorld()->GetFirstPlayerController();
        const auto* Driver=Controller ? Cast<APadCar>(Controller->GetPawn()) : nullptr;
        if(Driver && Driver->Game)
            SetGraphics(Driver->Game->Picture().distance,Driver->Game->bOptimizeRendering);
    });
    // Only the initial loading screen joins the outstanding transfers.
    // Driving, camera cuts and future departures from the garage never wait.
    if(Initial.Num() && !IsAssetStreamingSuspended())
    {
        const double Start=FPlatformTime::Seconds();
        int32 Ready=0;
        for(auto* Map:Initial)
        {
            Map->WaitForPendingInitOrStreaming();
            const auto State=Map->GetStreamableResourceState();
            if(State.NumResidentLODs>=State.NumNonOptionalLODs) ++Ready;
        }
        UE_LOG(LogTemp,Display,TEXT("RivWay road warmup | ready=%d/%d wait=%.2f ms"),
            Ready,Initial.Num(),1000.*(FPlatformTime::Seconds()-Start));
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay pad | partition=%d"),int(GetWorld()->GetWorldPartition()!=nullptr));
}

APadGameMode::APadGameMode()
{
    DefaultPawnClass = APadCar::StaticClass();
    HUDClass = APadHud::StaticClass();
}
void APadGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    if(FParse::Param(FCommandLine::Get(),TEXT("RivWayChaos")))
        DefaultPawnClass=ASprintPhysics::StaticClass();
    if(!TActorIterator<APlayerStart>(GetWorld())) GetWorld()->SpawnActor<APlayerStart>(FVector(-3400,0,100),FRotator::ZeroRotator);
}
APadCar::APadCar()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Chassis")));
    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
    Arm->SetupAttachment(GetRootComponent());
    Arm->TargetArmLength = 680;
    Arm->SetRelativeLocation(FVector(0,0,115));
    Arm->SetRelativeRotation(FRotator(-16,0,0));
    Arm->bDoCollisionTest = false;
    View = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    View->SetupAttachment(Arm, USpringArmComponent::SocketName);
    View->FieldOfView = 78;
}
void APadCar::BeginPlay()
{
    Super::BeginPlay();
    const auto* Args=FCommandLine::Get();
    bTestDrive=FParse::Param(Args,TEXT("RivWayTest"));
    bBotDrive=FParse::Param(Args,TEXT("RivWayBot"));
    bCapture=FParse::Param(Args,TEXT("RivWayCapture"));
    bLobbyTest=bCapture && FParse::Param(Args,TEXT("RivWayLobbyTest"));
    FString CameraName;
    const bool Inspect=bCapture && (FParse::Value(Args,TEXT("RivWayView="),CameraName) ||
        FParse::Param(Args,TEXT("RivWayAerial")) || FParse::Param(Args,TEXT("RivWayMap")) ||
        FParse::Param(Args,TEXT("RivWaySetup")) || bLobbyTest);
    if(!bTestDrive && !bBotDrive && !Inspect)
    {
        TestStart=SampleStart=FPlatformTime::Seconds();
        UpdateSteam();
        Game=MakeShared<FRivGame>();
        Game->Open(*this,bCapture);
        return;
    }
    FPadBuilder Builder;
    Builder.Body(GetRootComponent());
    BodyMesh=FindComponentByClass<UStaticMeshComponent>();
    FriendCar=GetWorld()->SpawnActor<AActor>();
    auto* FriendRoot=NewObject<USceneComponent>(FriendCar);
    FriendCar->SetRootComponent(FriendRoot);
    FriendCar->AddInstanceComponent(FriendRoot);
    FriendRoot->RegisterComponent();
    Builder.Body(FriendRoot,true);
    FriendCar->SetActorHiddenInGame(true);
    for(int32 I=0; I<4; ++I)
    {
        auto* Hub = AddPart<USceneComponent>(GetRootComponent());
        Hub->SetRelativeLocation(FVector((I<2 ? 50 : -50)*RivWay::Wheelbase,
            I%2 ? 79 : -79,100*RivWay::WheelRadius));
        Hub->RegisterComponent();
        Hubs.Add(Hub);
        auto* OtherHub=AddPart<USceneComponent>(FriendRoot);
        OtherHub->SetRelativeLocation(Hub->GetRelativeLocation());
        OtherHub->RegisterComponent();
        FriendHubs.Add(OtherHub);
    }
    RivWay::BuildCar([&](const RivWay::Part& P)
    {
        if(P.hub<0) return;
        Builder.Put(Hubs[P.hub].Get(),P);
        Builder.Put(FriendHubs[P.hub].Get(),P);
    });
    if (bBotDrive)
    {
        const auto start = RivWay::Nearest(RivWay::Lake, -1, true);
        State.Recover(start);
        State.heading = start.dir.heading();
        UE_LOG(LogRivWayBot, Display, TEXT("START route=lakeside_coast target_m=1000"));
    }
    FString Spot;
    if(bCapture && FParse::Value(FCommandLine::Get(),TEXT("RivWayView="),Spot))
    {
        RivWay::Point P{};
        if(Spot==TEXT("ridge")) P=RivWay::MapPosition(320,288);
        if(Spot==TEXT("junction")) P=RivWay::MapPosition(592,664);
        if(Spot==TEXT("farm")) P=RivWay::MapPosition(1220,455);
        if(Spot==TEXT("canyon")) P=RivWay::MapPosition(861,162);
        if(Spot==TEXT("forest")) P=RivWay::MapPosition(611,543);
        if(Spot==TEXT("lake")) P=RivWay::MapPosition(421,191);
        if(Spot==TEXT("tunnel")) P=RivWay::MapPosition(563,405);
        if(Spot==TEXT("circle")) P=RivWay::MapPosition(952,389);
        if(Spot==TEXT("lakecircle")) P=RivWay::MapPosition(504,256);
        if(Spot==TEXT("farmfork")) P=RivWay::MapPosition(1365,612.8);
        if(Spot==TEXT("isthmus")) P=RivWay::MapPosition(527,112);
        if(Spot==TEXT("westcoast")) P=RivWay::MapPosition(69,470);
        if(Spot==TEXT("westportal")) P=RivWay::MapPosition(94,495.56);
        if(Spot==TEXT("clover") || Spot==TEXT("stack")) P=RivWay::CityHub+RivWay::Point{0,RivWay::DeckOffset};
        if(Spot==TEXT("underpass")) P=RivWay::MapPosition(1089.5,212);
        if(Spot==TEXT("flyover")) P=RivWay::MapPosition(1086,197.5);
        if(Spot==TEXT("summit")) P=RivWay::MapPosition(399,366);
        if(Spot==TEXT("passportal")) P=RivWay::MapPosition(491,254);
        State.Recover(RivWay::Nearest(P));
        if(Spot==TEXT("tunnel")) State.heading=(RivWay::MapPosition(588,395)-RivWay::Point{State.x,State.y}).heading();
        if(Spot==TEXT("passportal")) State.heading=RivWay::Nearest(P).facing(RivWay::Pi);
        if(Spot==TEXT("underpass")) State.heading=-RivWay::Pi*.5;
        if(Spot==TEXT("westportal")) State.heading=RivWay::Nearest(P).facing(0);
        if(Spot==TEXT("summit")) State.heading=RivWay::Nearest(P).facing(RivWay::Pi);
        if(Spot==TEXT("lake")) State.heading=(RivWay::Lake-RivWay::Point{State.x,State.y}).heading();
        bHighView=FParse::Param(FCommandLine::Get(),TEXT("RivWayHigh"));
    }
    SyncPose();
    TestStart=SampleStart=FPlatformTime::Seconds();
    UE_LOG(LogRivWayDrive,Display,TEXT("START mode=%s road_segments=%d hubs=%d"),
        bBotDrive ? TEXT("bot") : bTestDrive ? TEXT("test") : bCapture ? TEXT("capture") : TEXT("drive"),
        int(RivWay::Roads().size()),Hubs.Num());
    UpdateSteam();
}
void APadCar::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Game) { Game->Close(*this); Game.Reset(); }
    UE_LOG(LogRivWayDrive,Display,TEXT("END x=%.1f y=%.1f speed_kmh=%.1f"),State.x,State.y,State.speed*3.6);
    Lobby.Reset();
    if (IsValid(FriendCar)) FriendCar->Destroy();
    Super::EndPlay(Reason);
}
void APadCar::UpdateSteam()
{
    IOnlineSubsystem* Service = IOnlineSubsystem::Get();
    const bool bSteam = Service && Service->GetSubsystemName() == FName(TEXT("STEAM"));
    const IOnlineIdentityPtr Identity = bSteam ? Service->GetIdentityInterface() : nullptr;
    const FUniqueNetIdPtr Account = Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
    const bool bValid = Account.IsValid() && Account->IsValid();
    const bool bOnline = bValid && Identity->GetLoginStatus(0)==ELoginStatus::LoggedIn;
    const FString App = bSteam ? Service->GetAppId() : FString();
    if (UntilSteamCheck == 0.0 || bOnline != bSteamLoggedIn || App != SteamApp)
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay Steam | provider=%s app=%s logged_in=%d valid_id=%d"),
            bSteam ? TEXT("Steam") : TEXT("offline"), App.IsEmpty() ? TEXT("none") : *App,
            static_cast<int32>(bOnline), static_cast<int32>(bValid));
    }
    SteamApp = App;
    bSteamLoggedIn = bOnline;
    if (bOnline && !Lobby) Lobby=MakeShared<FDriveLobby>();
    if (!bOnline) Lobby.Reset();
    UntilSteamCheck = 1.0;
}
namespace
{
bool CheckPavement(UWorld* World,AActor* Driver)
{
    using namespace RivWay;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(RivWayGround),true,Driver);
    int Samples=0,Misses=0,Errors=0;
    double Worst=0.;
    auto Probe=[&](Point P,bool Main)
    {
        const FVector At(P.x*100.,P.y*100.,Pavement::Height(P,Main)*100.);
        const FVector Z(0.,0.,82.);
        FHitResult Hit;
        ++Samples;
        if(!World->LineTraceSingleByChannel(Hit,At+Z,At-Z,ECC_Visibility,Params))
        {
            if(++Misses<=3) UE_LOG(LogTemp,Warning,TEXT("Missing pavement at %s"),*At.ToString());
            return;
        }
        const auto Error=FMath::Abs(At.Z-Hit.ImpactPoint.Z);
        Worst=FMath::Max(Worst,Error);
        if(Error>.75 && ++Errors<=3)
            UE_LOG(LogTemp,Warning,TEXT("Pavement height disagreement %s hit %.2f in %s"),
                *At.ToString(),Hit.ImpactPoint.Z,*GetNameSafe(Hit.GetComponent()));
    };
    for(const auto& S:Roads())
    {
        for(double Side:{-3.65,0.,3.65}) Probe(S.a+(S.b-S.a)*.417+S.dir.normal()*Side,S.main());
        if(const auto* Bay=ServiceAt(S))
            Pavement::Apron(S,Bay->side,[&](auto A,auto B,auto C) { Probe((A.p+B.p+C.p)*(1./3),S.main()); });
        Pavement::Entrance(S,[&](auto A,auto B,auto C) { Probe((A.p+B.p+C.p)*(1./3),S.main()); });
    }
    const bool OK=URivSurfaceTile::CheckRoadSurfaces(World) && Samples>60000 && !Misses && !Errors;
    UE_LOG(LogTemp,Display,TEXT("RivWay tyre traces %s | samples=%d missing=%d outside=%d max error=%.3f cm"),
           OK ? TEXT("PASS") : TEXT("FAIL"),Samples,Misses,Errors,Worst);
    return OK;
}
FVector RoadLocation(RivWay::Point P,double Lift=0,bool Main=false)
{
    return FVector(P.x,P.y,RivWay::Pavement::Height(P,Main)+Lift)*100;
}
FRotator RoadRotation(RivWay::Point P,double Yaw,bool Main=false)
{
    const auto G=RivWay::Pavement::Grade(P,Main);
    const RivWay::Point F{std::cos(Yaw),std::sin(Yaw)};
    return FRotationMatrix::MakeFromXZ(FVector(F.x,F.y,G.dot(F)),FVector(-G.x,-G.y,1)).Rotator();
}
}

void APadCar::SyncPose()
{
    constexpr double Deg = 180.0/RivWay::Pi;
    const RivWay::Point P{State.x,State.y};
    const FRotator Rotation=RoadRotation(P,State.heading,State.mainRoad);
    SetActorLocationAndRotation(RoadLocation(P,0,State.mainRoad),Rotation);
    if(BodyMesh) BodyMesh->SetRelativeRotation(FRotator(State.longitudinalG*1.65,0,-State.lateralG*2.1));
    for(int32 I=0; I<Hubs.Num(); ++I)
        Hubs[I]->SetRelativeRotation(FRotator(-Deg*State.wheelAngle,I<2 ? Deg*State.steer : 0,0));
    const auto* Other=FriendCar && Lobby ? Lobby->Other() : nullptr;
    if (FriendCar && FriendCar->IsHidden() == (Other!=nullptr)) FriendCar->SetActorHiddenInGame(!Other);
    if (Other)
    {
        const RivWay::Point Q{Other->x,Other->y};
        FriendCar->SetActorLocationAndRotation(RoadLocation(Q,0,Other->mainRoad),RoadRotation(Q,Other->heading,Other->mainRoad));
        for(int32 I=0; I<FriendHubs.Num(); ++I)
            FriendHubs[I]->SetRelativeRotation(FRotator(-Deg*Other->wheelAngle,I<2 ? Deg*Other->steer : 0,0));
    }
    const float Pace=FMath::Clamp(float(FMath::Abs(State.speed)/65),0.f,1.f);
    if(Game)
    {
        // The menu clock keeps ticking during a solo pause. Freeze the
        // complete boom pose including residual shake and its smoothing.
        const double Dt=FMath::Clamp(Game->Clock-FollowTime,0.,.1);
        FollowTime=Game->Clock;
        if(Game->bWorldPaused && FollowMode>=0) return;
        const bool Reverse=Game->bLookBack;
        const bool Above=Game->CameraMode==1;
        const bool Orbit=Game->CameraMode==2;
        const double Slip=RivWay::CameraRig::CourseOffset(State);
        const double Aim=Rotation.Yaw+(Reverse ? 180. : Orbit ? Game->OrbitYaw : Above ? 0. : Slip);
        const double Pitch=Above ? -76. : Reverse ? -8.-Rotation.Pitch :
            Orbit ? FMath::Clamp(Game->OrbitPitch-12.,-85.,2.) : Rotation.Pitch-6.6+.9*Pace;
        const double Fov=Orbit ? 65. : Above ? 73. : 74.+Pace*7.+(Game->Run.boosting ? 7. : 0.)+std::abs(State.driftSide)*2;
        const bool Reset=FollowMode!=Game->CameraMode || bRearView!=Reverse;
        const double Roll=Above || Orbit ? 0. : Rotation.Roll*.25-State.lateralG*.58;
        Chase.Update(Dt,Reset,Orbit,State.contact,Game->Run.boosting,Aim,Pitch,Roll,Fov,Pace);
        FollowZoom=Reset ? Game->OrbitZoom : FollowZoom+(Game->OrbitZoom-FollowZoom)*(1-std::exp(-9.*Dt));
        FollowMode=Game->CameraMode;
        bRearView=Reverse;
        const bool Driving=Game->OnRoad() && !Game->Run.crash.Active() &&
            Game->Run.phase!=RivWay::Phase::Intro && Game->Run.phase!=RivWay::Phase::Results &&
            Game->Gallery.IsEmpty() && !Game->bWorldPaused;
        Vibration.Update(Dt,Driving,Game->ShakeStrength*.01,Game->Run.boosting,Game->Run.impactShake);
        if(Driving && Game->Run.waveTime>.40 && Game->Run.impactShake>0.)
        {
            // One directional kick, shared by the cockpit and chase lens.
            // Never rotate the boom or feed it back into steering.
            const auto Offset=RivWay::Point{State.x,State.y}-Game->Run.waveOrigin;
            if(Offset.length()<Game->Run.waveRadius)
            {
                const double Sign=Offset.dot(State.Direction().normal())<0. ? -1. : 1.;
                const double Age=RivWay::Limit((.68-Game->Run.waveTime)/.28,0.,1.);
                const double Kick=Sign*Game->ShakeStrength*.01*std::sin(RivWay::Pi*Age)*(1.-Age);
                Vibration.yaw+=2.15*Kick;
                Vibration.roll+=1.35*Kick;
            }
        }
        Arm->bDoCollisionTest=true;
        Arm->SetRelativeLocation(FVector::ZeroVector);
        Arm->TargetOffset=FVector(0,0,Above ? 115. : 98.);
        double Distance=Above ? 1830. : Orbit ? 100.*FollowZoom : 616+48*Chase.pace+(Chase.fov-74)*3.;
        if((Above || Orbit) && RivWay::DrivingRoad(P,State.mainRoad).segment->tunnel())
            Distance=FMath::Min(Distance,594.);
        Arm->TargetArmLength=float(Distance);
        // The boom also defines the collision sweep. An angular kick on a
        // six metre arm used to move the eye sideways and change what the
        // sweep hit. Shake the lens in place after the boom is positioned.
        Arm->SetWorldRotation(FRotator(Chase.pitch,Chase.yaw,Chase.roll));
        View->SetRelativeRotation(FRotator(Vibration.pitch,Vibration.yaw,Vibration.roll));
        View->SetFieldOfView(float(Chase.fov));
        return;
    }
    Arm->TargetArmLength = bHighView ? 1830.f : 680.f+68.f*Pace;
    Arm->SetWorldRotation(FRotator(bHighView ? -53 : Rotation.Pitch-13,Rotation.Yaw,Rotation.Roll*.2));
    View->SetFieldOfView(78+Pace*7);
}
void APadCar::TickBot()
{
    // Accelerate simulation without changing the driving model's integration step.
    for (int step = 0; step < 4; ++step)
    {
        const RivWay::Point position{State.x, State.y};
        const auto road = RivWay::Nearest(position, -1, true);
        const auto ahead = RivWay::Nearest(road.centre + road.dir * 15, -1, true);
        const double headingError = std::remainder((ahead.centre-position).heading()-State.heading, 2*RivWay::Pi);
        const int turn = int(headingError > .012) - int(headingError < -.012);
        State.Update(1./60, State.speed < 14, turn, false);
        SyncPose();
        ++TestFrame;
        const RivWay::Point current{State.x, State.y};
        BotDistance += (current-position).length();
        const auto hit = RivWay::Nearest(current, -1, true);
        const bool valid = std::isfinite(BotDistance) && hit.distance < hit.halfWidth-1 &&
            !State.contact && GetActorLocation().Equals(RoadLocation(current), 1.);
        if (TestFrame % 300 == 0 || !valid)
            UE_LOG(LogRivWayBot, Display, TEXT("sample t=%.1f distance_m=%.1f speed_kmh=%.1f lateral_m=%.2f x=%.1f y=%.1f contact=%d"),
                TestFrame/60., BotDistance, State.speed*3.6, hit.distance, State.x, State.y, int(State.contact));
        if (!valid || BotDistance >= 1000 || TestFrame >= 60*120)
        {
            const bool passed = valid && BotDistance >= 1000;
            UE_LOG(LogRivWayBot, Display, TEXT("RivWay bot %s distance_m=%.1f sim_s=%.1f"),
                passed ? TEXT("PASS") : TEXT("FAIL"), BotDistance, TestFrame/60.);
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
}

void APadCar::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC = Cast<APlayerController>(GetController());
    if (!PC) return;
    if (bBotDrive) { TickBot(); return; }
    UntilSteamCheck -= DeltaSeconds;
    if (UntilSteamCheck <= 0.0) UpdateSteam();
    const auto KeyEvent = [PC](FKey Key, EInputEvent Event)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0),
            Key, Event, Event==IE_Pressed ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
    };
    if (((bCapture && !Game) || bTestDrive) && TestFrame==5) KeyEvent(EKeys::F3,IE_Pressed);
    if (((bCapture && !Game) || bTestDrive) && TestFrame==6) KeyEvent(EKeys::F3,IE_Released);
    if (bTestDrive && TestFrame==40) KeyEvent(EKeys::F3,IE_Pressed);
    if (bTestDrive && TestFrame==41) KeyEvent(EKeys::F3,IE_Released);
    auto* Hud=Cast<APadHud>(PC->GetHUD());
    if (bTestDrive)
    {
        if(TestFrame==10 || TestFrame==30) KeyEvent(EKeys::F5,IE_Pressed);
        if(TestFrame==11 || TestFrame==31) KeyEvent(EKeys::F5,IE_Released);
        if(TestFrame==14) KeyEvent(EKeys::Right,IE_Pressed);
        if(TestFrame==15) KeyEvent(EKeys::Right,IE_Released);
        if(TestFrame==23) KeyEvent(EKeys::BackSpace,IE_Pressed);
        if(TestFrame==24) KeyEvent(EKeys::BackSpace,IE_Released);
        if(TestFrame==150) KeyEvent(EKeys::SpaceBar,IE_Released);
        if(TestFrame==154 || TestFrame==167) KeyEvent(EKeys::F4,IE_Pressed);
        if(TestFrame==155 || TestFrame==168) KeyEvent(EKeys::F4,IE_Released);
        if(TestFrame==156) KeyEvent(EKeys::MouseScrollUp,IE_Pressed);
        if(TestFrame==157) KeyEvent(EKeys::MouseScrollUp,IE_Released);
        if(TestFrame==158) KeyEvent(EKeys::W,IE_Pressed);
        if(TestFrame==160) KeyEvent(EKeys::SpaceBar,IE_Pressed);
        if(TestFrame==162)
        {
            KeyEvent(EKeys::W,IE_Released);
            KeyEvent(EKeys::SpaceBar,IE_Released);
            KeyEvent(EKeys::LeftShift,IE_Pressed);
        }
        if(TestFrame==164)
        {
            KeyEvent(EKeys::LeftShift,IE_Released);
            KeyEvent(EKeys::RightShift,IE_Pressed);
        }
        if(TestFrame==166) KeyEvent(EKeys::RightShift,IE_Released);
    }
    if(bCapture && (TestFrame==7 || TestFrame==8) && FParse::Param(FCommandLine::Get(),TEXT("RivWayAerial")))
        KeyEvent(EKeys::F4,TestFrame==7 ? IE_Pressed : IE_Released);
    if(Hud && !Game) Hud->HandlePanel(DeltaSeconds,false,Lobby && Lobby->Other() && !Lobby->Hosting());
    if(bCapture && !Game && TestFrame==10 && Hud)
    {
        if(Hud->Flying())
        {
            FString ViewName;
            FParse::Value(FCommandLine::Get(),TEXT("RivWayView="),ViewName);
            const bool Overview=ViewName==TEXT("lakecircle") || ViewName==TEXT("farmfork") || ViewName==TEXT("isthmus");
            FRotator Downhill=Overview ? FRotator(-64,190,0) : FRotator(-32,34,0);
            double Range=Overview ? 66000. : 29500.;
            if(ViewName==TEXT("clover")) { Downhill=FRotator(-29,-67,0); Range=66400; }
            if(ViewName==TEXT("stack")) { Downhill=FRotator(-15,-59,0); Range=33000; }
            if(ViewName==TEXT("summit")) { Downhill=FRotator(-39,-151,0); Range=50700; }
            if(ViewName==TEXT("westcoast")) { Downhill=FRotator(-78,-53,0); Range=101000; }
            PC->GetViewTarget()->SetActorLocationAndRotation(GetActorLocation()-Downhill.Vector()*Range,Downhill);
        }
        Hud->bMap=FParse::Param(FCommandLine::Get(),TEXT("RivWayMap"));
        Hud->bTuning=FParse::Param(FCommandLine::Get(),TEXT("RivWaySetup"));
    }
    if (PC->WasInputKeyJustPressed(EKeys::F3)) bShowFPS=!bShowFPS;
    const double Now=FPlatformTime::Seconds();
    if(bCapture && TestFrame==5)
    {
        SampleStart=TestStart=Now;
        FrameCount=0;
    }
    ++FrameCount;
    if (Now-SampleStart>=0.4)
    {
        FPS=FMath::RoundToInt32(FrameCount/(Now-SampleStart));
        FrameCount=0;
        SampleStart=Now;
    }
    if(Game)
    {
        Game->Tick(*this,Hud,PC,DeltaSeconds);
        if(!bCapture) return;
    }
    if (bCapture)
    {
        if (bLobbyTest)
        {
            if (Lobby) Lobby->Tick(State,{},DeltaSeconds,TestFrame==1,TestFrame==108,true);
            SyncPose();
            if (TestFrame==99 && (!Lobby || !Lobby->Hosting()) && Now-TestStart<25) return;
            if (TestFrame==99) UE_LOG(LogTemp,Display,TEXT("RivWay lobby test %s"),
                Lobby && Lobby->Hosting() ? TEXT("PASS") : TEXT("FAIL"));
            if (TestFrame==109) UE_LOG(LogTemp,Display,TEXT("RivWay leave test %s"),
                Lobby && !Lobby->Hosting() ? TEXT("PASS") : TEXT("FAIL"));
        }
        if (TestFrame==99 && Now-TestStart<0.9) return;
        ++TestFrame;
        if (TestFrame==100)
        {
            const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
            IFileManager::Get().MakeDirectory(*Dir, true);
            FScreenshotRequest::RequestScreenshot(Dir / TEXT("RivWay.png"), false, false);
        }
        if (TestFrame>110 && !FScreenshotRequest::IsScreenshotRequested())
            FPlatformMisc::RequestExit(false);
        return;
    }
    const auto Down = [PC,Hud](FKey Key,FKey Alt){
        return int(PC->IsInputKeyDown(Key) || ((!Hud || !Hud->bTuning) && PC->IsInputKeyDown(Alt)));
    };
    const auto Tune=Hud ? Hud->Tune : RivWay::Tuning{};
    const bool Flying=Hud && Hud->Flying();
    const FVector Location=GetActorLocation();
    const auto Hit=RivWay::DrivingRoad({Location.X*.01,Location.Y*.01},State.mainRoad);
    if(RivWay::FarFromRoad(Hit,Location.Z*.01) && (!Lobby || !Lobby->Other() || Lobby->Hosting()))
    {
        UE_LOG(LogRivWayDrive,Display,TEXT("RECOVER reason=%s x=%.1f y=%.1f road_distance_m=%.1f"),
            TEXT("off_road"), State.x, State.y, Hit.distance);
        State.Recover(Hit);
    }
    if (bTestDrive && TestFrame>=150)
    {
        // Exercise the real input and world-height recovery paths far from spawn.
        const auto Ridge=RivWay::Nearest(RivWay::MapPosition(320,288));
        const auto Farm=RivWay::Nearest(RivWay::MapPosition(1220,455));
        const auto P=Ridge.centre+Ridge.dir.normal()*3;
        if(TestFrame==150)
        {
            State=RivWay::Car{P.x,P.y,Ridge.dir.heading()};
            KeyEvent(EKeys::R,IE_Pressed);
        }
        if(TestFrame==151) KeyEvent(EKeys::R,IE_Released);
        SyncPose();
        if(TestFrame==152)
        {
            const bool ResetOK=GetActorLocation().Equals(RoadLocation(P),1.) && State.speed==0;
            bDriveChecked=bDriveChecked && ResetOK;
            UE_LOG(LogTemp,Display,TEXT("RivWay R ignored=%d"),int(ResetOK));
            SetActorLocation(RoadLocation(Farm.centre,-18));
        }
        if(TestFrame==153)
        {
            const bool FallOK=GetActorLocation().Equals(RoadLocation(Farm.centre),10.) && State.speed==0;
            bDriveChecked=bDriveChecked && FallOK;
            UE_LOG(LogTemp,Display,TEXT("RivWay fall=%d"),int(FallOK));
        }
        if(TestFrame==157) FlightStart=PC->GetViewTarget()->GetActorLocation();
        if(TestFrame==160)
        {
            const bool FlightOK=Flying && PC->GetViewTarget()!=this && Hud->FlightSpeed>35.f &&
                FVector::Dist(FlightStart,PC->GetViewTarget()->GetActorLocation())>0.1;
            bDriveChecked=bDriveChecked && FlightOK;
            UE_LOG(LogTemp,Display,TEXT("RivWay F4=%d wheel=%.1f"),int(FlightOK),Hud ? Hud->FlightSpeed : 0.f);
            FlightStart=PC->GetViewTarget()->GetActorLocation();
        }
        if(TestFrame==162 || TestFrame==164 || TestFrame==166)
        {
            const FVector Position=PC->GetViewTarget()->GetActorLocation();
            const FVector Delta=Position-FlightStart;
            const bool Moved=TestFrame==162 ? Delta.Z>0 && Delta.Size2D()>0 : Delta.Z<0;
            bDriveChecked=bDriveChecked && Flying && Moved;
            UE_LOG(LogTemp,Display,TEXT("RivWay flight %s dz=%.2f cm"),
                TestFrame==162 ? TEXT("W+Space") : TestFrame==164 ? TEXT("LeftShift") : TEXT("RightShift"),Delta.Z);
            FlightStart=Position;
        }
        if(TestFrame==169)
        {
            const bool Paved=CheckPavement(GetWorld(),this);
            bDriveChecked=bDriveChecked && !Flying && PC->GetViewTarget()==this && Paved;
            UE_LOG(LogTemp,Display,TEXT("RivWay engine test %s x=%.2f y=%.2f"),
                bDriveChecked ? TEXT("PASS") : TEXT("FAIL"),State.x,State.y);
            bTestDrive=false;
            FPlatformMisc::RequestExit(false);
        }
        ++TestFrame;
        return;
    }
    if (bTestDrive)
    {
        if (TestFrame==25) bFpsChecked=bShowFPS;
        if (TestFrame==19) bPanelChecked=Hud && Hud->bTuning && Tune.top>RivWay::Tuning{}.top;
        if (TestFrame==36) bPanelChecked=bPanelChecked && Hud && !Hud->bTuning && Tune.top==RivWay::Tuning{}.top;
        if (TestFrame==0) KeyEvent(EKeys::W,IE_Pressed);
        if (TestFrame==45) KeyEvent(EKeys::D,IE_Pressed);
        if (TestFrame==90)
        {
            KeyEvent(EKeys::W,IE_Released);
            KeyEvent(EKeys::D,IE_Released);
            KeyEvent(EKeys::SpaceBar,IE_Pressed);
        }
        constexpr double Step = 1.0 / 60.0;
        State.Update(Step,Down(EKeys::W,EKeys::Up)-Down(EKeys::S,EKeys::Down),
            Down(EKeys::D,EKeys::Right)-Down(EKeys::A,EKeys::Left),PC->IsInputKeyDown(EKeys::SpaceBar),Tune);
        SyncPose();
        if (++TestFrame == 150)
        {
            const bool bPair=RivWay::TestPair();
            UE_LOG(LogTemp,Display,TEXT("RivWay pair=%d F3-on=%d F3-off=%d"),int(bPair),int(bFpsChecked),int(!bShowFPS));
            TActorIterator<ARivPad> Pad(GetWorld());
            const bool bIsland=Pad && Pad->FindComponentByClass<UProceduralMeshComponent>()!=nullptr;
            UE_LOG(LogTemp,Display,TEXT("RivWay island=%d F5=%d"),int(bIsland),int(bPanelChecked));
            bDriveChecked = bIsland && bPanelChecked && bPair && bFpsChecked && !bShowFPS && FriendHubs.Num()==4 && Hubs.Num()==4 && State.speed==0 && State.x > -30 && State.y > 0.1 && PC->IsInputKeyDown(EKeys::SpaceBar)
                && GetActorLocation().Equals(RoadLocation({State.x,State.y}),0.01)
                && PC->GetViewTarget()==this && View->IsActive() && IsValid(PC->GetHUD());
        }
        return;
    }
    if (!Flying && PC->WasInputKeyJustPressed(EKeys::C)) bHighView = !bHighView;
    RivWay::Input Keys{Down(EKeys::W,EKeys::Up)-Down(EKeys::S,EKeys::Down),
        Down(EKeys::D,EKeys::Right)-Down(EKeys::A,EKeys::Left),PC->IsInputKeyDown(EKeys::SpaceBar),
        false,Tune};
    if(Flying) Keys={0,0,true,false,Tune};
    if (Lobby) Lobby->Tick(State,Keys,DeltaSeconds,PC->WasInputKeyJustPressed(EKeys::I),
        PC->WasInputKeyJustPressed(EKeys::L),false);
    else if (!Keys.reset) State.Update(DeltaSeconds,Keys.gas,Keys.turn,Keys.brake,Tune);
    SyncPose();
}
void APadHud::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas) return;
    if(bMap || Flying()) { DrawPanel(); return; }
    if(auto* Driver=PlayerOwner ? Cast<APadCar>(PlayerOwner->GetPawn()) : nullptr; Driver && Driver->Game)
    {
        Driver->Game->Draw(*Driver,*this,*Canvas);
        if(bTuning) DrawPanel();
        return;
    }
    if(auto* Solo=PlayerOwner ? Cast<ASprintPhysics>(PlayerOwner->GetPawn()) : nullptr)
    {
        DrawRect(FLinearColor(.012f,.021f,.034f,.89f),24,24,424,68);
        DrawRect(FLinearColor(1,.25f,.04f),24,24,5,68);
        DrawText(FString::Printf(TEXT("CHAOS    /    SOLO    /    %02d km/h"),
            FMath::RoundToInt32(Solo->GetVelocity().Size()*.036)),FLinearColor::White,42,34,GEngine->GetMediumFont(),1.1f);
        DrawText(TEXT("WASD   Space brake   C view   M map   F4 fly   F5 setup"),FLinearColor::White,42,63,GEngine->GetSmallFont(),1.f);
        if(Solo->bShowFPS && Canvas)
        {
            DrawRect(FLinearColor(.012f,.021f,.034f,.89f),Canvas->SizeX-156.f,24,132,44);
            DrawText(FString::Printf(TEXT("%d FPS"),Solo->FPS),
                FLinearColor::White,Canvas->SizeX-140.f,33,GEngine->GetMediumFont(),1.28f);
        }
        DrawPanel();
        return;
    }
    const auto* Car = PlayerOwner ? Cast<APadCar>(PlayerOwner->GetPawn()) : nullptr;
    if (!Car || !Canvas) return;
    const float Y = Canvas->SizeY-105.f;
    const bool bOnline = Car->bSteamLoggedIn && !Car->SteamApp.IsEmpty();
    const FLinearColor Accent = bOnline ? FLinearColor(.12f,1.f,.52f) : FLinearColor(1.f,.46f,.12f);
    const FString Label = bOnline ? FString::Printf(TEXT("STEAM   ONLINE    /    APP %s"),*Car->SteamApp)
        : FString(TEXT("STEAM   OFFLINE    /    LOCAL"));
    DrawRect(FLinearColor(.012f,.021f,.034f,.89f),24,24,348,90);
    DrawRect(Accent,24,24,5,90);
    DrawText(Label,Accent,42,34,GEngine->GetMediumFont(),1.15f);
    DrawText(Car->Lobby ? Car->Lobby->Status() : FString(TEXT("Start Steam and restart the game")),
        FLinearColor::White,42,61,GEngine->GetSmallFont(),1.05f);
    DrawText(TEXT("SHIFT + TAB   Overlay     F3   FPS     ESC   Exit"),
        FLinearColor(.67f,.76f,.84f),42,86,GEngine->GetSmallFont(),1.f);
    if (Car->bShowFPS)
    {
        const float X=Canvas->SizeX-156.f;
        DrawRect(FLinearColor(.012f,.021f,.034f,.89f),X,24,132,44);
        DrawRect(FLinearColor(.12f,1.f,.52f),X+127,24,5,44);
        DrawText(Car->FPS ? FString::Printf(TEXT("%d FPS"),Car->FPS) : FString(TEXT("-- FPS")),
            FLinearColor::White,X+16,33,GEngine->GetMediumFont(),1.28f);
    }
    DrawRect(FLinearColor(.012f,.021f,.034f,.89f),24,Y,400,78);
    DrawRect(FLinearColor(1,.25f,.04f),24,Y,5,78);
    const auto& S = Car->State;
    const FString Line = FString::Printf(TEXT("%02d km/h    %s    /    M  MAP"),
        FMath::RoundToInt32(std::abs(S.speed)*3.6),S.contact ? TEXT("EDGE") : (S.speed < 0 ? TEXT("R") : TEXT("D")));
    DrawText(Line,FLinearColor::White,42,Y+8,GEngine->GetMediumFont(),1.35f);
    DrawText(TEXT("WASD    SPACE brake    C view     F4 fly    F5 setup"),FLinearColor::White,
        42,Y+48,GEngine->GetSmallFont(),1.f);
    DrawPanel();
}

USprintFrontWheel::USprintFrontWheel()
{
    WheelRadius=33.5f; WheelWidth=24; WheelMass=19;
    MaxSteerAngle=32; bAffectedBySteering=true;
    bAffectedByEngine=false; bAffectedByBrake=true; bAffectedByHandbrake=false;
    SuspensionMaxRaise=12; SuspensionMaxDrop=14; SpringRate=335; SuspensionDampingRatio=.65f;
    FrictionForceMultiplier=2.f;
}
USprintRearWheel::USprintRearWheel()
{
    bAffectedBySteering=false; MaxSteerAngle=0; bAffectedByEngine=true; bAffectedByHandbrake=true;
}
ASprintPhysics::ASprintPhysics(const FObjectInitializer& Init):Super(Init)
{
    PrimaryActorTick.bCanEverTick=true;
    auto* MeshComp=GetMesh();
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Frame(TEXT("/Game/Models/Vehicles/SK_Frame.SK_Frame"));
    MeshComp->SetSkeletalMesh(Frame.Object);
    MeshComp->SetVisibility(false,false);
    MeshComp->BodyInstance.bSimulatePhysics=true;
    auto* Drive=CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
    Drive->Mass=1240;
    Drive->EngineSetup.MaxTorque=395;
    Drive->EngineSetup.MaxRPM=6800;
    auto* Curve=Drive->EngineSetup.TorqueCurve.GetRichCurve();
    Curve->AddKey(0,.52f); Curve->AddKey(3400,1); Curve->AddKey(6800,.68f);
    Drive->WheelSetups.SetNum(4);
    const FName BoneNames[]={TEXT("Wheel_FL"),TEXT("Wheel_FR"),TEXT("Wheel_RL"),TEXT("Wheel_RR")};
    for(int i=0;i<4;++i)
    {
        auto& W=Drive->WheelSetups[i];
        W.WheelClass=i<2 ? USprintFrontWheel::StaticClass() : USprintRearWheel::StaticClass();
        W.BoneName=BoneNames[i];
        W.AdditionalOffset=FVector::ZeroVector;
    }
    auto* Boom=CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
    Boom->SetupAttachment(MeshComp);
    Boom->SetRelativeLocation(FVector(0,0,115));
    Boom->TargetArmLength=680;
    Boom->SetRelativeRotation(FRotator(-16,0,0));
    Boom->bDoCollisionTest=false;
    auto* Cam=CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    Cam->SetupAttachment(Boom,USpringArmComponent::SocketName);
    Cam->FieldOfView=78;
}
void ASprintPhysics::PreRegisterAllComponents()
{
    Super::PreRegisterAllComponents();
    if(!GetMesh()->GetSkeletalMeshAsset()) return;
    // The automatic capsule extends below the wheels. A single box leaves
    // tyre contact and suspension to Chaos and avoids per-triangle collision.
    auto* Shape=NewObject<UPhysicsAsset>(this,NAME_None,RF_Transient);
    auto* Body=NewObject<USkeletalBodySetup>(Shape);
    Body->BoneName=TEXT("Chassis");
    FKBoxElem Box(350,150,42);
    Box.Center=FVector(0,0,51);
    Body->AggGeom.BoxElems.Add(Box);
    Shape->SkeletalBodySetups.Add(Body);
    Shape->UpdateBodySetupIndexMap();
    Shape->UpdateBoundsBodiesArray();
    GetMesh()->SetPhysicsAsset(Shape,true);
}
void ASprintPhysics::BeginPlay()
{
    Super::BeginPlay();
    bTest=FParse::Param(FCommandLine::Get(),TEXT("RivWayPhysicsTest"));
    GetMesh()->SetSimulatePhysics(true);
    GetMesh()->SetAllUseCCD(true);
    GetMesh()->WakeAllRigidBodies();
    UE_LOG(LogTemp,Display,TEXT("RivWay Chaos chassis | bone=%s count=%d rigid=%d simulated=%d"),
        *GetMesh()->GetBoneName(0).ToString(),GetMesh()->GetNumBones(),int(GetMesh()->GetBodyInstance()!=nullptr),int(GetMesh()->IsSimulatingPhysics()));
    FPadBuilder B;
    B.Body(GetMesh());
    auto* Drive=CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
    for(const auto& W:Drive->WheelSetups)
    {
        auto* Hub=AddPart<USceneComponent>(GetMesh());
        Hub->SetupAttachment(GetMesh(),W.BoneName);
        if(bTest) UE_LOG(LogTemp,Display,TEXT("RivWay wheel %s %s"),*W.BoneName.ToString(),*GetMesh()->GetSocketTransform(W.BoneName,RTS_Component).GetLocation().ToString());
        Hub->RegisterComponent();
        Hubs.Add(Hub);
    }
    RivWay::BuildCar([&](const RivWay::Part& P){ if(P.hub>=0) B.Put(Hubs[P.hub],P); });
}
void ASprintPhysics::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC) return;
    auto* Drive=CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
    Elapsed+=Dt;
    ++Samples;
    if(Elapsed-LastSample>=.4)
    {
        FPS=FMath::RoundToInt32(Samples/(Elapsed-LastSample));
        Samples=0;
        LastSample=Elapsed;
    }
    if(PC->WasInputKeyJustPressed(EKeys::F3)) bShowFPS=!bShowFPS;
    if(PC->WasInputKeyJustPressed(EKeys::C))
    {
        auto* Boom=FindComponentByClass<USpringArmComponent>();
        const bool High=Boom->TargetArmLength<1000;
        Boom->TargetArmLength=High?1550.f:680.f;
        Boom->SetRelativeRotation(FRotator(High?-57:-16,0,0));
    }
    if(bTest && Elapsed>=2 && Elapsed-Dt<2 && FParse::Param(FCommandLine::Get(),TEXT("RivWayCapturePhysics")))
        FScreenshotRequest::RequestScreenshot(TEXT("RivWayChaos.png"),false,false);
    auto* Hud=Cast<APadHud>(PC->GetHUD());
    if(Hud && Hud->HandlePanel(Dt,true))
    {
        const auto& T=Hud->Tune;
        Drive->SetMaxEngineTorque(395*T.acceleration/8);
        for(int I=0;I<Drive->Wheels.Num();++I)
        {
            Drive->SetWheelMaxBrakeTorque(I,Drive->Wheels[I]->MaxBrakeTorque*T.brake/14);
            if(I<2) Drive->SetWheelMaxSteerAngle(I,T.lock);
            else Drive->SetWheelFrictionMultiplier(I,2+(30-T.drift)*.022);
        }
    }
    const auto Down=[PC,Hud](FKey A,FKey B){
        if(Hud && Hud->Flying()) return 0;
        return int(PC->IsInputKeyDown(A)||((!Hud || !Hud->bTuning) && PC->IsInputKeyDown(B)));
    };
    const bool LimitSpeed=Hud && Drive->GetForwardSpeed()*.036>Hud->Tune.top;
    Drive->SetThrottleInput(bTest ? float(Elapsed>1) : (!LimitSpeed && Down(EKeys::W,EKeys::Up)));
    Drive->SetBrakeInput(LimitSpeed ? .25f : Down(EKeys::S,EKeys::Down));
    Drive->SetHandbrakeInput((Hud && Hud->Flying()) || PC->IsInputKeyDown(EKeys::SpaceBar));
    Drive->SetSteeringInput(Down(EKeys::D,EKeys::Right)-Down(EKeys::A,EKeys::Left));
    const FVector Pos=GetActorLocation();
    if(bTest && Elapsed>=4)
    {
        if(Drive->Wheels.Num()==4)
            UE_LOG(LogTemp,Display,TEXT("RivWay traction | gear=%d rpm=%.0f rear=%d torque=%.1f throttle=%.2f"),
                Drive->GetCurrentGear(),Drive->GetEngineRotationSpeed(),int(Drive->GetWheelState(2).bInContact),
                Drive->GetWheelState(2).DriveTorque,Drive->GetThrottleInput());
        const auto GroundHeight=RoadLocation({Pos.X*.01,Pos.Y*.01}).Z;
        int Touching=0;
        double Deviation=0.;
        for(int Index=0;Index<Drive->Wheels.Num();++Index)
        {
            const auto& Wheel=Drive->GetWheelState(Index);
            if(!Wheel.bInContact) continue;
            const auto At=Wheel.ContactPoint;
            const auto Paved=RoadLocation({At.X*.01,At.Y*.01}).Z;
            ++Touching;
            Deviation=FMath::Max(Deviation,FMath::Abs(At.Z-Paved));
            if(FMath::Abs(At.Z-Paved)>.75 || FParse::Param(FCommandLine::Get(),TEXT("RivWayTraceWheels")))
            {
                FCollisionQueryParams Params(SCENE_QUERY_STAT(RivWayTyre),true,this);
                Params.bReturnFaceIndex=true;
                FHitResult Trace;
                const FVector Up(0,0,220);
                GetWorld()->LineTraceSingleByChannel(Trace,At+Up,At-Up,ECC_Visibility,Params);
                const auto* LayerMesh=Cast<UProceduralMeshComponent>(Trace.GetComponent());
                UE_LOG(LogTemp,Display,TEXT("RivWay contact %d tyre %s floor %.2f hit %s normal %s in %s index %d material %s"),
                    Index,*At.ToString(),Paved,*Trace.ImpactPoint.ToString(),*Trace.ImpactNormal.ToString(),
                    *GetNameSafe(Trace.GetComponent()),Trace.FaceIndex,*GetNameSafe(LayerMesh ? LayerMesh->GetMaterial(0) : nullptr));
            }
        }
        UE_LOG(LogTemp,Display,TEXT("RivWay pavement | grounded=%d max error=%.2f cm"),Touching,Deviation);
        const bool Pass=URivSurfaceTile::CheckRoadSurfaces(GetWorld()) && Drive->Wheels.Num()==4 && Touching==4 && Deviation<3. && Pos.X>-3250 &&
            FMath::Abs(Pos.Z-GroundHeight)<25 && Drive->GetForwardSpeed()>100;
        UE_LOG(LogTemp,Display,TEXT("RivWay Chaos %s | wheels=%d x=%.1f z=%.1f speed=%.1f"),Pass?TEXT("PASS"):TEXT("FAIL"),Drive->Wheels.Num(),Pos.X,Pos.Z,Drive->GetForwardSpeed());
        FPlatformMisc::RequestExit(false);
        bTest=false;
    }
    const RivWay::Point GroundPos{Pos.X*.01,Pos.Y*.01};
    const bool OnDeck=Pos.Z*.01>RivWay::Surface(GroundPos,false)+RivWay::DeckRise(GroundPos)*.5;
    const auto Hit=RivWay::DrivingRoad(GroundPos,OnDeck);
    if(RivWay::FarFromRoad(Hit,Pos.Z*.01))
    {
        const auto Yaw=Hit.facing(FMath::DegreesToRadians(GetActorRotation().Yaw));
        SetActorLocationAndRotation(RoadLocation(Hit.centre,.35,Hit.main()),RoadRotation(Hit.centre,Yaw,Hit.main()),false,nullptr,ETeleportType::ResetPhysics);
        GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
        GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
    }
    for(int i=0;i<Drive->Wheels.Num() && i<Hubs.Num();++i)
    {
        auto* W=Drive->Wheels[i].Get();
        Hubs[i]->SetRelativeLocationAndRotation(FVector(0,0,W->GetSuspensionOffset()),
            FRotator(W->GetRotationAngle(),W->GetSteerAngle(),0));
    }
}
