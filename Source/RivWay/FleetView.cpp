#include "FleetView.h"
#include "RoadGame.h"
#include "PadGameMode.h"
#include "DriveLobby.h"
#include "SharedRoad.h"
#include "VehicleContact.h"
#include "TyreEffects.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr double Degrees=180./RivWay::Pi;
constexpr int Bodies=RivWay::CarCount+3;
constexpr auto& HalfLength=RivWay::HalfLengthCm;
const FVector StudioOrigin(0,0,150000);
FLinearColor RGB(uint32 Hex)
{
    return FLinearColor::FromSRGBColor(FColor(Hex>>16,(Hex>>8)&255,Hex&255));
}
FTransform RoadTransform(const RivWay::Car& State)
{
    RivWay::Point P{State.x,State.y};
    const auto G=RivWay::Gradient(P,State.mainRoad);
    const RivWay::Point F{std::cos(State.heading),std::sin(State.heading)};
    const auto Rot=FRotationMatrix::MakeFromXZ(FVector(F.x,F.y,G.dot(F)),FVector(-G.x,-G.y,1));
    return FTransform(Rot.ToQuat(),FVector(P.x,P.y,RivWay::Surface(P,State.mainRoad))*100);
}
AActor* Rig(UWorld* World)
{
    auto* A=World->SpawnActor<AActor>();
    auto* Base=NewObject<USceneComponent>(A);
    Base->SetMobility(EComponentMobility::Movable);
    A->SetRootComponent(Base);
    A->AddInstanceComponent(Base);
    Base->RegisterComponent();
    return A;
}
UStaticMeshComponent* Part(AActor* Actor,UStaticMesh* Shape,USceneComponent* Parent=nullptr,
                           FVector Centre=FVector::ZeroVector,FVector Scale=FVector::OneVector)
{
    auto* Mesh=NewObject<UStaticMeshComponent>(Actor);
    Actor->AddInstanceComponent(Mesh);
    Mesh->SetupAttachment(Parent ? Parent : Actor->GetRootComponent());
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetStaticMesh(Shape);
    Mesh->SetRelativeLocation(Centre);
    Mesh->SetRelativeScale3D(Scale);
    Mesh->RegisterComponent();
    return Mesh;
}
}

