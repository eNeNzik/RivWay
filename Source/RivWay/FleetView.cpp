#include "FleetView.h"
#include "CameraRig.h"
#include "RivText.h"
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
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
constexpr double Degrees=180./RivWay::Pi;
constexpr int FleetBodyCount=RivWay::BodyCount;
enum : int { CaliperKit=2*FleetBodyCount,YokeKit,SteeringKit,PatrolKit,NudgeBarKit,
    PilotKit,CommuterKit,RaceLidKit,CapKit,UpperArmKit,ForearmKit,GloveKit,PointerKit,KitCount };
constexpr auto& HalfLength=RivWay::HalfLengthCm;
const FVector StudioOrigin(0,0,150000);

bool FleetHasRenderData()
{
    // Match UStaticMesh::Serialize. Only a headless cooked process discards
    // the LOD resources after reading them. Sockets and slots are retained.
    return FApp::CanEverRender() || !FPlatformProperties::RequiresCookedData();
}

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
// The visible cars use the road simulation instead of Unreal collision
// primitives. Raise the camera smoothly above traffic crossing the shot.
FVector ClearTraffic(const APadCar& Player,const FRivGame& Game,FVector Eye,FVector Target)
{
    const RivWay::Point Centre{Target.X,Target.Y},Ray{Eye.X-Target.X,Eye.Y-Target.Y};
    const double Span=Ray.dot(Ray);
    if(Span<1.) return Eye;
    double Rise=0;
    auto Check=[&](const RivWay::Car& Body,int Id)
    {
        const auto Delta=RivWay::Point{Body.x,Body.y}*100.-Centre;
        if(Delta.dot(Delta)>1600.*1600.) return;
        const double T=RivWay::Limit(Delta.dot(Ray)/Span,0.,1.);
        if(T<=0.) return;
        const auto Across=Delta-Ray*T;
        const auto Forward=Body.Direction();
        const double X=Across.dot(Forward)/(RivWay::HalfLengthCm[Id]+65.);
        const double Y=Across.dot(Forward.normal())/(RivWay::HalfWidthCm[Id]+65.);
        const double Overlap=RivWay::Smooth((1.65-std::sqrt(X*X+Y*Y))/.8);
        if(Overlap<=0.) return;
        const double FloorZ=RivWay::Pavement::Height({Body.x,Body.y},Body.mainRoad)*100.;
        if(FMath::Abs(FloorZ-Target.Z)>590.) return;
        const double Top=FloorZ+225.;
        const double Extra=(Top-Target.Z)/FMath::Max(T,.29)-(Eye.Z-Target.Z);
        Rise=FMath::Max(Rise,Overlap*RivWay::Smooth(T/.25)*RivWay::Limit(Extra,0.,470.));
    };
    for(const auto& B:Game.Run.bots) if(B.active || B.Wreck()) Check(B.body,B.model);
    if(Player.Lobby && Player.Lobby->Other()) Check(*Player.Lobby->Other(),Player.Lobby->Style().model);
    Eye.Z+=Rise;
    return Eye;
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
    UStaticMeshComponent* Needles[2]{};
    FVector Hubs[4]{};
    FVector Thrust{};
    double BrakeOffset=0.;
    UStaticMeshComponent* Exhaust[4]{};
    FVector Ports[2]{};
    UMaterialInstanceDynamic *Enamel=nullptr,*Spokes=nullptr;
    int DirtLevel=0,SandLevel=0;
    UMaterialInstanceDynamic* Rear=nullptr;
    UMaterialInstanceDynamic* Glass=nullptr;
    UMaterialInstanceDynamic* Flashes[2]{};
    int Detail=-1,Last=-1,Paint=-1,Rims=-1,Stripe=-1,Studio=0,Flash=-1,Tint=-1;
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
        const double Roof=Civil ? RivWay::CivilFleet[Last-RivWay::CarCount].roof : RivWay::Fleet[Last].roof;
        const double Height=FMath::Clamp((Roof*100.-6.8-Seat.Z)/84.4,.89,Civil ? 1.055 : 1.085);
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
        const FRotator JetAngle(90.,0.,0.);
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
        Enamel=Spokes=Glass=Rear=nullptr;
        DirtLevel=SandLevel=0;
        Driver=Rider{};
        for(auto& Needle:Needles) Needle=nullptr;
        for(auto& Flame:Exhaust) Flame=nullptr;
        Last=-1;
    }
    void Grime(const RivWay::WheelFX::Film& Coating)
    {
        if(!Enamel || !Actor || Actor->IsHidden() || Studio) return;
        // Avoid unnecessary render commands for 27 instances on every frame.
        const int Deposit=FMath::RoundToInt(Coating.amount*128.);
        const int Mineral=Deposit ? FMath::RoundToInt(Coating.sand*32.) : 0;
        if(Deposit==DirtLevel && Mineral==SandLevel) return;
        DirtLevel=Deposit;
        SandLevel=Mineral;
        static const FName Param(TEXT("RoadFilm"));
        FLinearColor Coat(DirtLevel/128.f,SandLevel/32.f,float(FMath::Abs(Hubs[0].X)));
        Enamel->SetVectorParameterValue(Param,Coat);
        Coat.B=-1.f; // rotating rim, in wheel space
        if(Spokes) Spokes->SetVectorParameterValue(Param,Coat);
    }
    void Hide()
    {
        if(Actor && !Actor->IsHidden()) Actor->SetActorHiddenInGame(true);
    }
    FVector DriverEye() const
    {
        // The eye sits inside the visor, relative to each model's neck
        // socket. Ignore helmet look animation while keeping chassis roll.
        return Shell->GetComponentTransform().TransformPosition(
            Driver.Head->GetRelativeLocation()+FVector(11,0,15*Driver.Head->GetRelativeScale3D().Z));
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
        Tint=-1;
        Glass=Shell->CreateDynamicMaterialInstance(Shell->GetMaterialIndex(TEXT("Glazing")),Library.CabinGlass.Get());
        const bool Civil=Id>=RivWay::CarCount;
        Rear=Material(0xf20b16,.59f,Room && Law ? .16f : .73f);
        const bool HighMark=Id==15 || Id==17 || Id==18 || Id==19;
        Enamel=Material(RivWay::Paints[Paint],.932f,0,.49f,Police ? (HighMark ? 5 : 4) : Stripe);
        Shell->SetMaterialByName(TEXT("Paint"),Enamel);
        const bool SealedBeam=Id==RivWay::CarCount+9;
        Shell->SetMaterialByName(TEXT("Ice"),Material(SealedBeam ? 0xffeab9 : 0xbde7ff,.86f,
            !Room ? 3.11f : Law ? .28f : Id==9 ? 68.f : 22.f));
        Shell->SetMaterialByName(TEXT("Lamp"),Rear);
        constexpr uint32 RimPaint[]={0x8994a1,0x242932,0xb7bec9,0xb98446,0xe7ebed,0xba2421};
        const bool Black=Id==1 || Id==7 || Id==9 || Id==13 || Id==16 || Id==17 || Id==19;
        Spokes=Material(!Rims && Black ? 0x333840 : RimPaint[Rims%6],.81f,0,.79f);
        Mat* Brake=Material(Civil ? 0x58585d : Id==7 ? 0xb4e936 : Id==5 ? 0xf4cf33 : 0xe72a16,.63f,0,.38f);
        // The four centres, track, rolling radius and column all come from
        // sockets on the specific body, also used for the menu portraits.
        const double WheelSize=Socket(TEXT("Axle0")).Z;
        const double Scale=WheelSize/34.;
        // The rim carries the rotor radius and the centre between its
        // friction faces. Only scale the carrier in the plane of the disc.
        auto* WheelModel=Library.Cars[FleetBodyCount+Id].Get();
        const auto* BrakeSeat=WheelModel ? WheelModel->FindSocket(TEXT("BrakeOuter")) : nullptr;
        const auto Disc=BrakeSeat ? BrakeSeat->RelativeLocation : FVector(20.,4.,0.);
        BrakeOffset=Disc.Y*Scale;
        const double CarrierScale=Scale*Disc.X/20.;
        for(int I=0;I<4;++I)
        {
            const double Outside=I%2 ? Scale : -Scale;
            const FName Axle(*FString::Printf(TEXT("Axle%d"),I));
            Hubs[I]=Socket(Axle);
            // Turn the left wheel 180 degrees instead of mirroring the lettering.
            Wheels[I]=Part(Actor,WheelModel,nullptr,Hubs[I],FVector(Outside,Outside,Scale));
            Wheels[I]->SetMaterialByName(TEXT("Rim"),Spokes);
            Calipers[I]=Part(Actor,Library.Cars[CaliperKit].Get(),nullptr,Hubs[I],
                             FVector(CarrierScale,Outside,CarrierScale));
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
    void Instruments(bool Visible,double RPM,double Speed)
    {
        // The moulded dials use 0-10,000 rpm and 0-400 km/h. Share the
        // HUD's filtered revs, including gear shifts, without another timer.
        if(!Visible && !Needles[0]) return;
        for(int I=0;I<2;++I)
        {
            auto*& Needle=Needles[I];
            if(!Needle)
            {
                const FVector Pin=Socket(I ? TEXT("Speed") : TEXT("Tach"));
                const FVector Rim=Socket(I ? TEXT("SpeedTip") : TEXT("TachTip"));
                Needle=Part(Actor,Library.Cars[PointerKit].Get(),Shell,Pin,
                    FVector(1.,FVector::Distance(Pin,Rim)/6.,1.));
                Needle->SetCastShadow(false);
            }
            if(Needle->IsVisible()!=Visible) Needle->SetVisibility(Visible);
            if(!Visible) continue;
            const double Ratio=I ? std::abs(Speed)*3.6/400. : RPM/10000.;
            const double Angle=UE_DOUBLE_PI*(1.24-1.52*FMath::Clamp(Ratio,0.,1.));
            Needle->SetRelativeRotation(FQuat(FVector::YAxisVector,-.114)*FQuat(FVector::XAxisVector,Angle));
        }
    }
    void Pose(const RivWay::Car& State,const FTransform& Position,double Clock,bool Sirens,bool Boost=false,
              bool Inside=true,bool Airborne=false,bool Cockpit=false,double RPM=0.)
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
        if(Driver.Head) Driver.Head->SetVisibility(!Cockpit);
        if(Cockpit || Needles[0]) Instruments(Cockpit,RPM,State.speed);
        // Keep the road readable from inside even at maximum external tint.
        const int Film=Cockpit ? Library.Tint/3 : Library.Tint;
        if(Glass && Film!=Tint)
        {
            Tint=Film;
            Glass->SetScalarParameterValue(TEXT("WindowTint"),Tint*.01f);
        }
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
                    Flashes[I]->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.8f,Active ? 11.f : Studio ? .032f : .22f,float(Studio)));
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
    TArray<FString> Names;
    for(int I=0;I<FleetBodyCount;++I)
    {
        const FString Name=I<RivWay::CarCount ? FString(ANSI_TO_TCHAR(RivWay::Fleet[I].mesh)) : FString(ANSI_TO_TCHAR(RivWay::CivilFleet[I-RivWay::CarCount].mesh));
        Names.Add(Name);
        if(I<RivWay::CarCount)
            Thumbs.Emplace(LoadObject<UTexture2D>(nullptr,*(Root+TEXT("T_")+Name)));
    }
    for(int I=0;I<FleetBodyCount;++I)
    {
        Names.Add(TEXT("Wheel")+Names[I]);
    }
    for(const TCHAR* Name:{TEXT("Caliper"),TEXT("Yoke"),TEXT("Steering"),TEXT("Patrol"),TEXT("NudgeBar"),
            TEXT("Pilot"),TEXT("Commuter"),TEXT("RaceLid"),TEXT("Cap"),TEXT("UpperArm"),TEXT("Forearm"),TEXT("Glove"),
            TEXT("Pointer")})
        Names.Add(Name);
    for(const FString& Name:Names)
        Cars.Emplace(LoadObject<UStaticMesh>(nullptr,*(Root+TEXT("SM_")+Name)));
    TerrainMap.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_IslandAtlas")));
    CabinGlass.Reset(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_CabinGlass")));
    Finish.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Enamel"))));
    BayFocus.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_BayFocus"))));
    Box.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Jet.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone")));
    auto* W=Player.GetWorld();
    Rubber=Rig(W);
    Tyres=MakeShared<FTyreEffects>();
    if(!Tyres->Create(Rubber,LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_TyreFX"))))) Tyres.Reset();
    Showroom.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/World/Studio/SM_Showroom.SM_Showroom")));
    CommandPost.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/World/Studio/SM_CommandPost.SM_CommandPost")));
    Hangar=Rig(W);
    Hangar->SetActorLocation(StudioOrigin);
    auto* Workshop=LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Workshop")));
    Walls=UMaterialInstanceDynamic::Create(Workshop,Hangar);
    if(!ensure(Ready())) return;
    UE_LOG(LogTemp,Display,TEXT("RivWay fleet | bodies=%d wheels=%d portraits=%d levels=%s"),
        FleetBodyCount,FleetBodyCount,Thumbs.Num(),
        FleetHasRenderData() ? TEXT("4") : TEXT("unavailable in cooked NullRHI"));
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
    WorkshopSet=Part(Hangar,Showroom.Get());
    MobileSet=Part(Hangar,CommandPost.Get());
    MobileSet->SetVisibility(false);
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
        return Key;
    };
    WorkshopLights[0]=Strip({-498,-104,401},FLinearColor(1.f,.761f,.497f),57.f,349.f,163.f);
    WorkshopLights[1]=Strip({206,-464,267},FLinearColor(.58f,.812f,1.f),19.f,530.f,49.f);
    WorkshopLights[2]=Strip({61,345,524},FLinearColor(.82f,.96f,1.f),32.f,371.f,72.f);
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
void FFleetView::ResetTrails() { if(Tyres) Tyres->Clear(true); }
FString FFleetView::TrailSummary() const { return Tyres ? Tyres->Summary() : TEXT("missing"); }
bool FFleetView::Skidding() const { return Tyres && Tyres->HasTracks(); }
bool FFleetView::Ready() const
{
    if(!Tyres || !TerrainMap || !Finish || !Box || !Jet || !Showroom || !CommandPost || !Walls || Cars.Num()!=KitCount || Thumbs.Num()!=RivWay::CarCount) return false;
    for(const auto& Mesh:Cars) if(!Mesh) return false;
    for(const auto& Image:Thumbs) if(!Image) return false;
    if(!CabinGlass || !BayFocus) return false;
    const bool CheckLevels=FleetHasRenderData();
    for(int Index:{PilotKit,CommuterKit})
        for(const TCHAR* Joint:{TEXT("Neck"),TEXT("ShoulderL"),TEXT("ShoulderR")})
            if(!Cars[Index]->FindSocket(FName(Joint))) return false;
    for(int I=0;I<FleetBodyCount;++I)
    {
        const auto* Model=Cars[I].Get();
        const auto* Rim=Cars[FleetBodyCount+I].Get();
        if(CheckLevels && (Model->GetNumLODs()!=4 || Rim->GetNumLODs()!=4))
        {
            UE_LOG(LogTemp,Error,TEXT("RivWay fleet | %s expected four levels, found body=%d wheel=%d"),
                *Model->GetName(),Model->GetNumLODs(),Rim->GetNumLODs());
            return false;
        }
        for(const TCHAR* Socket:{TEXT("Axle0"),TEXT("Axle1"),TEXT("Axle2"),TEXT("Axle3"),
            TEXT("Plate"),TEXT("Column"),TEXT("DriverSeat"),TEXT("Beacon"),TEXT("Pushbar"),TEXT("ExhaustL"),TEXT("ExhaustR"),
            TEXT("Tach"),TEXT("TachTip"),TEXT("Speed"),TEXT("SpeedTip"),
            TEXT("HeadL"),TEXT("HeadR"),TEXT("TailL"),TEXT("TailR")})
            if(!Model->FindSocket(FName(Socket))) return false;
        for(const TCHAR* Slot:{TEXT("Coach"),TEXT("Glazing"),TEXT("Paint"),TEXT("Ice"),TEXT("Lamp")})
            if(Model->GetMaterialIndex(FName(Slot))==INDEX_NONE) return false;
        const auto* Seat=Rim->FindSocket(TEXT("BrakeOuter"));
        if(Rim->GetMaterialIndex(TEXT("Rim"))==INDEX_NONE || !Seat ||
           Seat->RelativeLocation.X<=0. || Seat->RelativeLocation.Y<=0.) return false;
    }
    return true;
}
void FFleetView::Destroy()
{
    for(auto& Mesh:Models) Mesh->Destroy();
    Models.Reset();
    if(IsValid(Hangar)) Hangar->Destroy();
    if(IsValid(Fragments)) Fragments->Destroy();
    if(IsValid(Gate)) Gate->Destroy();
    Gate=nullptr;
    Beam=nullptr;
    Legend=nullptr;
    Fragments=nullptr;
    Tyres.Reset();
    if(IsValid(Rubber)) Rubber->Destroy();
    Rubber=nullptr;
    Debris.Reset();
    if(IsValid(Camera)) Camera->Destroy();
    Cars.Reset();
    Thumbs.Reset();
    Hangar=nullptr;
    WorkshopSet=MobileSet=nullptr;
    for(auto& Light:WorkshopLights) Light=nullptr;
    BayFocus.Reset();
    bStudio=bPolice=false;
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
    const double Target=Rear ? (bPolice ? -2.25 : -2.87) : Upgrade ? -1.74 : Paint ? -1.22 : Home ? -.78 : -.73;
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
    // A focus plane through the centre blurred the bonnet on long cars.
    // The garage pass uses the car's complete footprint instead.
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=Paint ? -.32f : Home && !bPolice ? -.91f : -.68f;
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
    const double Seconds=FMath::Clamp(Shot.Time(),0.,RivWay::CrashShot::Duration);
    const double Speed=RivWay::Limit(Shot.force/90.,.23,1.);
    // Translation and yaw come from simulation. Roll about the centre of
    // mass and leave enough ground clearance for the flank on touchdown.
    const double HalfHeight=RivWay::Fleet[Game.Model()].roof*50.;
    const FVector Pivot(0,0,HalfHeight);
    const FRotator Tilt(0,0,Shot.roll*Degrees);
    const double Clearance=RivWay::HalfWidthCm[Game.Model()]*FMath::Abs(std::sin(Shot.roll))
        +HalfHeight*(FMath::Abs(std::cos(Shot.roll))-1.);
    const FVector Centre=Pivot+FVector(0,0,FMath::Max(100.*Shot.lift,Clearance));
    const FTransform Body=FTransform(Tilt,Centre-Tilt.RotateVector(Pivot))*Source;

    const auto View=RivWay::CameraRig::Track(Shot,Player.State.heading);
    const FVector AimPoint=Source.TransformPosition(Centre);
    FVector Eye=AimPoint+FVector(View.offset.x,View.offset.y,View.height);
    const double GroundZ=RivWay::Pavement::Height({Eye.X*.01,Eye.Y*.01},Player.State.mainRoad)*100;
    Eye.Z=FMath::Max(GroundZ+47.,Eye.Z);
    Eye=ClearTraffic(Player,Game,Eye,AimPoint);
    auto* World=Player.GetWorld();
    FHitResult Hit;
    if(World->LineTraceSingleByChannel(Hit,AimPoint,Eye,ECC_Visibility,
                                       FCollisionQueryParams(SCENE_QUERY_STAT(RivCrashCamera),true,&Player)))
    {
        // Use a steeper angle rather than pushing the lens through the car.
        Eye=AimPoint+(Eye-AimPoint)*.41+FVector(0,0,417.);
    }
    auto Track=(AimPoint-Eye).Rotation();
    Track.Roll=View.roll;
    Camera->SetActorLocationAndRotation(Eye,Track);
    auto* Lens=Camera->GetCameraComponent();
    Lens->SetFieldOfView(float(View.fov));
    Lens->PostProcessBlendWeight=.68f;
    Lens->PostProcessSettings.bOverride_DepthOfFieldFstop=false;
    Lens->PostProcessSettings.bOverride_DepthOfFieldFocalDistance=false;
    Lens->PostProcessSettings.bOverride_AutoExposureBias=false;
    auto* PC=World->GetFirstPlayerController();
    if(PC && PC->GetViewTarget()!=Camera) PC->SetViewTarget(Camera);
    if(Shot.tracking) return Body;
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
    const FVector Origin(Shot.origin.x,Shot.origin.y,RivWay::Pavement::Height(Shot.origin,Player.State.mainRoad));
    Fragments->SetActorLocationAndRotation(Origin*100.,FRotator(0,Degrees*Shot.incoming.heading(),0));
    for(int I=0;I<Debris.Num();++I)
    {
        auto* PartMesh=Debris[I];
        const bool Ember=I>=24;
        const double A=2.3999632*I;
        const double SpeedXY=(240+(I*193)%606)*(Ember ? 1.22 : .88)*(.53+Speed);
        const double Momentum=Shot.incoming.length()*(4.+.75*(I%11));
        const double Up=(Ember ? 158 : 297)+(I*113)%525;
        const double Travel=Seconds*(Ember ? 1.3 : 1.);
        const double Land=(Up+std::sqrt(Up*Up+2*981*68))/981.;
        const double Step=FMath::Min(Travel,Land);
        const double Fall=FMath::Max(0.,Travel-Land);
        const double Range=Step+.14*(1-std::exp(-3*Fall));
        const double Vertical=68+Up*Step-490.5*Step*Step+FMath::Max(0.,Fall*(Up*.26-490.5*Fall));
        const FVector P(125.+Range*(Momentum+SpeedXY*std::cos(A)),Range*SpeedXY*std::sin(A),Vertical+2);
        PartMesh->SetVisibility(!Ember || Travel<Land);
        const auto Rot=Ember ? FVector(Momentum+SpeedXY*std::cos(A),SpeedXY*std::sin(A),Up-981*Travel).Rotation() :
            FRotator(204*Step*std::sin(A),96*I+Step*532,413*Step*std::cos(A));
        PartMesh->SetRelativeLocationAndRotation(P,Rot);
        PartMesh->SetRelativeScale3D(Ember ? FVector(.105,.009,.009) :
            FVector(.04+.019*(I%7),.025+.013*(I%5),.015));
    }
    return Body;
}
void FFleetView::CheckFraming(APadCar& Player,FRivGame& Game)
{
    auto* PC=Player.GetWorld()->GetFirstPlayerController();
    const auto& S=Game.Run;
    int32 Width=0,Height=0;
    if(PC) PC->GetViewportSize(Width,Height);
    // Test against the last view presented, before moving the follow camera.
    // Skip cuts, scripted captures, cockpit and deliberate camera changes.
    const bool Watching=Width>0 && Height>0 && PC->GetViewTarget()==&Player &&
        Game.OnRoad() && !Game.bWorldPaused && !Game.bDemo && !Game.bCheck && !Game.bCapture &&
        Game.CameraMode!=3 && !Game.bLookBack && Game.PageAge>.25 && !S.crash.Active() &&
        S.crash.immunity<=0 && (S.phase==RivWay::Phase::Running || S.phase==RivWay::Phase::Drive);
    const bool LastFrame=bFramed;
    bFramed=false;
    if(!Watching) return;
    auto Visible=[&](const FVector& Local)
    {
        FVector2D Pixel;
        return PC->ProjectWorldLocationToScreen(Player.GetActorTransform().TransformPosition(Local),Pixel,true)
            && Pixel.X>=0 && Pixel.X<=Width && Pixel.Y>=0 && Pixel.Y<=Height;
    };
    bFramed=Visible(FVector(0,0,70));
    if(!LastFrame || bFramed) return;
    for(int End:{-1,1})
        for(int Side:{-1,1})
            for(int Top:{0,1})
                if(Visible(FVector(End*HalfLength[Game.Model()],Side*RivWay::HalfWidthCm[Game.Model()],
                                   Top*RivWay::Fleet[Game.Model()].roof*100.)))
                {
                    bFramed=true;
                    return;
                }
    Game.Run.Offscreen(Player.State);
}

void FFleetView::Checkpoint(APadCar& Player,const FRivGame& Game)
{
    const auto& S=Game.Run;
    auto* PC=Player.GetWorld()->GetFirstPlayerController();
    if(!Game.OnRoad() || S.phase!=RivWay::Phase::Running || S.crash.Active() || S.RacePolice() ||
       S.cleared>=S.Mission().gates || S.route.spans.empty() || !PC || !PC->PlayerCameraManager)
    {
        if(Gate && !Gate->IsHidden()) Gate->SetActorHiddenInGame(true);
        return;
    }
    const auto Lane=S.route.At(S.route.Gate(S.cleared+1));
    const auto P=Lane.Centre();
    const double Gap=(P-RivWay::Point{Player.State.x,Player.State.y}).length();
    if(Gap>1050)
    {
        if(Gate && !Gate->IsHidden()) Gate->SetActorHiddenInGame(true);
        return;
    }
    // Both elements use the scene depth buffer. The terrain and most
    // buildings are render-only meshes, invisible to physics line traces.
    if(!Gate)
    {
        Gate=Rig(Player.GetWorld());
        Beam=Part(Gate,Box.Get());
        auto* White=UMaterialInstanceDynamic::Create(Finish.Get(),Gate);
        White->SetVectorParameterValue(TEXT("Color"),FLinearColor::White);
        White->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.1f,2.3f,0.f));
        Beam->SetMaterial(0,White);
        Beam->SetCastShadow(false);
        Legend=NewObject<UTextRenderComponent>(Gate);
        Gate->AddInstanceComponent(Legend);
        Legend->SetupAttachment(Gate->GetRootComponent());
        Legend->SetHorizontalAlignment(EHTA_Center);
        Legend->SetVerticalAlignment(EVRTA_TextCenter);
        Legend->SetWorldSize(100.f);
        Legend->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Legend->SetCastShadow(false);
        Legend->RegisterComponent();
        LastDistance=-1;
    }
    if(Gate->IsHidden()) Gate->SetActorHiddenInGame(false);
    const bool Last=S.cleared+1==S.Mission().gates;
    const int Metres=Last ? -2 : FMath::RoundToInt(Gap);
    if(Metres!=LastDistance || LastLanguage!=S.profile.settings.language)
    {
        LastDistance=Metres;
        LastLanguage=S.profile.settings.language;
        FString Label=Last ? FString(RIV_TEXT("ФІНІШ")) : RivText::Format(TEXT("%d м"),Metres);
        // Some offline font atlases only include Latin glyphs. Never draw
        // missing-glyph boxes in the world. The HUD retains the translation.
        for(TCHAR Glyph:Label)
            if(Legend->Font && Legend->Font->RemapChar(Glyph)==UFont::NULLCHARACTER)
            {
                Label=Last ? FString(TEXT("FINISH")) : FString::Printf(TEXT("%d m"),Metres);
                break;
            }
        Legend->SetText(FText::FromString(Label));
    }
    const FVector Base=FVector(P.x,P.y,RivWay::Pavement::Height(P,Lane.Road().main())+.04)*100.;
    const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
    const double Range=FVector::Distance(Base,Eye)*.01;
    const bool Covered=Lane.Road().tunnel() || (!Lane.Road().main() && RivWay::DeckRise(P)>4);
    const double Height=Covered ? 3.5 : 6.7;
    const double Width=.116+.002*Range;
    const double Size=RivWay::CameraRig::LegendSize(Range,Covered,Last);
    Gate->SetActorLocation(Base);
    Beam->SetRelativeLocation(FVector(0,0,Height*50.));
    Beam->SetRelativeScale3D(FVector(Width,Width,Height));
    const FVector Centre=Base+FVector(0,0,100.*(Height+Size*.59));
    Legend->SetWorldLocationAndRotation(Centre,(Eye-Centre).Rotation());
    Legend->SetRelativeScale3D(FVector(Size));
}

