#include "FleetView.h"
#include "RivDetailMesh.h"
#include "RoadGame.h"
#include "PadGameMode.h"
#include "DriveLobby.h"
#include "SharedRoad.h"
#include "VehicleContact.h"
#include "Pavement.h"
#include "TyreEffects.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr double Degrees=180./RivWay::Pi;
constexpr int Bodies=RivWay::CarCount+3;
enum : int { CaliperKit=2*Bodies,YokeKit,SteeringKit,PatrolKit,NudgeBarKit,
    PilotKit,CommuterKit,RaceLidKit,CapKit,UpperArmKit,ForearmKit,GloveKit,KitCount };
constexpr auto& HalfLength=RivWay::HalfLengthCm;
const FVector StudioOrigin(0,0,150000);
FLinearColor RGB(uint32 Hex)
{
    return FLinearColor::FromSRGBColor(FColor(Hex>>16,(Hex>>8)&255,Hex&255));
}
FTransform RoadTransform(const RivWay::Car& State)
{
    RivWay::Point P{State.x,State.y};
    const auto G=RivWay::Pavement::Grade(P,State.mainRoad);
    const RivWay::Point F{std::cos(State.heading),std::sin(State.heading)};
    const auto Rot=FRotationMatrix::MakeFromXZ(FVector(F.x,F.y,G.dot(F)),FVector(-G.x,-G.y,1));
    return FTransform(Rot.ToQuat(),FVector(P.x,P.y,RivWay::Pavement::Height(P,State.mainRoad))*100);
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
    auto* Mesh=NewObject<URivDetailMesh>(Actor);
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
    UStaticMeshComponent* Calipers[4]{};
    UStaticMeshComponent* Yoke=nullptr;
    FVector Hubs[4]{};
    FVector Thrust{};
    double BrakeOffset=0.;
    UStaticMeshComponent* Exhaust[4]{};
    FVector Ports[2]{};
    UMaterialInstanceDynamic* Rear=nullptr;
    UMaterialInstanceDynamic* Flashes[2]{};
    int Detail=-1,Last=-1,Paint=-1,Rims=-1,Stripe=-1,Studio=0,Flash=-1;
    bool Police=false,Braking=false;
    FString Text;
    using Mat=UMaterialInstanceDynamic;
    Mat* Material(uint32 Color,float Gloss,float Emission=0,float Metal=0.f,int Badge=0)
    {
        auto* D=Mat::Create(Library.Finish.Get(),Actor);
        D->SetVectorParameterValue(TEXT("Color"),RGB(Color));
        D->SetVectorParameterValue(TEXT("Finish"),FLinearColor(Gloss,Emission,float(Studio)));
        D->SetScalarParameterValue(TEXT("Metallic"),Metal>=.29f ? Metal : 0.f);
        D->SetScalarParameterValue(TEXT("Roughness"),.80f-.62f*Gloss);
        D->SetScalarParameterValue(TEXT("Badge"),float(Badge));
        return D;
    }
    FVector Socket(FName Name) const
    {
        return Shell->GetSocketTransform(Name,RTS_Component).GetLocation();
    }
    struct Rider
    {
        UStaticMeshComponent *Jacket=nullptr,*Head=nullptr;
        UStaticMeshComponent *Upper[2]{},*Lower[2]{},*Hands[2]{};
        FVector Shoulders[2]{};
    } Driver;
    void SeatDriver()
    {
        const bool Civil=Last>=RivWay::CarCount;
        const FVector Seat=Socket(TEXT("DriverSeat"));
        const double Height=Civil ? 1.055 : FMath::Clamp(
            (RivWay::Fleet[Last].roof*100.-6.8-Seat.Z)/84.4,.89,1.085);
        auto Body=[&](int Index,FVector Point,FVector Size=FVector::OneVector)
        {
            auto* Component=Part(Actor,Library.Cars[Index].Get(),Shell,Point,Size);
            Component->SetCullDistance(4650.f);
            return Component;
        };
        Mat* Cloth=Material(Civil ? 0x465468 : Police ? 0x162234 : 0x283141,.18f,0,.037f);
        auto* Jacket=Body(Civil ? CommuterKit : PilotKit,Seat,FVector(1,1,Height));
        Jacket->SetMaterialByName(TEXT("Team"),Cloth);
        Driver.Jacket=Jacket;
        auto Pivot=[&](FName Name)
        {
            return Jacket->GetRelativeTransform().TransformPosition(
                Jacket->GetSocketTransform(Name,RTS_Component).GetLocation());
        };
        Driver.Head=Body(Civil ? CapKit : RaceLidKit,Pivot(TEXT("Neck")),FVector(1,1,Height));
        Driver.Head->SetMaterialByName(TEXT("Team"),Cloth);
        if(!Civil) Driver.Head->SetMaterialByName(TEXT("Helmet"),
            Material(Police ? 0xd9e2ec : RivWay::Paints[Paint],.783f,0,.349f));
        for(int I=0;I<2;++I)
        {
            Driver.Shoulders[I]=Pivot(I ? TEXT("ShoulderR") : TEXT("ShoulderL"));
            const auto& Point=Driver.Shoulders[I];
            Driver.Upper[I]=Body(UpperArmKit,Point);
            Driver.Lower[I]=Body(ForearmKit,Point);
            Driver.Upper[I]->SetMaterialByName(TEXT("Team"),Cloth);
            Driver.Lower[I]->SetMaterialByName(TEXT("Team"),Cloth);
            Driver.Hands[I]=Body(GloveKit,Point,FVector(1,I ? 1 : -1,1));
        }
    }
    void PoseDriver(const RivWay::Car& Car,double Clock,double Twist)
    {
        if(!Driver.Jacket) SeatDriver();
        const bool Civil=Last>=RivWay::CarCount;
        const double Look=FMath::Clamp(Car.steer*Degrees*1.4+Car.lateralG*3.8,-24.,24.);
        Driver.Head->SetRelativeRotation(FRotator(-3.+1.6*Car.longitudinalG+.37*std::sin(Clock*2.13),
                                                  Look,FMath::Clamp(Car.lateralG*3.2,-5.,5.)));
        // The driver regrips during high-lock parking turns. Independent
        // left/right elbow targets keep the arms clear of the console.
        const FRotator Grip(-16.39,0,FMath::Clamp(Twist,-64.,64.));
        const double Radius=Civil ? 18.5 : 17.;
        auto Limb=[](UStaticMeshComponent* Component,const FVector& A,const FVector& B)
        {
            const auto Delta=B-A;
            const auto Rotation=FRotationMatrix::MakeFromXZ(Delta,FVector::UpVector).ToQuat();
            Component->SetRelativeLocationAndRotation(A,Rotation);
            Component->SetRelativeScale3D(FVector(Delta.Size()/30.,1.,1.));
        };
        for(int I=0;I<2;++I)
        {
            const double K=I ? 1. : -1.;
            const auto Palm=Yoke->GetRelativeLocation()+Grip.RotateVector(
                FVector(0,K*Radius*.991,Radius*.134));
            const auto Wrist=Palm+Grip.RotateVector(FVector(-5.6,K*1.4,0));
            const auto& Start=Driver.Shoulders[I];
            const auto Axis=(Wrist-Start).GetSafeNormal();
            const FVector Down=FVector::VectorPlaneProject(FVector(0,K*.349,-1.),Axis).GetSafeNormal();
            const double Reach=FVector::Distance(Start,Wrist);
            const double Length=FMath::Max(29.5,Reach*.509);
            const double Offset=FMath::Sqrt(FMath::Max(0.,Length*Length-.25*Reach*Reach));
            const FVector Elbow=Start+(Wrist-Start)*.518+Down*Offset;
            Limb(Driver.Upper[I],Start,Elbow);
            Limb(Driver.Lower[I],Elbow,Wrist);
            Driver.Hands[I]->SetRelativeLocationAndRotation(Palm,Grip);
        }
    }
    void LawKit()
    {
        auto* Beacon=Part(Actor,Library.Cars[PatrolKit].Get(),Shell,Socket(TEXT("Beacon")));
        for(int I=0;I<2;++I)
        {
            Flashes[I]=Material(I ? 0xff0015u : 0x0062ffu,.83f);
            Beacon->SetMaterialByName(I ? TEXT("SirenRed") : TEXT("SirenBlue"),Flashes[I]);
        }
        Part(Actor,Library.Cars[NudgeBarKit].Get(),Shell,Socket(TEXT("Pushbar")));
    }
    void StartJets()
    {
        // Defer the four components until a driver actually presses boost.
        Mat* Blue=Material(0x007bff,.05f,4);
        Mat* White=Material(0x95faff,.05f,6);
        const bool Overhead=Last==7;
        const FRotator JetAngle(Overhead ? 36.2 : 90.,0.,0.);
        Thrust=JetAngle.RotateVector(FVector::UpVector);
        Ports[0]=Socket(TEXT("ExhaustL"));
        Ports[1]=Socket(TEXT("ExhaustR"));
        for(int I=0;I<4;++I)
        {
            auto* Flame=Part(Actor,Library.Jet.Get(),Shell,Ports[I%2]);
            Flame->SetMaterial(0,I<2 ? Blue : White);
            Flame->SetRelativeRotation(JetAngle);
            Flame->SetCastShadow(false);
            Flame->SetCullDistance(9400.f);
            Exhaust[I]=Flame;
        }
    }
public:
    explicit FRivMesh(FFleetView& Assets):Library(Assets) {}
    void Destroy()
    {
        if(IsValid(Actor)) Actor->Destroy();
        Actor=nullptr;
        Driver=Rider{};
        for(auto& Flame:Exhaust) Flame=nullptr;
        Last=-1;
    }
    void Hide()
    {
        if(Actor && !Actor->IsHidden()) Actor->SetActorHiddenInGame(true);
    }
    void Apply(UWorld* W,int Id,const RivWay::Setup& Options,bool Law,bool Room,int Quality,int Number=0)
    {
        const int Mode=Room ? (Law ? 2 : 1) : 0;
        const FString Tag=Number ? FString::Printf(TEXT("%s %03d"),Law ? TEXT("PD") : TEXT("RW"),
            (119+Number*183+Id*37)%1000) : FString(ANSI_TO_TCHAR(Options.plate.data()));
        if(Last==Id && Detail==Quality && Paint==Options.paint && Rims==Options.rims && Stripe==Options.stripe &&
           Studio==Mode && Police==Law && Text==Tag)
        {
            if(Actor->IsHidden()) Actor->SetActorHiddenInGame(false);
            return;
        }
        Destroy();
        Actor=Rig(W);
        Detail=Quality;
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
        const bool Civil=Id>=RivWay::CarCount;
        Rear=Material(0xf20b16,.59f,.73f);
        Shell->SetMaterialByName(TEXT("Paint"),Material(RivWay::Paints[Paint],.932f,0,.49f,Police ? 4 : Stripe));
        Shell->SetMaterialByName(TEXT("Ice"),Material(0xbde7ff,.86f,Room ? (Id==9 ? 68.f : 22.f) : 3.11f));
        Shell->SetMaterialByName(TEXT("Lamp"),Rear);
        constexpr uint32 RimPaint[]={0x8994a1,0x242932,0xb7bec9,0xb98446,0xe7ebed,0xba2421};
        const bool Black=Id==1 || Id==2 || Id==6 || Id==8 || Id==9;
        Mat* Alloy=Material(!Rims && Black ? 0x333840 : RimPaint[Rims%6],.81f,0,.79f);
        Mat* Brake=Material(Civil ? 0x58585d : Id==7 ? 0xb4e936 : Id==5 ? 0xf4cf33 : 0xe72a16,.63f,0,.38f);
        // The four centres, track, rolling radius and column all come from
        // sockets on the specific body, also used for the menu portraits.
        const double WheelSize=Socket(TEXT("Axle0")).Z;
        const double Scale=WheelSize/34.;
        // The rim carries a point on the outer radius, halfway between
        // the friction faces. Scale the carrier in-plane only, keeping
        // the pad clearance independent of rotor diameter.
        const auto* Wheel=Library.Cars[Bodies+Id].Get();
        const auto* BrakeSeat=Wheel ? Wheel->FindSocket(TEXT("BrakeOuter")) : nullptr;
        const auto Seat=BrakeSeat ? BrakeSeat->RelativeLocation : FVector(20.,4.,0.);
        BrakeOffset=Seat.Y*Scale;
        for(int I=0;I<4;++I)
        {
            const FVector Size(Scale,Scale*(I%2 ? 1 : -1),Scale);
            const FName Axle(*FString::Printf(TEXT("Axle%d"),I));
            Hubs[I]=Socket(Axle);
            // Rotate the left tyre half a turn about its vertical axis.
            // Reflecting just Y also reverses the moulded sidewall text.
            Wheels[I]=Part(Actor,Library.Cars[Bodies+Id].Get(),nullptr,Hubs[I],FVector(Size.Y,Size.Y,Size.Z));
            Wheels[I]->SetMaterialByName(TEXT("Rim"),Alloy);
            const FVector CarrierSize(Size.X*Seat.X/20.,Size.Y,Size.Z*Seat.X/20.);
            Calipers[I]=Part(Actor,Library.Cars[CaliperKit].Get(),nullptr,Hubs[I],CarrierSize);
            Calipers[I]->SetMaterialByName(TEXT("Caliper"),Brake);
            Calipers[I]->SetCullDistance(3650.f);
        }
        Yoke=Part(Actor,Library.Cars[Civil ? SteeringKit : YokeKit].Get(),Shell,Socket(TEXT("Column")));
        Yoke->SetCullDistance(2850.f);
        if(Police) LawKit();
        if(!Text.IsEmpty())
        {
            auto* Plate=NewObject<UTextRenderComponent>(Actor);
            Actor->AddInstanceComponent(Plate);
            Plate->SetupAttachment(Shell);
            Plate->SetHorizontalAlignment(EHTA_Center);
            Plate->SetVerticalAlignment(EVRTA_TextCenter);
            Plate->SetTextRenderColor(FColor(18,22,32));
            Plate->SetText(FText::FromString(Text));
            Plate->SetWorldSize(8.35f);
            Plate->SetRelativeLocationAndRotation(Socket(TEXT("Plate")),FRotator(0,180,0));
            Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Plate->SetCastShadow(false);
            Plate->SetCullDistance(3650.f);
            Plate->RegisterComponent();
        }
        const auto Range=RivWay::Graphics::Select(Detail);
        TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
        for(auto* Item:Parts)
        {
            if(auto* Panel=Cast<URivDetailMesh>(Item)) Panel->SetDetail(Detail);
            if(Item->LDMaxDrawDistance>0.f)
                Item->SetCullDistance(float(Range.Visible(FMath::RoundToInt(Item->LDMaxDrawDistance))));
        }
    }
    void Pose(const RivWay::Car& State,const FTransform& Position,double Clock,bool Sirens,bool Boost=false,bool Inside=true,bool Airborne=false)
    {
        Actor->SetActorTransform(Position);
        // Keep wheel contact patches on the road as the sprung body rolls.
        const double Pitch=FMath::Clamp(State.longitudinalG*1.27,-1.05,1.16);
        const double Roll=FMath::Clamp(-State.lateralG*1.63,-1.29,1.29);
        const FVector Up=Position.GetUnitAxis(EAxis::Z);
        double Load=0.;
        const double Twist=Degrees*State.steer*11.8;
        Yoke->SetRelativeRotation(FRotator(-16.39,0,Twist));
        if(!Studio && Inside) PoseDriver(State,Clock,Twist);
        const double Rotation=-Degrees*State.wheelAngle;
        for(int I=0;I<4;++I)
        {
            const double Yaw=I<2 ? Degrees*State.steer : 0.;
            auto Hub=Hubs[I];
            if(!Studio && !Airborne)
            {
                const auto Print=Position.TransformPosition(FVector(Hub.X,Hub.Y,0.));
                const auto Lift=RivWay::Pavement::Travel({Print.X*.01,Print.Y*.01},Print.Z*.01,
                                                        {Up.X,Up.Y},Up.Z,State.mainRoad);
                Hub.Z+=Lift*100.;
                Load+=Lift*25.;
            }
            Wheels[I]->SetRelativeLocationAndRotation(Hub,FRotator(Rotation,Yaw,0.));
            const FRotator Knuckle(I<2 ? 0. : 180.,Yaw,0.);
            const FVector Offset=Knuckle.RotateVector(FVector(0,(I%2 ? 1 : -1)*BrakeOffset,0));
            Calipers[I]->SetRelativeLocationAndRotation(Hub+Offset,Knuckle);
        }
        Shell->SetRelativeLocationAndRotation(FVector(0,0,Load),FRotator(Pitch,0,Roll));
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
        if(Boost && !Exhaust[0]) StartJets();
        if(Exhaust[0])
            for(int I=0;I<4;++I)
            {
                auto* Flame=Exhaust[I];
                Flame->SetVisibility(Boost);
                if(Boost)
                {
                    const double Len=(I<2 ? 41 : 27)*(1+.27*std::sin(Clock*59+I*4));
                    const double Radius=I<2 ? .105 : .077;
                    Flame->SetRelativeScale3D(FVector(Radius,Radius,Len*.01));
                    Flame->SetRelativeLocation(Ports[I%2]+Thrust*(Len*.5));
                }
            }
    }
};