class FRivMesh
{
    FFleetView& Library;
    AActor* Actor=nullptr;
    UStaticMeshComponent* Shell=nullptr;
    UStaticMeshComponent* Wheels[4]{};
    UStaticMeshComponent* Beacon[4]{};
    UStaticMeshComponent* Push[3]{};
    UStaticMeshComponent* Exhaust[4]{};
    FVector Ports[2]{};
    UTextRenderComponent* Plate=nullptr;
    UMaterialInstanceDynamic* Rear=nullptr;
    UMaterialInstanceDynamic* Flashes[2]{};
    int Last=-1,Paint=-1,Rims=-1,Stripe=-1,Studio=0,Flash=-1;
    bool Police=false,Braking=false;
    FString Text;
    double WheelSize=34;
    using Mat=UMaterialInstanceDynamic;
    Mat* Material(uint32 Color,float Gloss,float Emission=0,float Metal=.2f,int Badge=0)
    {
        auto* D=Mat::Create(Library.Finish.Get(),Actor);
        D->SetVectorParameterValue(TEXT("Color"),RGB(Color));
        D->SetVectorParameterValue(TEXT("Finish"),FLinearColor(Gloss,Emission,float(Studio)));
        D->SetScalarParameterValue(TEXT("Metallic"),Metal);
        D->SetScalarParameterValue(TEXT("Roughness"),.80f-.62f*Gloss);
        D->SetScalarParameterValue(TEXT("Badge"),float(Badge));
        return D;
    }
    UStaticMeshComponent* Block(FVector P,FVector Size,Mat* Surface)
    {
        auto* B=Part(Actor,Library.Box.Get(),Shell,P,Size*.01);
        B->SetMaterial(0,Surface);
        return B;
    }
    void LawKit(double Roof,int Length)
    {
        Mat* Dark=Material(0x141925,.24f);
        const double X=Last==2 ? -48 : -20;
        Beacon[0]=Block(FVector(X,0,Roof+1),FVector(24,103,6),Dark);
        Beacon[1]=Block(FVector(X,0,Roof+6),FVector(23,25,6),Material(0xeff5ff,.8f,.3f));
        for(int I=0;I<2;++I)
        {
            Flashes[I]=Material(I ? 0xff0015u : 0x0062ffu,.83f);
            Beacon[I+2]=Block(FVector(X,I ? 30 : -30,Roof+6),FVector(22,36,7),Flashes[I]);
            Push[I]=Block(FVector(Length+6,I ? 41 : -41,37),FVector(8,6,44),Dark);
        }
        Push[2]=Block(FVector(Length+9,0,36),FVector(5,110,7),Dark);
    }
public:
    explicit FRivMesh(FFleetView& Assets):Library(Assets) {}
    void Destroy()
    {
        if(IsValid(Actor)) Actor->Destroy();
        Actor=nullptr;
        Last=-1;
    }
    void Hide()
    {
        if(Actor && !Actor->IsHidden()) Actor->SetActorHiddenInGame(true);
    }
    void Apply(UWorld* W,int Id,const RivWay::Setup& Options,bool Law,bool Room,bool Detailed)
    {
        const int Mode=Room ? (Law ? 2 : 1) : 0;
        const FString Tag=Detailed ? FString(ANSI_TO_TCHAR(Options.plate.data())) : FString();
        if(Last==Id && Paint==Options.paint && Rims==Options.rims && Stripe==Options.stripe &&
           Studio==Mode && Police==Law && Text==Tag)
        {
            if(Actor->IsHidden()) Actor->SetActorHiddenInGame(false);
            return;
        }
        Destroy();
        Actor=Rig(W);
        Studio=Mode;
        Last=Id;
        Paint=Options.paint;
        Rims=Options.rims;
        Stripe=Options.stripe;
        Text=Tag;
        Police=Law;
        Braking=false;
        Flash=-1;
        Shell=Part(Actor,Library.Cars[Id].Get());
        constexpr double Other[3][4]={{276,154,33.5,145},{256,152,32,148},{282,161,35,166}};
        const auto& Chassis=RivWay::Fleet[FMath::Min(Id,RivWay::CarCount-1)];
        const auto& Extra=Other[FMath::Max(0,Id-RivWay::CarCount)];
        const bool Civil=Id>=RivWay::CarCount;
        const double Base=Civil ? Extra[0] : Chassis.wheelbase*100;
        const double Track=Civil ? Extra[1] : Chassis.track*100;
        WheelSize=Civil ? Extra[2] : Chassis.tyre*100;
        const double Roof=Civil ? Extra[3] : Chassis.roof*100;
        const int Length=HalfLength[Id];
        Mat* Bright=Material(0xb5c4d1,.83f,0,.74f);
        Mat* Rotor=Material(0x26282e,.17f,0,.32f);
        Mat* Dark=Material(0x11141a,.26f);
        Rear=Material(0xf20b16,.55f,.77f);
        Shell->SetMaterialByName(TEXT("Paint"),Material(RivWay::Paints[Paint],.91f,0,.4f,Police ? 4 : Stripe));
        Shell->SetMaterialByName(TEXT("Ice"),Material(0xafe7ff,.88f,Room ? 11.7f : 2.3f));
        Shell->SetMaterialByName(TEXT("Glass"),Material(0x0c1119,1.f,0,.88f));
        Shell->SetMaterialByName(TEXT("Lamp"),Rear);
        Shell->SetMaterialByName(TEXT("Trim"),Dark);
        Shell->SetMaterialByName(TEXT("Metal"),Bright);
        constexpr uint32 RimPaint[]={0x56606d,0x242932,0xb7bec9,0xb98446,0xe7ebed,0xba2421};
        Mat* Alloy=Material(RimPaint[Rims%6],.79f,0,.75f);
        Mat* Rubber=Material(0x12151a,.035f,0,.01f);
        Mat* Caliper=Material(0xcd2026,.38f);
        for(int I=0;I<4;++I)
        {
            auto* Wheel=Part(Actor,Library.Cars[Bodies+(Rims%2)].Get(),nullptr,
                FVector((I<2 ? .5 : -.5)*Base,(I%2 ? .5 : -.5)*Track,WheelSize),
                FVector(WheelSize/34,WheelSize/34*(I%2 ? 1 : -1),WheelSize/34));
            Wheel->SetMaterialByName(TEXT("Tyre"),Rubber);
            Wheel->SetMaterialByName(TEXT("Rim"),Alloy);
            Wheel->SetMaterialByName(TEXT("Metal"),Rotor);
            Wheel->SetMaterialByName(TEXT("Lamp"),Caliper);
            Wheels[I]=Wheel;
        }
        if(Police) LawKit(Roof,Length);
        if(Detailed)
        {
            Plate=NewObject<UTextRenderComponent>(Actor);
            Actor->AddInstanceComponent(Plate);
            Plate->SetupAttachment(Shell);
            Plate->SetHorizontalAlignment(EHTA_Center);
            Plate->SetVerticalAlignment(EVRTA_TextCenter);
            Plate->SetTextRenderColor(FColor(18,22,32));
            Plate->SetText(FText::FromString(Text));
            Plate->SetWorldSize(8.8f);
            Plate->SetRelativeLocationAndRotation(FVector(-Length-5,0,46),FRotator(0,180,0));
            Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Plate->RegisterComponent();
            const double Offset=Id==0 || Id==8 || Id==9 ? 12 : 48;
            Mat* Blue=Material(0x007bff,.05f,4);
            Mat* White=Material(0x95faff,.05f,6);
            for(int I=0;I<4;++I)
            {
                const int Side=I%2;
                Ports[Side]=FVector(-Length-7,Side ? Offset : -Offset,Id==8 ? 62 : 29);
                auto* Flame=Part(Actor,Library.Jet.Get(),Shell,Ports[Side]);
                Flame->SetMaterial(0,I<2 ? Blue : White);
                Flame->SetRelativeRotation(FRotator(90,0,0));
                Flame->SetCastShadow(false);
                Exhaust[I]=Flame;
            }
        }
    }
    void Pose(const RivWay::Car& State,const FTransform& Position,double Clock,bool Sirens,bool Boost=false)
    {
        Actor->SetActorTransform(Position);
        Shell->SetRelativeRotation(FRotator(State.longitudinalG*1.5,0,-State.lateralG*2.));
        const float Rotation=float(-Degrees*State.wheelAngle);
        for(int I=0;I<4;++I)
            Wheels[I]->SetRelativeRotation(FRotator(Rotation,I<2 ? Degrees*State.steer : 0.,0.));
        const bool Stop=State.longitudinalG<-.35;
        if(Stop!=Braking)
        {
            Braking=Stop;
            Rear->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.55f,Stop ? 4.8f : .77f,float(Studio)));
        }
        if(Police)
        {
            const int Step=Sirens ? int(Clock*12)%6 : 6;
            if(Step!=Flash)
            {
                Flash=Step;
                for(int I=0;I<2;++I)
                {
                    const bool Active=(Step==I*3 || Step==I*3+2);
                    Flashes[I]->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.8f,Active ? 11.f : .22f,float(Studio)));
                }
            }
        }
        if(!Text.IsEmpty())
            for(int I=0;I<4;++I)
            {
                auto* Flame=Exhaust[I];
                Flame->SetVisibility(Boost);
                if(Boost)
                {
                    const double Len=(I<2 ? 41 : 27)*(1+.27*std::sin(Clock*59+I*4));
                    const double Radius=I<2 ? .105 : .077;
                    Flame->SetRelativeScale3D(FVector(Radius,Radius,Len*.01));
                    Flame->SetRelativeLocation(Ports[I%2]+FVector(-Len*.5,0,0));
                }
            }
    }
};

