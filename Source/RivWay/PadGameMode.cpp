#include "PadGameMode.h"
#include "DriveLobby.h"
#include "SprintPhysics.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "PadLayout.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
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
    UStaticMesh* Meshes[3] = {
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone"))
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
    auto* Base=CreateDefaultSubobject<USceneComponent>(TEXT("Pad"));
    SetRootComponent(Base);
    Base->SetMobility(EComponentMobility::Static);
    auto* Sky=CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
    Sky->SetupAttachment(Base);
    auto* Sun=CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(Base);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetRelativeRotation(FRotator(-42,-38,0));
    Sun->SetIntensity(5.f);
    Sun->SetAtmosphereSunLight(true);
    auto* Fill=CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
    Fill->SetupAttachment(Base);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(1.15f);
    auto* Floor=CreateDefaultSubobject<UBoxComponent>(TEXT("AsphaltCollision"));
    Floor->SetupAttachment(Base);
    Floor->InitBoxExtent(FVector(110000,110000,15));
    Floor->SetRelativeLocation(FVector(0,0,-15));
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
}
void ARivPad::OnConstruction(const FTransform& Xform)
{
    Super::OnConstruction(Xform);
    FPadBuilder B;
    // A continuous ribbon avoids cracks around the hairpins. The sea is below
    // the perimeter, and all drivable surfaces share the same flat Chaos floor.
    auto* Surface=NewObject<UProceduralMeshComponent>(this);
    Surface->CreationMethod=EComponentCreationMethod::UserConstructionScript;
    Surface->SetupAttachment(GetRootComponent());
    Surface->SetMobility(EComponentMobility::Static);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCanEverAffectNavigation(false);
    Surface->SetCastShadow(false);
    TArray<FVector> V;
    TArray<int32> Indices;
    auto Vertex=[&](RivWay::Point P,double Z){ V.Emplace(P.x*100,P.y*100,Z); };
    auto Section=[&](int32 Index,uint32 Color){
        TArray<FVector> Normals;
        Normals.Init(FVector::UpVector,V.Num());
        Surface->CreateMeshSection(Index,V,Indices,Normals,{},{},{},false);
        auto* Mat=UMaterialInstanceDynamic::Create(B.Base,Surface);
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(Color>>16,(Color>>8)&255,Color&255)));
        Surface->SetMaterial(Index,Mat);
        V.Reset(); Indices.Reset();
    };
    Vertex({0,-460},-21);
    for(const auto& S:RivWay::Roads()) if(S.route==0)
    {
        const int32 I=V.Num();
        Vertex(S.a+S.leftJoin*8,-21);
        Vertex(S.b+S.rightJoin*8,-21);
        Indices.Append({0,I,I+1});
    }
    Section(0,0x839e57);
    for(const auto& S:RivWay::Roads())
    {
        const int32 I=V.Num();
        Vertex(S.a-S.leftJoin*RivWay::RoadHalf,0);
        Vertex(S.a+S.leftJoin*RivWay::RoadHalf,0);
        Vertex(S.b+S.rightJoin*RivWay::RoadHalf,0);
        Vertex(S.b-S.rightJoin*RivWay::RoadHalf,0);
        Indices.Append({I,I+1,I+2,I,I+2,I+3});
    }
    Section(1,0x464e56);
    Surface->RegisterComponent();
    TMap<uint32,UInstancedStaticMeshComponent*> Groups;
    RivWay::BuildPad([&](const RivWay::Part& P){
        const bool Small=P.height<1.5 && P.length<20;
        auto*& Group=Groups.FindOrAdd((uint32(Small)<<29)|(uint32(P.barrier)<<28)|(uint32(P.kind)<<24)|P.rgb);
        auto* Mesh=B.Meshes[P.kind];
        if(!Group)
        {
            Group=NewObject<UInstancedStaticMeshComponent>(this);
            Group->CreationMethod=EComponentCreationMethod::UserConstructionScript;
            Group->SetupAttachment(GetRootComponent());
            Group->SetMobility(EComponentMobility::Static);
            Group->SetStaticMesh(Mesh);
            if(Small)
            {
                Group->SetCullDistances(27000,32000);
                Group->SetCastShadow(false);
            }
            if(P.barrier) Group->SetCollisionProfileName(TEXT("BlockAll"));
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
    });
    for(auto& Entry:Groups) Entry.Value->RegisterComponent();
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
    FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(110000,110000,15));
    FindComponentByClass<USkyLightComponent>()->RecaptureSky();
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
    FPadBuilder Builder;
    Builder.Body(GetRootComponent());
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
    SyncPose();
    bTestDrive = FParse::Param(FCommandLine::Get(),TEXT("RivWayTest"));
    bCapture = FParse::Param(FCommandLine::Get(),TEXT("RivWayCapture"));
    bLobbyTest = bCapture && FParse::Param(FCommandLine::Get(),TEXT("RivWayLobbyTest"));
    TestStart=SampleStart=FPlatformTime::Seconds();
    UE_LOG(LogTemp,Display,TEXT("RivWay island | road segments %d | hubs %d"),int(RivWay::Roads().size()),Hubs.Num());
    UpdateSteam();
}
void APadCar::EndPlay(const EEndPlayReason::Type Reason)
{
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
void APadCar::SyncPose()
{
    constexpr double Deg = 180.0/RivWay::Pi;
    SetActorLocationAndRotation(FVector(100*State.x,100*State.y,0),FRotator(0,Deg*State.heading,0));
    for(int32 I=0; I<Hubs.Num(); ++I)
        Hubs[I]->SetRelativeRotation(FRotator(-Deg*State.wheelAngle,I<2 ? Deg*State.steer : 0,0));
    const auto* Other=Lobby ? Lobby->Other() : nullptr;
    if (FriendCar->IsHidden() == (Other!=nullptr)) FriendCar->SetActorHiddenInGame(!Other);
    if (Other)
    {
        FriendCar->SetActorLocationAndRotation(FVector(100*Other->x,100*Other->y,0),FRotator(0,Deg*Other->heading,0));
        for(int32 I=0; I<FriendHubs.Num(); ++I)
            FriendHubs[I]->SetRelativeRotation(FRotator(-Deg*Other->wheelAngle,I<2 ? Deg*Other->steer : 0,0));
    }
    Arm->TargetArmLength = bHighView ? 1550.f : 680.f;
    Arm->SetRelativeRotation(FRotator(bHighView ? -57 : -16,0,0));
}
void APadCar::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC = Cast<APlayerController>(GetController());
    if (!PC) return;
    UntilSteamCheck -= DeltaSeconds;
    if (UntilSteamCheck <= 0.0) UpdateSteam();
    const auto KeyEvent = [PC](FKey Key, EInputEvent Event)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0),
            Key, Event, Event==IE_Pressed ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
    };
    if ((bCapture || bTestDrive) && TestFrame==5) KeyEvent(EKeys::F3,IE_Pressed);
    if ((bCapture || bTestDrive) && TestFrame==6) KeyEvent(EKeys::F3,IE_Released);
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
    }
    if(Hud) Hud->HandlePanel(DeltaSeconds,false,Lobby && Lobby->Other() && !Lobby->Hosting());
    if(bCapture && TestFrame==10 && Hud)
    {
        Hud->bMap=FParse::Param(FCommandLine::Get(),TEXT("RivWayMap"));
        Hud->bTuning=FParse::Param(FCommandLine::Get(),TEXT("RivWaySetup"));
    }
    if (PC->WasInputKeyJustPressed(EKeys::F3)) bShowFPS=!bShowFPS;
    const double Now=FPlatformTime::Seconds();
    ++FrameCount;
    if (Now-SampleStart>=0.4)
    {
        FPS=FMath::RoundToInt32(FrameCount/(Now-SampleStart));
        FrameCount=0;
        SampleStart=Now;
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
            const bool bPassed = bIsland && bPanelChecked && bPair && bFpsChecked && !bShowFPS && FriendHubs.Num()==4 && Hubs.Num()==4 && State.speed==0 && State.x > -30 && State.y > 0.1 && PC->IsInputKeyDown(EKeys::SpaceBar)
                && GetActorLocation().Equals(FVector(State.x*100, State.y*100, 0),0.01)
                && PC->GetViewTarget()==this && View->IsActive() && IsValid(PC->GetHUD());
            UE_LOG(LogTemp,Display,TEXT("RivWay engine test %s x=%.2f y=%.2f speed=%.2f"),
                bPassed ? TEXT("PASS") : TEXT("FAIL"),State.x,State.y,State.speed);
            bTestDrive = false;
            FPlatformMisc::RequestExit(false);
            State = RivWay::Car{};
            SyncPose();
        }
        return;
    }
    if (PC->WasInputKeyJustPressed(EKeys::C)) bHighView = !bHighView;
    RivWay::Input Keys{Down(EKeys::W,EKeys::Up)-Down(EKeys::S,EKeys::Down),
        Down(EKeys::D,EKeys::Right)-Down(EKeys::A,EKeys::Left),PC->IsInputKeyDown(EKeys::SpaceBar),
        PC->WasInputKeyJustPressed(EKeys::R),Tune};
    const FVector Location=GetActorLocation();
    if((FMath::Abs(Location.Z)>400 || FVector::Dist2D(Location,FVector(State.x*100,State.y*100,0))>1200)
        && (!Lobby || !Lobby->Other() || Lobby->Hosting()))
        State.Recover(RivWay::Nearest({Location.X*.01,Location.Y*.01}));
    if (Lobby) Lobby->Tick(State,Keys,DeltaSeconds,PC->WasInputKeyJustPressed(EKeys::I),
        PC->WasInputKeyJustPressed(EKeys::L),false);
    else if (Keys.reset) State=RivWay::Car{};
    else State.Update(DeltaSeconds,Keys.gas,Keys.turn,Keys.brake,Tune);
    SyncPose();
}
void APadHud::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas) return;
    if(auto* Solo=PlayerOwner ? Cast<ASprintPhysics>(PlayerOwner->GetPawn()) : nullptr)
    {
        DrawRect(FLinearColor(.012f,.021f,.034f,.89f),24,24,424,68);
        DrawRect(FLinearColor(1,.25f,.04f),24,24,5,68);
        DrawText(FString::Printf(TEXT("CHAOS    /    SOLO    /    %02d km/h"),
            FMath::RoundToInt32(Solo->GetVelocity().Size()*.036)),FLinearColor::White,42,34,GEngine->GetMediumFont(),1.1f);
        DrawText(TEXT("WASD   Space brake   C view   R reset   M map   F5 setup"),FLinearColor::White,42,63,GEngine->GetSmallFont(),1.f);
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
    DrawText(TEXT("WASD    SPACE brake    C view    R reset    F5 setup"),FLinearColor::White,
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
    Drive->EngineSetup.MaxTorque=310;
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
        Drive->SetMaxEngineTorque(310*T.acceleration/8);
        for(int I=0;I<Drive->Wheels.Num();++I)
        {
            Drive->SetWheelMaxBrakeTorque(I,Drive->Wheels[I]->MaxBrakeTorque*T.brake/16);
            if(I<2) Drive->SetWheelMaxSteerAngle(I,T.lock);
            else Drive->SetWheelFrictionMultiplier(I,2+(30-T.drift)*.022);
        }
    }
    const auto Down=[PC,Hud](FKey A,FKey B){
        return int(PC->IsInputKeyDown(A)||((!Hud || !Hud->bTuning) && PC->IsInputKeyDown(B)));
    };
    const bool LimitSpeed=Hud && Drive->GetForwardSpeed()*.036>Hud->Tune.top;
    Drive->SetThrottleInput(bTest ? float(Elapsed>1) : (!LimitSpeed && Down(EKeys::W,EKeys::Up)));
    Drive->SetBrakeInput(LimitSpeed ? .25f : Down(EKeys::S,EKeys::Down));
    Drive->SetHandbrakeInput(PC->IsInputKeyDown(EKeys::SpaceBar));
    Drive->SetSteeringInput(Down(EKeys::D,EKeys::Right)-Down(EKeys::A,EKeys::Left));
    const FVector Pos=GetActorLocation();
    if(bTest && Elapsed>=4)
    {
        if(Drive->Wheels.Num()==4)
            UE_LOG(LogTemp,Display,TEXT("RivWay traction | gear=%d rpm=%.0f rear=%d torque=%.1f throttle=%.2f"),
                Drive->GetCurrentGear(),Drive->GetEngineRotationSpeed(),int(Drive->GetWheelState(2).bInContact),
                Drive->GetWheelState(2).DriveTorque,Drive->GetThrottleInput());
        const bool Pass=Drive->Wheels.Num()==4 && Pos.X>-3250 && FMath::Abs(Pos.Z)<50 && Drive->GetForwardSpeed()>100;
        UE_LOG(LogTemp,Display,TEXT("RivWay Chaos %s | wheels=%d x=%.1f z=%.1f speed=%.1f"),Pass?TEXT("PASS"):TEXT("FAIL"),Drive->Wheels.Num(),Pos.X,Pos.Z,Drive->GetForwardSpeed());
        FPlatformMisc::RequestExit(false);
        bTest=false;
    }
    const auto Hit=RivWay::Nearest({Pos.X*.01,Pos.Y*.01});
    const bool Reset=PC->WasInputKeyJustPressed(EKeys::R);
    if(Reset || Hit.distance>RivWay::RoadHalf || Pos.Z < -100 || Pos.Z>500)
    {
        const FVector Target=Reset ? FVector(-3400,0,35) : FVector(Hit.centre.x*100,Hit.centre.y*100,35);
        const double Yaw=Reset ? 0 : FMath::RadiansToDegrees(Hit.facing(FMath::DegreesToRadians(GetActorRotation().Yaw)));
        SetActorLocationAndRotation(Target,FRotator(0,Yaw,0),false,nullptr,ETeleportType::ResetPhysics);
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