void FFleetView::FrameScene(APadCar& Player,const FVector& Eye,const FVector& Target,double FOV)
{
    if(!Camera) return;
    Camera->SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
    Camera->GetCameraComponent()->SetFieldOfView(float(FOV));
    auto* PC=Player.GetWorld()->GetFirstPlayerController();
    if(PC && PC->GetViewTarget()!=Camera) PC->SetViewTarget(Camera);
}

void FFleetView::Create(APadCar& Player)
{
    const FString Root=TEXT("/Game/Models/Vehicles/Fleet/");
    const TCHAR* Extra[]={TEXT("Saloon"),TEXT("Hatch"),TEXT("Wagon")};
    TArray<FString> Names;
    for(int I=0;I<Bodies;++I)
    {
        const FString Name=I<RivWay::CarCount ? FString(ANSI_TO_TCHAR(RivWay::Fleet[I].mesh)) : FString(Extra[I-RivWay::CarCount]);
        Names.Add(Name);
        if(I<RivWay::CarCount)
            Thumbs.Emplace(LoadObject<UTexture2D>(nullptr,*(Root+TEXT("T_")+Name)));
    }
    for(int I=0;I<Bodies;++I)
    {
        const FString Suffix=I==0 ? TEXT("") : I==1 ? TEXT("GT") : Names[I];
        Names.Add(TEXT("Wheel")+Suffix);
    }
    for(const TCHAR* Name:{TEXT("Caliper"),TEXT("Yoke"),TEXT("Steering"),TEXT("Patrol"),TEXT("NudgeBar"),
            TEXT("Pilot"),TEXT("Commuter"),TEXT("RaceLid"),TEXT("Cap"),TEXT("UpperArm"),TEXT("Forearm"),TEXT("Glove")})
        Names.Add(Name);
    for(const FString& Name:Names)
        Cars.Emplace(LoadObject<UStaticMesh>(nullptr,*(Root+TEXT("SM_")+Name)));
    TerrainMap.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_IslandAtlas")));
    Finish.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Enamel"))));
    Box.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Jet.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone")));
    auto* W=Player.GetWorld();
    Rubber=Rig(W);
    Tyres=MakeShared<FTyreEffects>();
    if(!Tyres->Create(Rubber,LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_TyreFX"))))) Tyres.Reset();
    Showroom.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/World/Studio/SM_Showroom.SM_Showroom")));
    Hangar=Rig(W);
    Hangar->SetActorLocation(StudioOrigin);
    auto* Workshop=LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Workshop")));
    Walls=UMaterialInstanceDynamic::Create(Workshop,Hangar);
    if(!ensure(Ready())) return;
    auto Plane=[&](FVector Centre,FVector Size)
    {
        auto* B=Part(Hangar,Box.Get(),nullptr,Centre,Size*.01);
        B->SetMaterial(0,Walls);
        B->SetCastShadow(true);
        return B;
    };
    Plane(FVector(0,0,-6),FVector(2820,2420,12));
    Plane(FVector(0,0,906),FVector(2820,2420,12));
    for(int Sign:{-1,1})
    {
        Plane(FVector(1406*Sign,0,450),FVector(12,2420,900));
        Plane(FVector(0,1206*Sign,450),FVector(2820,12,900));
    }
    Part(Hangar,Showroom.Get());
    // Large area sources paint continuous highlights across the flanks.
    auto Strip=[&](FVector Where,FLinearColor Hue,float Power,float Width,float Height)
    {
        auto* Key=NewObject<URectLightComponent>(Hangar);
        Hangar->AddInstanceComponent(Key);
        Key->SetupAttachment(Hangar->GetRootComponent());
        Key->SetMobility(EComponentMobility::Movable);
        Key->SetRelativeLocationAndRotation(Where,(FVector(0,0,64)-Where).Rotation());
        Key->SetCastShadows(false);
        Key->SetVolumetricScatteringIntensity(.043f);
        Key->SetLightColor(Hue);
        Key->SetIntensityUnits(ELightUnits::Candelas);
        Key->SetIntensity(Power);
        Key->SetAttenuationRadius(1280.f);
        Key->SetSourceWidth(Width);
        Key->SetSourceHeight(Height);
        Key->RegisterComponent();
    };
    Strip({-498,-104,401},FLinearColor(1.f,.761f,.497f),57.f,349.f,163.f);
    Strip({206,-464,267},FLinearColor(.58f,.812f,1.f),19.f,530.f,49.f);
    Strip({61,345,524},FLinearColor(.82f,.96f,1.f),32.f,371.f,72.f);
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
    Post.BloomIntensity=1.38f;
    Post.bOverride_BloomThreshold=true;
    Post.BloomThreshold=.52f;
    Post.bOverride_SceneFringeIntensity=true;
    Post.SceneFringeIntensity=.42f;
    for(int I=0;I<RivWay::BotCount+2;++I) Models.Add(MakeShared<FRivMesh>(*this));
}
bool FFleetView::Skidding() const { return Tyres && Tyres->HasTracks(); }
bool FFleetView::Ready() const
{
    if(!Tyres || !TerrainMap || !Finish || !Box || !Jet || !Showroom || !Walls || Cars.Num()!=KitCount || Thumbs.Num()!=RivWay::CarCount) return false;
    for(const auto& Mesh:Cars) if(!Mesh) return false;
    for(const auto& Image:Thumbs) if(!Image) return false;
    for(int Index:{PilotKit,CommuterKit})
        for(const TCHAR* Joint:{TEXT("Neck"),TEXT("ShoulderL"),TEXT("ShoulderR")})
            if(!Cars[Index]->FindSocket(FName(Joint))) return false;
    for(int I=0;I<Bodies;++I)
    {
        const auto* Model=Cars[I].Get();
        if(Model->GetNumLODs()!=4 || Cars[Bodies+I]->GetNumLODs()!=4) return false;
        for(const TCHAR* Socket:{TEXT("Axle0"),TEXT("Axle1"),TEXT("Axle2"),TEXT("Axle3"),
            TEXT("Plate"),TEXT("Column"),TEXT("DriverSeat"),TEXT("Beacon"),TEXT("Pushbar"),TEXT("ExhaustL"),TEXT("ExhaustR"),
            TEXT("HeadL"),TEXT("HeadR"),TEXT("TailL"),TEXT("TailR")})
            if(!Model->FindSocket(FName(Socket))) return false;
        for(const TCHAR* Slot:{TEXT("Coach"),TEXT("Glazing"),TEXT("Paint"),TEXT("Ice"),TEXT("Lamp")})
            if(Model->GetMaterialIndex(FName(Slot))==INDEX_NONE) return false;
        if(Cars[Bodies+I]->GetMaterialIndex(TEXT("Rim"))==INDEX_NONE ||
           !Cars[Bodies+I]->FindSocket(TEXT("BrakeOuter"))) return false;
    }
    return true;
}
void FFleetView::Destroy()
{
    for(auto& Mesh:Models) Mesh->Destroy();
    Models.Reset();
    if(IsValid(Hangar)) Hangar->Destroy();
    if(IsValid(Fragments)) Fragments->Destroy();
    Fragments=nullptr;
    Tyres.Reset();
    if(IsValid(Rubber)) Rubber->Destroy();
    Rubber=nullptr;
    Debris.Reset();
    if(IsValid(Camera)) Camera->Destroy();
    Cars.Reset();
    Thumbs.Reset();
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
    const double Target=Rear ? -2.87 : Upgrade ? -1.74 : Paint ? -1.22 : Home ? -.78 : -.73;
    const double S=1-std::exp(-Dt*4.7);
    const double Size=HalfLength[Game.Model()]/251.;
    const double Roof=RivWay::Fleet[Game.Model()].roof*100;
    Angle+=S*(Target+.085*std::sin(Game.Clock*.18)-Angle);
    Radius+=S*((Rear ? 517 : Home ? 746 : Upgrade ? 1020 : 895)*(.49+.51*Size)-Radius);
    Elevation+=S*((Rear ? 103 : Paint && Game.Row==1 ? 94 : 157)+12*std::cos(Game.Clock*.21)-Elevation);
    Focus+=S*((Home ? .55 : .29)*Roof-Focus);
    Pan+=S*((Rear ? 17 : Home ? 82 : Upgrade ? 78 : 102)-Pan);
    Fov+=S*((Home ? 43.5 : 39.)-Fov);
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
    Post.AutoExposureBias=Paint ? -.32f : Home ? -.91f : -.68f;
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
    const int Detail=Game.Picture().distance;
    const int OtherDetail=RivWay::Graphics::TrafficDetail(Detail,Game.bOptimizeRendering);
    const auto Cabin=RivWay::Graphics::Select(OtherDetail);
    const auto Distances=RivWay::Graphics::Select(Detail);
    const bool Room=Game.InGarage();
    const bool Police=S.profile.police;
    if(Room!=bStudio || Police!=bPolice || Game.Clock<=Dt)
    {
        bStudio=Room;
        bPolice=Police;
        Hangar->SetActorHiddenInGame(!Room);
        const auto Tone=Police ? FLinearColor(.31f,.56f,.99f) : FLinearColor(1,.625f,.31f);
        Walls->SetVectorParameterValue(TEXT("Tone"),Tone);
    }
    auto* World=Player.GetWorld();
    const bool Emergency=S.suspects || S.RacePolice() || S.Kind()==RivWay::Event::Response || S.pursuit;
    Models[0]->Apply(World,Game.Model(),Game.Look(),Police,Room,Detail);
    const bool Impact=!Room && S.crash.Active();
    if(Fragments && !Impact && !Fragments->IsHidden()) Fragments->SetActorHiddenInGame(true);
    const FTransform Body=Room ? FTransform(StudioOrigin) : Impact ? Accident(Player,Game) : Player.GetActorTransform();
    Models[0]->Pose(Room ? RivWay::Car{} : Player.State,Body,
                    Game.Clock,Room || Emergency,!Room && S.boosting,true,Impact);
    if(!Game.Gallery.IsEmpty())
    {
        FrameScene(Player,Game.ShotEye,Game.ShotTarget,Game.ShotFov);
        // The garage camera also acts as the survey camera. Switch off
        // its studio exposure and vignette while examining the open road.
        if(Camera && Game.Gallery!=TEXT("Cars") && Game.Gallery!=TEXT("Details"))
            Camera->GetCameraComponent()->PostProcessBlendWeight=0;
    }
    else if(Room) Studio(Player,Game,Dt);
    else if(S.phase==RivWay::Phase::Intro) Introduction(Player,Game);
    else if(auto* PC=World->GetFirstPlayerController(); !Impact && PC && PC->GetViewTarget()==Camera)
        PC->SetViewTarget(&Player);
    const RivWay::Point Me{Player.State.x,Player.State.y};
    for(int I=0;I<RivWay::BotCount;++I)
    {
        const auto& B=S.bots[I];
        auto& Graphic=*Models[I+1];
        const double Distance=(Me-B.Pos()).length();
        if(Room || !B.active || !Distances.InRange(Distance,510.)) { Graphic.Hide(); continue; }
        RivWay::Setup Look;
        Look.paint=B.paint;
        if(B.role==RivWay::Role::Racer) Look.rims=B.model%4;
        Graphic.Apply(World,B.model,Look,B.Cop(),false,OtherDetail,I+1);
        Graphic.Pose(B.body,RoadTransform(B.body),Game.Clock+.19*I,B.Responding() || (B.Cop() && Emergency),B.boosting,
                     Cabin.InRange(Distance,51.));
    }
    auto& Peer=*Models.Last();
    const auto* Other=Player.Lobby ? Player.Lobby->Other() : nullptr;
    if(!Room && Other)
    {
        const auto& Friend=Player.Lobby->Style();
        Peer.Apply(World,Friend.model,Friend.Look(),Police,false,OtherDetail,RivWay::BotCount+1);
        Peer.Pose(*Other,RoadTransform(*Other),Game.Clock,Emergency,Player.Lobby->FriendBoost());
    }
    else Peer.Hide();
    Tyres->Update(S,Player.State,Other,Other ? Player.Lobby->Style().model : 0,Game.OnRoad() ? Dt : 0,!Room);
}