void FFleetView::Sites(UWorld* World)
{
    auto Material=[&](uint32 Hex,float Emission=0.f)
    {
        auto* M=UMaterialInstanceDynamic::Create(Finish.Get(),Hangar);
        M->SetVectorParameterValue(TEXT("Color"),RGB(Hex));
        M->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.31f,Emission,0));
        M->SetScalarParameterValue(TEXT("Metallic"),.18f);
        M->SetScalarParameterValue(TEXT("Roughness"),.65f);
        return M;
    };
    auto* Concrete=Material(0x96a2ab);
    auto* Glass=Material(0x13212c);
    auto* Trim=Material(0xf4f3e9,.25f);
    auto* Aqua=Material(0x25f3ab,1.6f);
    auto* Fire=Material(0xff8123,.92f);
    auto* Police=Material(0x1585ff,1.6f);
    auto* Light=Material(0xe5faff,2.9f);
    for(bool Patrol:{false,true}) for(const auto& Site:RivWay::Roadside(Patrol))
    {
        if(Patrol && Site.bay) continue;
        auto* Orange=Patrol ? Police : Fire;
        RivWay::Car Anchor;
        Site.lane.Place(Anchor,0);
        if(Site.bay)
        {
            const auto Centre=Site.Centre();
            Anchor.x=Centre.x; Anchor.y=Centre.y;
            Anchor.heading=Site.bay->forward.heading();
        }
        const double Edge=Site.lane.Road().startWidth+1.7;
        auto* Assembly=Rig(World);
        Stops.Add(Assembly);
        Assembly->SetActorTransform(RoadTransform(Anchor));
        auto Block=[&](FVector P,FVector Size,UMaterialInstanceDynamic* Surface)
        {
            auto* Component=Part(Assembly,Box.Get(),nullptr,P*100,Size);
            Component->SetMaterial(0,Surface);
            Component->SetCullDistance(64000);
        };
        if(Site.garage>=0)
        {
            // Pull-in workshop on the outside of the guard rail. Its trigger
            // stays on the driveable shoulder and works from both directions.
            Block({0,Edge+4.75,1.6},{16,9.5,7.8},Glass);
            Block({0,Edge+4.75,5.65},{16.8,10.4,.4},Concrete);
            Block({0,Edge-.52,5.55},{16.8,.3,.42},Orange);
            for(int I=-1;I<=1;++I)
            {
                Block({5.1*I,Edge-.05,2.1},{4.66,.16,4.2},Concrete);
                Block({5.1*I,Edge-.11,2.8},{4.48,.15,.67},Glass);
                Block({5.1*I,Edge-.3,4.55},{4.05,.25,.095},Light);
                for(int J=0;J<=5;++J)
                    Block({5.1*I,Edge-.15,.3+J*.4},{4.57,.03,.047},Glass);
            }
            for(int A:{-1,1})
            {
                Block({7.92*A,Edge+4.3,2.8},{.4,8.8,1.7},Orange);
                Block({8.1*A,Edge+4.3,2.8},{.2,5.3,.27},Light);
            }
            continue;
        }
        // The workshop canopy only spans the side lane. Pumps and the
        // service booth sit outside the driveable envelope.
        Block({0,0,5.44},{14.8,11.35,.65},Glass);
        Block({0,0,5.85},{15,11.55,.18},Trim);
        Block({0,0,5.14},{15,11.55,.11},Aqua);
        Block({0,8.35,1.42},{15.5,6.1,6.6},Glass);
        Block({0,8.35,4.79},{16,6.5,.35},Concrete);
        Block({0,5.17,2.8},{14.8,.15,1.7},Concrete);
        Block({0,5.03,3.96},{15,.18,.14},Aqua);
        for(int I=-2;I<=2;++I)
            Block({I*2.87,5.06,2.8},{2.7,.15,1.5},Glass);
        for(int A:{-1,1})
        {
            Block({A*7.42,0,5.53},{.16,11.5,.32},Aqua);
            Block({A*5.,0,5.02},{.39,9.1,.075},Light);
            Block({0,A*5.03,-.13},{14.9,.62,.59},Concrete);
            Block({0,A*5.03,1.15},{1.84,.65,2.1},Trim);
            Block({0,A*5.03,1.64},{1.96,.73,.89},Glass);
            Block({0,A*5.03,.48},{1.88,.75,.26},Aqua);
            for(int B:{-1,1})
            {
                Block({B*5.4,A*5.,2.51},{.56,.56,5.28},Trim);
                Block({B*5.4,A*5.,3.9},{.62,.62,1.36},Aqua);
            }
            Block({A*7.3,0,5.82},{.46,3.2,2.32},Glass);
            Block({A*7.56,0,5.88},{.08,1.75,.49},Aqua);
            Block({A*7.56,0,5.88},{.08,.49,1.75},Aqua);
        }
    }
}