void FFleetView::Update(APadCar& Player,FRivGame& Game,double Dt)
{
    if(!Camera) return;
    const auto& S=Game.Run;
    CheckFraming(Player,Game);
    Tint=S.profile.settings.tint;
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
        WorkshopSet->SetVisibility(!Police);
        for(auto* Light:WorkshopLights) Light->SetVisibility(Room && !Police);
        MobileSet->SetVisibility(Police);
        auto* Lens=Camera->GetCameraComponent();
        const bool Reference=!Game.Gallery.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("RivWayFocusReference"));
        if(Room && !Reference) Lens->AddOrUpdateBlendable(BayFocus.Get());
        else Lens->RemoveBlendable(BayFocus.Get());
        Lens->PostProcessSettings.BloomIntensity=Room && Police ? .12f : 1.38f;
        Lens->PostProcessSettings.VignetteIntensity=Room && Police ? .48f : .79f;
        Lens->PostProcessSettings.SceneFringeIntensity=Room ? 0.f : .42f;
        const auto Tone=Police ? FLinearColor(.31f,.56f,.99f) : FLinearColor(1,.625f,.31f);
        Walls->SetVectorParameterValue(TEXT("Tone"),Tone);
    }
    auto* World=Player.GetWorld();
    const bool Emergency=S.suspects || S.RacePolice() || S.Kind()==RivWay::Event::Response || S.pursuit;
    Models[0]->Apply(World,Game.Model(),Game.Look(),Police,Room,Detail);
    const bool Impact=!Room && S.crash.Active();
    const bool Busted=Game.Page==ERivPage::Results && S.result.busted && S.health>0;
    const bool CabinReview=Game.Gallery.StartsWith(TEXT("Cabins"));
    const bool Cockpit=CabinReview || (!Room && !Busted && !Impact && Game.CameraMode==3 && !Game.bLookBack &&
        S.phase!=RivWay::Phase::Intro && Game.Gallery.IsEmpty());
    const double Time=Room ? Game.Clock : S.clock;
    if(Fragments && (!Impact || S.crash.tracking) && !Fragments->IsHidden()) Fragments->SetActorHiddenInGame(true);
    const FTransform Body=Room ? FTransform(StudioOrigin) : Impact ? Accident(Player,Game) : Player.GetActorTransform();
    Models[0]->Pose(Room ? RivWay::Car{} : Player.State,Body,
                    Time,!Room && (Emergency || Game.bLights),!Room && S.boosting,true,S.crash.Sliding(),Cockpit,
                    CabinReview ? 4250. : Game.Dials.rpm);
    if(!Game.Gallery.IsEmpty() && !CabinReview)
    {
        FrameScene(Player,Game.ShotEye,Game.ShotTarget,Game.ShotFov);
        // Measure both garages through the menu lens. Reels can switch
        // between the studio and the open road without recreating the camera.
        auto* Lens=Camera->GetCameraComponent();
        Lens->PostProcessSettings.bOverride_AutoExposureBias=Room;
        Lens->PostProcessSettings.AutoExposureBias=-.68f;
        Lens->PostProcessBlendWeight=Room ? 1.f : 0.f;
    }
    else if(Room) Studio(Player,Game,Dt);
    else if(S.phase==RivWay::Phase::Intro) Introduction(Player,Game);
    else if(Busted)
    {
        const double Travel=RivWay::Smooth(Game.PageAge/5.);
        const auto Eye=Body.TransformPosition(FVector(-424.+773.*Travel,510.,196.+61.*Travel));
        const auto FocusPoint=Body.TransformPosition(FVector(-93.+186.*Travel,0,87));
        FrameScene(Player,ClearTraffic(Player,Game,Eye,FocusPoint),FocusPoint,55.);
        Camera->GetCameraComponent()->PostProcessBlendWeight=0;
    }
    else if(Cockpit)
    {
        const auto Eye=Models[0]->DriverEye();
        const auto Aim=Body.TransformVectorNoScale(FVector(1000,0,-52));
        FrameScene(Player,Eye,Eye+Aim,92.);
        Camera->GetCameraComponent()->PostProcessBlendWeight=0;
    }
    else if(auto* PC=World->GetFirstPlayerController(); !Impact && PC && PC->GetViewTarget()==Camera)
        PC->SetViewTarget(&Player);
    const RivWay::Point Me{Player.State.x,Player.State.y};
    for(int I=0;I<RivWay::BotCount;++I)
    {
        const auto& B=S.bots[I];
        auto& Graphic=*Models[I+1];
        const double Distance=(Me-B.Pos()).length();
        if(Room || (!B.active && !B.Wreck()) || !Distances.InRange(Distance,510.)) { Graphic.Hide(); continue; }
        RivWay::Setup Look;
        Look.paint=B.paint;
        if(B.role==RivWay::Role::Racer) Look.rims=B.model%4;
        Graphic.Apply(World,B.model,Look,B.Cop(),false,OtherDetail,I+1);
        Graphic.Pose(B.body,RoadTransform(B.body),Time+.19*I,!B.Wreck() && (B.Responding() || (B.Cop() && Emergency)),B.active && B.boosting,
                     Cabin.InRange(Distance,51.));
    }
    auto& Peer=*Models.Last();
    const auto* Other=Player.Lobby ? Player.Lobby->Other() : nullptr;
    if(!Room && Other)
    {
        const auto& Friend=Player.Lobby->Style();
        Peer.Apply(World,Friend.model,Friend.Look(),Police,false,OtherDetail,RivWay::BotCount+1);
        Peer.Pose(*Other,RoadTransform(*Other),Time,Emergency,Player.Lobby->FriendBoost());
    }
    else Peer.Hide();
    Checkpoint(Player,Game);
    if(Tyres)
    {
        Tyres->Update(S,Player.State,Other,Other ? Player.Lobby->Style().model : 0,
                      Game.bWorldPaused ? 0 : Dt,!Room,BrakePressure);
        Models[0]->Grime(Tyres->BodyFilm(0));
        Peer.Grime(Tyres->BodyFilm(1));
        for(int I=0;I<RivWay::BotCount;++I) Models[I+1]->Grime(Tyres->BodyFilm(I+2));
    }
    BrakePressure=-1.;
}