void FFleetView::Create(APadCar& Player)
{
    const FString Root=TEXT("/Game/Models/Vehicles/Fleet/");
    const TCHAR* Extra[]={TEXT("Saloon"),TEXT("Hatch"),TEXT("Wagon"),TEXT("Wheel"),TEXT("WheelGT")};
    for(int I=0;I<Bodies+2;++I)
    {
        const FString Name=I<RivWay::CarCount ? FString(ANSI_TO_TCHAR(RivWay::Fleet[I].mesh)) : FString(Extra[I-RivWay::CarCount]);
        Cars.Emplace(LoadObject<UStaticMesh>(nullptr,*(Root+TEXT("SM_")+Name)));
        if(I<RivWay::CarCount)
            Thumbs.Emplace(LoadObject<UTexture2D>(nullptr,*(Root+TEXT("T_")+Name)));
    }
    TerrainMap.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_IslandAtlas")));
    Finish.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Enamel"))));
    Box.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Jet.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone")));
    auto* W=Player.GetWorld();
    Rubber=Rig(W);
    Tyres=MakeShared<FTyreEffects>();
    if(!Tyres->Create(Rubber,LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_TyreFX"))))) Tyres.Reset();
    Hangar=Rig(W);
    Hangar->SetActorLocation(StudioOrigin);
    Walls=UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Workshop"))),Hangar);
    if(!ensure(Ready())) return;
    auto Plane=[&](FVector Centre,FVector Size)
    {
        auto* B=Part(Hangar,Box.Get(),nullptr,Centre,Size*.01);
        B->SetMaterial(0,Walls);
        B->SetCastShadow(true);
    };
    Plane(FVector(0,0,-6),FVector(2820,2420,12));
    Plane(FVector(0,0,906),FVector(2820,2420,12));
    for(int Sign:{-1,1})
    {
        Plane(FVector(1406*Sign,0,450),FVector(12,2420,900));
        Plane(FVector(0,1206*Sign,450),FVector(2820,12,900));
    }
    Sites(W);
    Camera=W->SpawnActor<ACameraActor>(StudioOrigin,FRotator::ZeroRotator);
    auto* Cam=Camera->GetCameraComponent();
    Cam->SetConstraintAspectRatio(false);
    auto& Post=Cam->PostProcessSettings;
    Post.bOverride_VignetteIntensity=true;
    Post.VignetteIntensity=.79f;
    Post.bOverride_ColorGain=true;
    Post.ColorGain=FVector4(1.0,.98,.96,.74);
    Post.bOverride_ColorSaturation=true;
    Post.ColorSaturation=FVector4(1.,1.,1.,.78);
    Post.bOverride_ColorContrast=true;
    Post.ColorContrast=FVector4(1.,1.,1.,1.064);
    Post.bOverride_BloomIntensity=true;
    Post.BloomIntensity=1.04f;
    Post.bOverride_BloomThreshold=true;
    Post.BloomThreshold=.52f;
    Post.bOverride_SceneFringeIntensity=true;
    Post.SceneFringeIntensity=.42f;
    for(int I=0;I<RivWay::BotCount+2;++I) Models.Add(MakeShared<FRivMesh>(*this));
}
bool FFleetView::Skidding() const { return Tyres && Tyres->HasTracks(); }
bool FFleetView::Ready() const
{
    if(!Tyres || !TerrainMap || !Finish || !Box || !Jet || !Walls || Cars.Num()!=Bodies+2 || Thumbs.Num()!=RivWay::CarCount) return false;
    for(const auto& Mesh:Cars) if(!Mesh) return false;
    for(const auto& Image:Thumbs) if(!Image) return false;
    return true;
}
void FFleetView::Destroy()
{
    for(auto& Mesh:Models) Mesh->Destroy();
    Models.Reset();
    for(auto* Site:Stops) if(IsValid(Site)) Site->Destroy();
    Stops.Reset();
    if(IsValid(Hangar)) Hangar->Destroy();
    if(IsValid(Fragments)) Fragments->Destroy();
    Fragments=nullptr;
    Tyres.Reset();
    if(IsValid(Rubber)) Rubber->Destroy();
    Rubber=nullptr;
    Debris.Reset();
    if(IsValid(Camera)) Camera->Destroy();
    Hangar=nullptr;
    Camera=nullptr;
    Walls=nullptr;
}
void FFleetView::Studio(APadCar& Player,const FRivGame& Game,double Dt)
{
    const bool Home=Game.Page==ERivPage::Garage || Game.Page==ERivPage::Records ||
                    Game.Page==ERivPage::Goals || Game.Page==ERivPage::Friends || Game.Page==ERivPage::Help ||
                    Game.Page==ERivPage::Settings;
    const bool Paint=Game.Page==ERivPage::Personalise;
    const bool Rear=Paint && (Game.Row==3 || Game.bPlate);
    const bool Upgrade=Game.Page==ERivPage::Performance || Game.Page==ERivPage::Equipment;
    const double Target=Rear ? -2.87 : Upgrade ? -1.74 : Paint ? -1.22 : Home ? -.78 : -1.02;
    const double S=1-std::exp(-Dt*4.7);
    const double Size=HalfLength[Game.Model()]/251.;
    const double Roof=RivWay::Fleet[Game.Model()].roof*100;
    Angle+=S*(Target+.085*std::sin(Game.Clock*.18)-Angle);
    Radius+=S*((Rear ? 517 : Home ? 746 : 943)*(.49+.51*Size)-Radius);
    Elevation+=S*((Rear ? 103 : Paint && Game.Row==1 ? 94 : 157)+12*std::cos(Game.Clock*.21)-Elevation);
    Focus+=S*((Home ? .55 : .29)*Roof-Focus);
    Pan+=S*((Rear ? 17 : Home ? 82 : 84)-Pan);
    Fov+=S*((Home ? 44. : 42.)-Fov);
    FVector Axis(std::cos(Angle),std::sin(Angle),0);
    const FVector Offset(-Axis.Y,Axis.X,0);
    const FVector Aim=StudioOrigin+Offset*Pan+FVector(0,0,Focus);
    const FVector Position=StudioOrigin+Axis*Radius+Offset*Pan+FVector(0,0,Elevation);
    Camera->SetActorLocationAndRotation(Position,(Aim-Position).Rotation());
    Camera->GetCameraComponent()->SetFieldOfView(float(Fov));
    auto& Post=Camera->GetCameraComponent()->PostProcessSettings;
    Post.bOverride_DepthOfFieldFstop=true;
    Post.DepthOfFieldFstop=1.45f;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=Paint ? -.32f : -.93f;
    Post.bOverride_DepthOfFieldFocalDistance=true;
    Post.DepthOfFieldFocalDistance=float(Radius-100);
    Camera->GetCameraComponent()->PostProcessBlendWeight=1;
    auto* PC=Player.GetWorld()->GetFirstPlayerController();
    if(PC && PC->GetViewTarget()!=Camera) PC->SetViewTarget(Camera);
}
void FFleetView::Introduction(APadCar& Player,const FRivGame& Game)
{
    // One continuous tracking shot from the nose around to the chase camera.
    const double T=RivWay::Smooth(1-Game.Run.countdown/3.45);
    const double A=-.46-T*(RivWay::Pi-.46);
    const auto Transform=Player.GetActorTransform();
    const FVector Eye=Transform.TransformPosition(FVector(675*std::cos(A),613*std::sin(A),92+175*T));
    const FVector Aim=Transform.TransformPosition(FVector(-16+192*T,0,71+21*T));
    Camera->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
    Camera->GetCameraComponent()->SetFieldOfView(float(48+T*30));
    Camera->GetCameraComponent()->PostProcessBlendWeight=0;
    auto* PC=Player.GetWorld()->GetFirstPlayerController();
    if(PC && PC->GetViewTarget()!=Camera) PC->SetViewTarget(Camera);
}
FTransform FFleetView::Accident(APadCar& Player,const FRivGame& Game)
{
    const auto& Shot=Game.Run.crash;
    const auto Source=Player.GetActorTransform();
    const double Time=FMath::Clamp(Shot.Time(),0.,RivWay::CrashShot::Duration);
    const double Speed=RivWay::Limit(Shot.force/90.,.23,1.);
    const double Sign=Shot.side;
    // A short slow-motion shot. The shell rotates about its centre of mass,
    // following a gravity arc and a smaller rebound before coming to rest.
    const double Height=75.+185.*Speed;
    const double Flight=std::sqrt(8*Height/981.);
    const double Seconds=Time*.68;
    const double U=RivWay::Limit(Seconds/Flight,0,1);
    const double Bounce=RivWay::Limit((Seconds-Flight)/(.32*Flight),0,1);
    const double Lift=4*Height*(U*(1-U)+.105*Bounce*(1-Bounce));
    const double Drag=1-std::exp(-1.42*Seconds);
    const double Spin=Sign*(Speed>.61 ? 360*RivWay::Smooth(U) : 38*std::sin(U*RivWay::Pi));
    const FRotator Tilt(-19*std::sin(U*2*RivWay::Pi)-6*std::sin(Bounce*RivWay::Pi),
        Sign*(37+121*Speed)*Drag,Spin+Sign*12*std::sin(Bounce*RivWay::Pi));
    const FVector Offset((365.+750.*Speed)*Drag,Sign*102*Drag,0.);
    const FVector Pivot(0,0,67);
    const FVector Centre=Offset+Pivot+FVector(0,0,Lift);
    const FTransform Body=FTransform(Tilt,Centre-Tilt.RotateVector(Pivot))*Source;
    const FVector EyeLocal(310+76*Time,-Sign*(526+220*Drag),95+205*Drag+72*U);
    const FVector Eye=Source.TransformPosition(EyeLocal);
    const FVector AimPoint=Source.TransformPosition(Centre+FVector(71*(1-U),0,0));
    auto Track=(AimPoint-Eye).Rotation();
    Track.Roll=Sign*(8*(1-Drag)+std::sin(Time*43)*2.7*std::exp(-4*Time));
    Camera->SetActorLocationAndRotation(Eye,Track);
    auto* Lens=Camera->GetCameraComponent();
    Lens->SetFieldOfView(float(58+13*Drag));
    Lens->PostProcessBlendWeight=.68f;
    Lens->PostProcessSettings.bOverride_DepthOfFieldFstop=false;
    Lens->PostProcessSettings.bOverride_DepthOfFieldFocalDistance=false;
    auto* World=Player.GetWorld();
    auto* PC=World->GetFirstPlayerController();
    if(PC && PC->GetViewTarget()!=Camera) PC->SetViewTarget(Camera);
    if(!Fragments)
    {
        Fragments=Rig(World);
        auto* Metal=UMaterialInstanceDynamic::Create(Finish.Get(),Fragments);
        Metal->SetVectorParameterValue(TEXT("Color"),RGB(0x323944));
        Metal->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.78f,0,0));
        auto* Spark=UMaterialInstanceDynamic::Create(Finish.Get(),Fragments);
        Spark->SetVectorParameterValue(TEXT("Color"),RGB(0xffa026));
        Spark->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.47f,13.f,0));
        for(int I=0;I<72;++I)
        {
            auto* Shard=Part(Fragments,Box.Get());
            Shard->SetMaterial(0,I<24 ? Metal : Spark);
            Shard->SetCastShadow(I<24);
            Debris.Add(Shard);
        }
    }
    Fragments->SetActorHiddenInGame(false);
    Fragments->SetActorTransform(Source);
    for(int I=0;I<Debris.Num();++I)
    {
        auto* PartMesh=Debris[I];
        const bool Ember=I>=24;
        const double A=2.3999632*I;
        const double SpeedXY=(240+(I*193)%606)*(Ember ? 1.22 : .88);
        const double Up=(Ember ? 158 : 297)+(I*113)%525;
        const double Travel=Seconds*(Ember ? 1.3 : 1.);
        const double Land=(Up+std::sqrt(Up*Up+2*981*68))/981.;
        const double Step=FMath::Min(Travel,Land);
        const double Fall=FMath::Max(0.,Travel-Land);
        const double Range=Step+.14*(1-std::exp(-3*Fall));
        const double Vertical=68+Up*Step-490.5*Step*Step+FMath::Max(0.,Fall*(Up*.26-490.5*Fall));
        const FVector P(125.+Range*(233+SpeedXY*std::cos(A)),Range*SpeedXY*std::sin(A),Vertical+2);
        PartMesh->SetVisibility(!Ember || Travel<Land);
        const auto Rot=Ember ? FVector(233+SpeedXY*std::cos(A),SpeedXY*std::sin(A),Up-981*Travel).Rotation() :
            FRotator(204*Step*std::sin(A),96*I+Step*532,413*Step*std::cos(A));
        PartMesh->SetRelativeLocationAndRotation(P,Rot);
        PartMesh->SetRelativeScale3D(Ember ? FVector(.105,.009,.009) :
            FVector(.04+.019*(I%7),.025+.013*(I%5),.015));
    }
    return Body;
}
void FFleetView::Update(APadCar& Player,const FRivGame& Game,double Dt)
{
    if(!Camera) return;
    const auto& S=Game.Run;
    const bool Room=Game.InGarage();
    const bool Police=S.profile.police;
    if(Room!=bStudio || Police!=bPolice || Game.Clock<=Dt)
    {
        bStudio=Room;
        bPolice=Police;
        Hangar->SetActorHiddenInGame(!Room);
        for(auto* Site:Stops) Site->SetActorHiddenInGame(Room);
        Walls->SetVectorParameterValue(TEXT("Tone"),Police ? FLinearColor(.31f,.56f,.99f) : FLinearColor(1,.625f,.31f));
    }
    auto* World=Player.GetWorld();
    const bool Emergency=S.suspects || S.RacePolice() || S.Kind()==RivWay::Event::Response || S.pursuit;
    Models[0]->Apply(World,Game.Model(),Game.Look(),Police,Room,true);
    const bool Impact=!Room && S.crash.Active();
    if(Fragments && !Impact && !Fragments->IsHidden()) Fragments->SetActorHiddenInGame(true);
    const FTransform Body=Room ? FTransform(StudioOrigin) : Impact ? Accident(Player,Game) : Player.GetActorTransform();
    Models[0]->Pose(Room ? RivWay::Car{} : Player.State,Body,
                    Game.Clock,Room || Emergency,!Room && S.boosting);
    if(Room) Studio(Player,Game,Dt);
    else if(S.phase==RivWay::Phase::Intro) Introduction(Player,Game);
    else if(auto* PC=World->GetFirstPlayerController(); !Impact && PC && PC->GetViewTarget()==Camera)
        PC->SetViewTarget(&Player);
    const RivWay::Point Me{Player.State.x,Player.State.y};
    for(int I=0;I<RivWay::BotCount;++I)
    {
        const auto& B=S.bots[I];
        auto& Graphic=*Models[I+1];
        if(Room || !B.active || (Me-B.Pos()).length()>510) { Graphic.Hide(); continue; }
        RivWay::Setup Look;
        Look.paint=B.paint;
        if(B.role==RivWay::Role::Racer) Look.rims=B.model%4;
        Graphic.Apply(World,B.model,Look,B.Cop(),false,false);
        Graphic.Pose(B.body,RoadTransform(B.body),Game.Clock+.19*I,B.Responding() || (B.Cop() && Emergency),B.boosting);
    }
    auto& Peer=*Models.Last();
    const auto* Other=Player.Lobby ? Player.Lobby->Other() : nullptr;
    if(!Room && Other)
    {
        const auto& Friend=Player.Lobby->Style();
        Peer.Apply(World,Friend.model,Friend.Look(),Police,false,false);
        Peer.Pose(*Other,RoadTransform(*Other),Game.Clock,Emergency,Player.Lobby->FriendBoost());
    }
    else Peer.Hide();
    Tyres->Update(S,Player.State,Other,Other ? Player.Lobby->Style().model : 0,Game.OnRoad() ? Dt : 0,!Room);
}
