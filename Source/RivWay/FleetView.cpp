#include "FleetView.h"
#include "RivMarkerLayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "CameraRig.h"
#include "InterfaceArt.h"
#include "RivText.h"
#include "RivDetailMesh.h"
#include "RoadGame.h"
#include "PadGameMode.h"
#include "DriveLobby.h"
#include "SharedRoad.h"
#include "VehicleContact.h"
#include "PanelLattice.h"
#include "RivLinearTexture.h"
#include "WreckMotion.h"
#include "Pavement.h"
#include "TyreEffects.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
constexpr double Degrees=180./RivWay::Pi;
constexpr int FleetBodyCount=RivWay::BodyCount;
enum : int { CaliperKit=2*FleetBodyCount,YokeKit,SteeringKit,PatrolKit,NudgeBarKit,
    PilotKit,CommuterKit,RaceLidKit,CapKit,UpperArmKit,ForearmKit,GloveKit,PointerKit,BootKit,KitCount };
constexpr auto& HalfLength=RivWay::HalfLengthCm;
constexpr RivWay::CoachWear::Panel DonorPanels[][3][2]={
#include "DonorPanels.inl"
};
static_assert(std::size(DonorPanels)==FleetBodyCount);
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
    for(const auto& B:Game.Run.bots) if(B.active || B.Retained()) Check(B.body,B.model);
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
                           FVector Centre=FVector::ZeroVector,FVector Scale=FVector::OneVector,
                           bool FullTextureDetail=false)
{
    auto* Mesh=NewObject<URivDetailMesh>(Actor);
    Actor->AddInstanceComponent(Mesh);
    Mesh->SetupAttachment(Parent ? Parent : Actor->GetRootComponent());
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->bForceMipStreaming=FullTextureDetail;
    Mesh->SetStaticMesh(Shape);
    Mesh->SetRelativeLocation(Centre);
    Mesh->SetRelativeScale3D(Scale);
    Mesh->RegisterComponent();
    return Mesh;
}

// Rasterize the composite game font only when a caption changes. On SM5+
// the widget is an ink source for the post-tonemap depth-tested pass.
UWidgetComponent* WorldPanel(AActor* Actor,FVector2D Size,bool Native)
{
    auto* Panel=NewObject<UWidgetComponent>(Actor);
    Actor->AddInstanceComponent(Panel);
    Panel->SetupAttachment(Actor->GetRootComponent());
    Panel->SetWidgetSpace(EWidgetSpace::World);
    Panel->SetWindowFocusable(false);
    Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panel->SetGenerateOverlapEvents(false);
    Panel->SetCanEverAffectNavigation(false);
    Panel->SetCastShadow(false);
    Panel->SetDrawSize(Size);
    Panel->SetBlendMode(EWidgetBlendMode::Transparent);
    Panel->SetManuallyRedraw(true);
    if(Native)
    {
        // Consume any new distance or finish text after the driver's tick.
        Panel->SetTickGroup(TG_PostUpdateWork);
        Panel->SetTickWhenOffscreen(true);
        Panel->SetRenderInMainPass(false);
        Panel->SetRenderInDepthPass(false);
        Panel->SetVisibleInRayTracing(false);
    }
    Panel->RegisterComponent();
    return Panel;
}

TSharedRef<SWidget> WorldLabel(const FString& Label,int Size,int Outline=0,EHorizontalAlignment Align=HAlign_Center)
{
    auto Font=FCoreStyle::GetDefaultFontStyle(TEXT("BoldCondensed"),Size);
    Font.OutlineSettings=FFontOutlineSettings(Outline,FLinearColor::Black);
    return SNew(SScaleBox).HAlign(Align).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
    [
        SNew(STextBlock).Font(Font).Text(FText::FromString(Label)).ColorAndOpacity(FLinearColor::White)
    ];
}

// Only letters are rasterized into Slate targets. The screen-space
// feather is rendered under the ink in RivMarker.usf, with its own opacity.
TSharedRef<SWidget> Lettering(const FString& Text,int Size)
{
    auto Content=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        .Padding(FMargin(Size*.29f,Size*.046f))
        [ WorldLabel(Text,Size) ];
    // Distances can change on every single tick. On the frame a new
    // string is supplied there is no cached Slate layout to query yet.
    Content->SlatePrepass(1.f);
    return Content;
}

// Use Slate's shaped text width, including the same insets as Lettering.
// Sampling the desired size after layout avoids byte/character estimates
// for Cyrillic names, narrow digits and languages with longer words.
float LabelSpan(const UWidgetComponent* Panel)
{
    const auto& Caption=Panel->GetSlateWidget();
    if(!Caption) return 0.f;
    const FVector2D Desired=Caption->GetDesiredSize();
    const FVector2D Canvas=Panel->GetDrawSize();
    const double Fit=FMath::Min(1.,Canvas.Y/FMath::Max(Desired.Y,1.));
    return float(FMath::Clamp(Desired.X*Fit/FMath::Max(Canvas.X,1.),0.,1.));
}
}

// Reuse a board and one strip mesh per nearby start, not per event in
// the catalogue. Refresh the arrow only when the heading visibly changes.
struct FRivEventGate
{
    AActor* Actor;
    UWidgetComponent* Board;
    UProceduralMeshComponent* Paint;
    UMaterialInstanceDynamic* Ink;
    TStrongObjectPtr<UTexture2D> Symbol,Direction;
    FSlateImageBrush Pointer{static_cast<UObject*>(nullptr),FVector2f(110,110)};
    TSharedPtr<SImage> Heading;
    int Bearing=1000;
    FSlateImageBrush Badge{static_cast<UObject*>(nullptr),FVector2f(112,112)};
    FSlateRoundedBoxBrush Frame{FLinearColor(.012f,.026f,.046f,.86f),5.f,FLinearColor(.9f,.96f,1.f,.95f),4.f};
    int Id=-1,Language=-1;
    TArray<FVector> Stripes;
    float Visibility=-1.f;
    FVector Centre,ReverseCentre;
    static constexpr double PanelWidth=1120.;

    FRivEventGate(UWorld* World,UMaterialInterface* Material,bool Native)
    {
        Actor=Rig(World);
        Board=WorldPanel(Actor,FVector2D(PanelWidth,178),Native);
        if(Native) Frame=FSlateRoundedBoxBrush(FLinearColor::Transparent,0.f);
        Paint=NewObject<UProceduralMeshComponent>(Actor);
        Actor->AddInstanceComponent(Paint);
        Paint->SetupAttachment(Actor->GetRootComponent());
        Paint->SetMobility(EComponentMobility::Movable);
        Paint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Paint->SetGenerateOverlapEvents(false);
        Paint->SetCanEverAffectNavigation(false);
        Paint->SetCastShadow(false);
        Ink=UMaterialInstanceDynamic::Create(Material,Actor);
        Ink->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.1f,1.6f,0.f));
        Paint->SetMaterial(0,Ink);
        Paint->RegisterComponent();
    }

    void Mark(const RivWay::Lane& Lane)
    {
        // The same oriented lane and bounds as RoadSession::AtStart.
        // Conform short strips to the pavement instead of drawing a flat
        // arrow through crests, camber or an unrelated bridge deck.
        using RivWay::Point;
        const Point Axis=Lane.Dir();
        const double Width=FMath::Min(10.,Lane.Road().startWidth);
        auto Surface=[&](Point Local)
        {
            const Point P=Lane.Centre()+Axis*Local.x+Axis.normal()*Local.y;
            return FVector(P.x,P.y,RivWay::Pavement::Height(P,Lane.Road().main())+.043)*100.;
        };
        const FVector Origin=Surface({});
        Actor->SetActorLocation(Origin);
        Centre=Surface({13.,0.});
        ReverseCentre=Surface({-13.,0.});
        TArray<FVector> Points,Normals;
        TArray<int32> Indices;
        auto Strip=[&](Point A,Point B,double Thickness)
        {
            const Point D=B-A;
            const int N=FMath::CeilToInt(D.length()/1.5);
            const Point Edge=D.normal()*(Thickness*.5/D.length());
            for(int J=0;J<=N;++J)
            {
                const Point P=A+D*(double(J)/N);
                const int I=Points.Num();
                Points.Add(Surface(P+Edge)-Origin);
                Points.Add(Surface(P-Edge)-Origin);
                if(J) Indices.Append({I-2,I,I+1,I-2,I+1,I-1});
            }
        };
        for(double Sign:{-1.,1.})
        {
            Strip({-18.,Sign*Width},{18.,Sign*Width},.11);
            Strip({Sign*18.,-Width},{Sign*18.,Width},.11);
            for(double X:{-12.,-2.,8.})
                for(double Delta:{0.,2.2})
                    Strip({X+Delta,Sign*Width*.52},{X+Delta+2.5,0.},.66);
        }
        Normals.Init(FVector::UpVector,Points.Num());
        Paint->CreateMeshSection(0,Points,Indices,Normals,{},{},{},false);
        Stripes=MoveTemp(Points);
        Visibility=-1.f;
    }

    void Show(FRivGame& Game,int EventId,const RivWay::Lane& Lane,const FVector& Eye,const RivWay::Car& Driver)
    {
        const auto& Profile=Game.Run.profile;
        if(Actor->IsHidden()) Actor->SetActorHiddenInGame(false);
        if(Id!=EventId || Language!=Profile.settings.language)
        {
            if(Id!=EventId) Mark(Lane);
            Id=EventId;
            Language=Profile.settings.language;
            const auto& Event=RivWay::Events[Id];
            const auto Accent=Profile.police ? RGB(0x65caff) : RGB(0x67fbd0);
            Ink->SetVectorParameterValue(TEXT("Color"),Accent);
            Symbol.Reset(RivHUD::WorldSymbol(Game,RivHUD::EventSymbol(Id,Profile.police)));
            Direction.Reset(RivHUD::WorldSymbol(Game,RivHUD::Arrow));
            Pointer.SetResourceObject(Direction.Get());
            Bearing=1000;
            Badge.SetResourceObject(Symbol.Get());
            const FString Title=RivText::Upper(RivHUD::Kinds[int(Event.kind)]);
            const FString Details=FString(RivHUD::Events[Id])+TEXT("   /   ")+RivHUD::Levels[Event.tier];
            Board->SetSlateWidget(
                SNew(SBorder).BorderImage(&Frame).Padding(FMargin(26,12))
                [
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,28,0)
                    [ SNew(SImage).Image(&Badge).ColorAndOpacity(Accent) ]
                    +SHorizontalBox::Slot().FillWidth(1)
                    [
                        SNew(SVerticalBox)
                        +SVerticalBox::Slot().FillHeight(.59f) [ WorldLabel(Title,59,0,HAlign_Left) ]
                        +SVerticalBox::Slot().FillHeight(.41f) [ WorldLabel(Details,39,0,HAlign_Left) ]
                    ]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(17,0,8,0)
                    [ SAssignNew(Heading,SImage).Image(&Pointer).RenderTransformPivot(FVector2D(.5,.5)) ]
                ]);
        }
        const float Alpha=float(Game.Run.StartMarkAlpha());
        if(Alpha!=Visibility)
        {
            Visibility=Alpha;
            // These stripes are opaque and conform to banked pavement.
            // Close each edge pair in place so arrows never clip the road.
            TArray<FVector> Vertices=Stripes;
            for(int32 I=0;I+1<Vertices.Num();I+=2)
            {
                const auto Half=(Stripes[I+1]-Stripes[I])*(.5*(1.-Alpha));
                Vertices[I]+=Half;
                Vertices[I+1]-=Half;
            }
            Paint->UpdateMeshSection(0,Vertices,{},{},{},{});
            Ink->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.1f,1.6f*Alpha,0.f));
        }
        // The board stays on the far side when approaching in reverse.
        // Its arrow shows the required rotation relative to the driver.
        const double Angle=std::remainder(Lane.Dir().heading()-Driver.heading,2.*RivWay::Pi);
        const int Next=FMath::RoundToInt(Angle*Degrees/5.);
        if(Bearing!=Next)
        {
            Bearing=Next;
            const FSlateRenderTransform Rotation{FQuat2D(float(Bearing*5./Degrees))};
            Heading->SetRenderTransform(TOptional<FSlateRenderTransform>(Rotation));
            Heading->SetColorAndOpacity(FMath::Abs(Bearing)>9 ? RGB(0xff8659) : RGB(0x67fbd0));
            Board->RequestRenderUpdate();
        }
        const auto& Anchor=std::cos(Angle)<0 ? ReverseCentre : Centre;
        const double Range=FVector::Distance(Anchor,Eye)*.01;
        const double Size=FMath::Clamp(1.3+Range*.41,3.5,27.);
        const FVector Position=Anchor+FVector(0,0,375.+Size*10.);
        Board->SetWorldLocationAndRotation(Position,(Eye-Position).Rotation());
        Board->SetRelativeScale3D(FVector(Size*100./PanelWidth));
    }
};

// The widget components only update high-resolution ink when the spelling
// changes. Their world meshes stay out of depth, velocity and scene colour.
struct FRivLabelCache
{
    AActor* Rack;
    struct FTag
    {
        UWidgetComponent* Panel=nullptr;
        FString Text;
    };
    FTag Contact{};
    TArray<FTag> Distances;
    int32 Used=0;

    explicit FRivLabelCache(UWorld* World):Rack(Rig(World)) {}
    void Close() { if(IsValid(Rack)) Rack->Destroy(); Rack=nullptr; }
    UWidgetComponent* Caption(const FString& Text,bool Driver)
    {
        if(!Driver && Used==Distances.Num()) Distances.AddDefaulted();
        auto& Tag=Driver ? Contact : Distances[Used++];
        if(!Tag.Panel)
            Tag.Panel=WorldPanel(Rack,Driver ? FVector2D(712,104) : FVector2D(224,104),true);
        if(Tag.Text!=Text)
        {
            Tag.Text=Text;
            Tag.Panel->SetSlateWidget(Lettering(Text,Driver ? 60 : 57));
            Tag.Panel->RequestRenderUpdate();
        }
        return Tag.Panel;
    }
};

bool FFleetView::GatePanel(int Index,FVector& Centre,double& Height,double& Aspect) const
{
    if(Index<0 || Index>=2 || !Gate[Index] || Gate[Index]->IsHidden() || GateAlpha[Index]<.05f) return false;
    const auto* Panel=Legend[Index];
    Centre=Panel->GetComponentLocation();
    const auto Canvas=Panel->GetDrawSize();
    Height=Canvas.Y*Panel->GetComponentScale().X;
    const double Span=LabelSpan(Panel);
    Aspect=Canvas.X/Canvas.Y*(Span>0. ? Span : 1.);
    return true;
}

void FFleetView::DrawMarkers(APadCar& Player,FRivGame& Game)
{
    if(!Layer) return;
    using E=FRivMarker::EStyle;
    TArray<FRivMarker,TInlineAllocator<24>> Signs;
    for(int I=0;I<2;++I)
    {
        if(!Gate[I] || Gate[I]->IsHidden()) continue;
        auto* Panel=Legend[I];
        const FVector2D Size=Panel->GetDrawSize();
        Signs.Add({E::Gate,Panel->GetComponentLocation(),Panel->GetRenderTarget(),Size*Panel->GetComponentScale().X,
                   FLinearColor(1,1,1,GateAlpha[I]),1.f,0.f,bGateCovered[I],LabelSpan(Panel)});
    }
    for(const auto& Entry:Entrances)
    {
        if(Entry->Actor->IsHidden()) continue;
        auto* Panel=Entry->Board;
        const FVector2D Size=Panel->GetDrawSize();
        Signs.Add({E::Event,Panel->GetComponentLocation(),Panel->GetRenderTarget(),Size*Panel->GetComponentScale().X,
                   FLinearColor(1,1,1,Entry->Visibility)});
    }
    if(Game.OnRoad() && !Game.Run.crash.Active() && Game.Run.phase!=RivWay::Phase::Intro && Game.ShowsInstruments())
    {
        RivHUD::FDriverTags Tags;
        RivHUD::DriverTags(Player,Game,Tags);
        if(Captions) Captions->Used=0;
        for(const auto& Tag:Tags)
        {
            using T=RivHUD::FDriverTag;
            const auto P=Tag.Anchor;
            auto* Symbol=RivHUD::WorldSymbol(Game,Tag.Shape);
            if(Tag.Type==T::Contact) Signs.Add({E::Pointer,P,Symbol,{14.,14.},Tag.Tint});
            if(Tag.Type==T::Traffic)
                Signs.Add({E::Traffic,P,Symbol,{Tag.Width+2.,26.},Tag.Tint,float(Tag.Life),-7.5f});
            else if(Tag.Type==T::Facility)
                Signs.Add({E::Badge,P,Symbol,{32.,32.},Tag.Tint,1.f,0.f,Tag.bKeepClear});
            if(!Tag.Label.IsEmpty())
            {
                if(!Captions) Captions=MakeShared<FRivLabelCache>(Player.GetWorld());
                const bool Driver=Tag.Type==T::Contact;
                auto* Source=Captions->Caption(Tag.Label,Driver);
                Signs.Add({Driver ? E::Name : E::Distance,P,Source->GetRenderTarget(),{Driver ? 178. : 56.,26.},
                           FLinearColor::White,1.f,Driver ? -20.f : Tag.Shape==RivHUD::Pump ? -29.f : 29.f,
                           Tag.bKeepClear,LabelSpan(Source)});
            }
        }
    }
    Layer->Submit(Signs);
}

class FRivMesh
{
    FFleetView& Library;
    const int AxleIndex;
    AActor* Actor=nullptr;
    UStaticMeshComponent* Shell=nullptr;
    UStaticMeshComponent* Exterior=nullptr;
    UMaterialInstanceDynamic* BodyFinish=nullptr;
    UPointLightComponent* Blaze=nullptr;
    RivWay::CoachWear::Suspension Suspension;
    double LastPoseTime=-1.;
    // A recycled traffic slot can receive a different car with exactly
    // the same dent count and health as the last occupant.
    float LastSkin[36]{};
    double LastFlexTime=-1.;
    unsigned LastImpact=0;
    RivWay::CoachWear::PanelLattice Springs;
    RivWay::CoachWear::PanelShape RestShape;
    TStrongObjectPtr<UTexture2D> FlexMap;
    RivWay::WreckMotion Burn;
    FTransform LooseOrigin;
    int LooseHub=0;
    bool AxleChosen=false,Released=false;
    bool Wrecked=false,Deformed=false;
    RivWay::CoachWear::History Wear;
    UStaticMeshComponent* Wheels[4]{};
    USceneComponent* Knuckles[4]{};
    UStaticMeshComponent* Calipers[4]{};
    UStaticMeshComponent* Clamps[2]{};
    UStaticMeshComponent* Yoke=nullptr;
    UTextRenderComponent* Registration=nullptr;
    UStaticMeshComponent* PlatePanel=nullptr;
    UStaticMeshComponent* Needles[2]{};
    FVector Hubs[4]{};
    double BrakeOffset=0.;
    FVector Ports[2]{},Projectors[2]{};
    UMaterialInstanceDynamic *Enamel=nullptr,*Spokes=nullptr;
    int DirtLevel=0,SandLevel=0;
    FLinearColor Water{0.f,1.f,0.f};
    UMaterialInstanceDynamic* Rear=nullptr;
    UProceduralMeshComponent* LightGuides=nullptr;
    void DivoLights()
    {
        // A continuous lens over the individual LED tips keeps the signature
        // readable at chase-camera distance. Coordinates in shell-local cm.
        LightGuides=NewObject<UProceduralMeshComponent>(Actor);
        Actor->AddInstanceComponent(LightGuides);
        LightGuides->SetupAttachment(Shell);
        LightGuides->SetMobility(EComponentMobility::Movable);
        LightGuides->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        LightGuides->SetCanEverAffectNavigation(false);
        LightGuides->SetCastShadow(false);
        LightGuides->SetGenerateOverlapEvents(false);
        TArray<FVector> Vertices,Normals;
        TArray<int32> Indices;
        auto Lens=[&](std::initializer_list<FVector> Curve,double Side)
        {
            constexpr int Sides=8;
            int Previous=-1;
            for(auto I=Curve.begin();I!=Curve.end();++I)
            {
                const FVector Next=I+1==Curve.end() ? *I : I[1];
                const FVector Prev=I==Curve.begin() ? *I : I[-1];
                const FVector Along=(Next-Prev).GetSafeNormal();
                const FVector Back=FVector::CrossProduct(FVector::UpVector,Along).GetSafeNormal();
                const FVector Up=FVector::CrossProduct(Along,Back);
                const int Start=Vertices.Num();
                for(int J=0;J<Sides;++J)
                {
                    const double Angle=J*2.*RivWay::Pi/Sides;
                    const auto Normal=Back*std::cos(Angle)+Up*std::sin(Angle);
                    const auto P=*I+Normal*1.33;
                    Vertices.Add({P.X,Side*P.Y,P.Z});
                    Normals.Add({Normal.X,Side*Normal.Y,Normal.Z});
                    if(Previous<0) continue;
                    const int K=(J+1)%Sides;
                    const int A=Previous+J,B=Previous+K,C=Start+K,D=Start+J;
                    if(Side>0.) Indices.Append({A,B,C,A,C,D});
                    else Indices.Append({A,C,B,A,D,C});
                }
                Previous=Start;
            }
        };
        for(double Side:{-1.,1.})
        {
            Lens({{-226.6,0.,70.3},{-225.5,18.,71.1},{-227.3,28.,71.},
                  {-229.4,35.,70.7},{-228.3,41.,70.4},{-225.,47.,69.4},
                  {-220.,54.,68.6},{-216.,60.,68.9},{-211.7,66.,69.2},
                  {-206.1,72.,69.6},{-199.,80.,69.8},{-194.8,87.,68.4}},Side);
            Lens({{-227.2,0.,54.1},{-226.,18.,56.},{-227.1,27.,59.4},{-229.,34.,62.1},
                  {-229.2,39.,65.},{-228.3,41.,70.4}},Side);
        }
        LightGuides->CreateMeshSection(0,Vertices,Indices,Normals,{},{},{},false);
        LightGuides->SetMaterial(0,Rear);
        LightGuides->RegisterComponent();
    }

    UMaterialInstanceDynamic* Glass=nullptr;
    UMaterialInstanceDynamic* Flashes[2]{};
    int Detail=-1,Last=-1,Paint=-1,Rims=-1,Stripe=-1,Studio=0,Flash=-1,Tint=-1;
    bool DriverView=false;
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
    // Switch the shell only on the first hit and after repairs. The five
    // sections share one per-car displacement field across LODs and seams.
    // Keep glass tint, paint, road film, brake lights and livery intact.
    void DamageFinish(bool Damaged)
    {
        if(Exterior)
        {
            const int Index=Exterior->GetMaterialIndex(TEXT("Donor"));
            auto* Parent=Damaged ? Library.DentedDonor.Get() : Exterior->GetStaticMesh()->GetMaterial(Index);
            auto* Next=Mat::Create(Parent,Actor);
            // The intact parent is a per-model instance. Include its atlases
            // and dimensions as well as the dynamic paint, lamps and film.
            Next->CopyMaterialUniformParameters(BodyFinish);
            Exterior->SetMaterial(Index,Next);
            BodyFinish=Next;
            auto* Cover=Mat::Create(Damaged ? Library.DentedGlass.Get() : Library.CabinGlass.Get(),Actor);
            Cover->CopyParameterOverrides(Glass);
            Exterior->SetMaterialByName(TEXT("Glazing"),Cover);
            Exterior->SetMaterialByName(TEXT("Coach"),Damaged ? Library.DentedCoach.Get() : nullptr);
            Glass=Cover;
            return;
        }
        auto Replace=[&](FName Slot,UMaterialInterface* Parent)
        {
            const int Index=Shell->GetMaterialIndex(Slot);
            auto* D=Mat::Create(Parent,Actor);
            D->CopyParameterOverrides(CastChecked<Mat>(Shell->GetMaterial(Index)));
            Shell->SetMaterial(Index,D);
            return D;
        };
        auto* PaintFinish=Damaged ? Library.DentedEnamel.Get() : Library.Finish.Get();
        Enamel=Replace(TEXT("Paint"),PaintFinish);
        auto* Lamp=Replace(TEXT("Lamp"),PaintFinish);
        if(LightGuides)
        {
            auto* Lens=Mat::Create(PaintFinish,Actor);
            Lens->CopyParameterOverrides(Rear);
            LightGuides->SetMaterial(0,Lens);
            Rear=Lens;
        }
        else Rear=Lamp;
        Replace(TEXT("Ice"),PaintFinish);
        Glass=Replace(TEXT("Glazing"),Damaged ? Library.DentedGlass.Get() : Library.CabinGlass.Get());
        Shell->SetMaterialByName(TEXT("Coach"),Damaged ? Library.DentedCoach.Get() : nullptr);
    }
    FVector Socket(FName Name) const
    {
        if(Exterior && Exterior->DoesSocketExist(Name))
            return Exterior->GetSocketTransform(Name,RTS_Component).GetLocation();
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
    // Retain the failed corner for the lifetime of this wreck, even if
    // traffic pushes it again. Prefer a strong blow near the wheel well.
    void BreakAxle(const float* Skin)
    {
        LooseHub=(Last*3+AxleIndex)%4;
        double Best=0.;
        for(int Hit=0;Hit<6;++Hit)
        {
            const float* Patch=Skin+4*Hit;
            if(Patch[2]<=0.f) continue;
            for(int I=0;I<4;++I)
            {
                const double X=Patch[0]-Hubs[I].X,Y=Patch[1]-Hubs[I].Y;
                const double Load=Patch[2]/(1.+(X*X+Y*Y)/10000.);
                if(Load>Best) { Best=Load; LooseHub=I; }
            }
        }
        // Buckle the outer lip and the tyre shoulder together. This single
        // contact is local to the standard 34 cm rim, not the car shell.
        for(int I=0;I<4;++I)
        {
            Wheels[I]->SetCustomPrimitiveDataVector3(0,FVector(13.,9.,I==LooseHub ? 10. : 6.));
            Wheels[I]->SetCustomPrimitiveDataFloat(24,I<2 ? 1.17f : 1.96f);
        }
    }
    void BrokenWheel(int I,FVector Hub,double Rotation,const FTransform& Position,bool MainRoad)
    {
        const double Side=I%2 ? 1. : -1.;
        const double End=I<2 ? 1. : -1.;
        const double Radius=Hubs[I].Z,Scale=Radius/34.;
        const bool Loose=I==LooseHub;
        const double Severity=Loose ? 1. : I==(LooseHub^1) ? .61 : I==(LooseHub^2) ? .48 : .29;
        const double Collapse=Severity*Burn.sag;
        const double Camber=-Side*(Loose ? Burn.tilt : 29.*Collapse);
        const double Toe=-Side*End*(Loose ? 17.*Burn.travel : 13.*Collapse);
        const double Flat=1.-(Loose ? .09 : .34)*Collapse;
        const double Bulge=1.+.07*Collapse;
        const double Width=(BrakeOffset+8.6*Scale)*Bulge;
        const double Angle=FMath::Abs(Camber)/Degrees;
        const FQuat Bent=FRotator(0.,Toe,Camber).Quaternion();
        // The brake stays on the bent stub axle. Once released, the wheel
        // follows its own ground plane even if the shell gets pushed away.
        const auto Carrier=Loose ? FRotator(0.,Toe,-Side*17.*Collapse).Quaternion() : Bent;
        const FVector BrakeHub=Hub+FVector(-End*6.,Side*3.,-8.)*Collapse;
        if(Loose)
        {
            if(!Released) LooseOrigin=Position;
            Released=Burn.release>=.5;
            Hub=Hubs[I]+FVector(-End*49.,Side*84.,0.)*Burn.travel;
            const auto Print=LooseOrigin.TransformPosition(FVector(Hub.X,Hub.Y,0.));
            const auto Axis=LooseOrigin.GetUnitAxis(EAxis::Z);
            Hub.Z+=100.*RivWay::Pavement::Travel({Print.X*.01,Print.Y*.01},Print.Z*.01,
                                                 {Axis.X,Axis.Y},Axis.Z,MainRoad)+Burn.bounce;
            Rotation-=End*Degrees*49./Radius*Burn.travel;
        }
        else
        {
            Hub.X-=End*Radius*.23*Collapse;
            Hub.Y+=Side*Radius*.34*Collapse*Collapse;
        }
        // Support of a rounded tyre section as it tips onto its outer side.
        Hub.Z+=2.5+(Radius*Flat-2.5)*std::cos(Angle)+(Width-2.5)*std::sin(Angle)-Radius;
        const FQuat AxisPose=Bent*FRotator(0.,0.,90.).Quaternion();
        if(Loose)
            Knuckles[I]->SetWorldLocationAndRotation(LooseOrigin.TransformPosition(Hub),LooseOrigin.GetRotation()*AxisPose);
        else Knuckles[I]->SetRelativeLocationAndRotation(Hub,AxisPose);
        Wheels[I]->SetRelativeRotation(I%2 ? FRotator(0.,Rotation,-90.) : FRotator(0.,Rotation+180.,90.));
        Wheels[I]->SetRelativeScale3D(FVector(Scale,Scale*Bulge,Scale*Flat));
        const FVector Offset=Carrier.RotateVector(FVector(0.,Side*BrakeOffset*Bulge,0.));
        Calipers[I]->SetRelativeLocationAndRotation((Loose ? BrakeHub : Hub)+Offset,
            Carrier*FRotator(I<2 ? 0. : 180.,0.,0.).Quaternion());
    }
public:
    FRivMesh(FFleetView& Assets,int Index):Library(Assets),AxleIndex(Index) {}
    void Destroy(bool KeepImpact=false)
    {
        if(IsValid(Actor)) Actor->Destroy();
        Actor=nullptr;
        Blaze=nullptr;
        Registration=nullptr; PlatePanel=nullptr;
        Suspension={};
        LastPoseTime=-1.;
        // Replacing the rig to drop a wheel must not discard the final blow.
        // New components always need their own material and primitive data.
        if(KeepImpact) LastSkin[35]=-1.f;
        else
        {
            Springs.Reset();
            LastFlexTime=-1.;
            LastImpact=0;
            FMemory::Memzero(LastSkin,sizeof(LastSkin));
        }
        FlexMap.Reset();
        RestShape.Reset();
        Wrecked=Deformed=false;
        Clamps[0]=Clamps[1]=nullptr;
        Burn={};
        AxleChosen=Released=false;
        Exterior=nullptr;
        BodyFinish=nullptr;
        Wear={};
        Enamel=Spokes=Glass=Rear=nullptr;
        LightGuides=nullptr; Braking=false;
        DirtLevel=SandLevel=0;
        Water=FLinearColor(0.f,1.f,0.f);
        Driver=Rider{};
        for(auto& Needle:Needles) Needle=nullptr;
        Last=-1;
    }
    void Grime(const FTyreEffects& Tracks,int Slot,float Light)
    {
        if(!Enamel || !Actor || Actor->IsHidden() || Studio || Wrecked) return;
        // Avoid unnecessary render commands for 27 instances on every frame.
        const auto& Film=Tracks.Panel(Slot);
        auto Quantise=[](double Value) { return FMath::RoundToInt(Value*64.)/64.f; };
        const FLinearColor Wet(Quantise(Film.beads),Quantise(Light),
                               Film.beads>.005 ? Quantise(Film.wind) : 0.f);
        if(Wet!=Water)
        {
            Water=Wet;
            static const FName Rain(TEXT("PanelWater"));
            if(Glass) Glass->SetVectorParameterValue(Rain,Wet);
            (BodyFinish ? BodyFinish : Enamel)->SetVectorParameterValue(Rain,Wet);
        }
        const auto& Coating=Tracks.BodyFilm(Slot);
        const int Deposit=FMath::RoundToInt(Coating.amount*128.);
        const int Mineral=Deposit ? FMath::RoundToInt(Coating.sand*32.) : 0;
        if(Deposit==DirtLevel && Mineral==SandLevel) return;
        DirtLevel=Deposit;
        SandLevel=Mineral;
        static const FName Param(TEXT("RoadFilm"));
        FLinearColor Coat(DirtLevel/128.f,SandLevel/32.f,float(FMath::Abs(Hubs[0].X)));
        Enamel->SetVectorParameterValue(Param,Coat);
        if(BodyFinish) BodyFinish->SetScalarParameterValue(TEXT("Dirt"),Coat.R);
        Coat.B=-1.f; // rotating rim, in wheel space
        if(Spokes) Spokes->SetVectorParameterValue(Param,Coat);
    }
    void Hide()
    {
        if(Actor && !Actor->IsHidden()) Actor->SetActorHiddenInGame(true);
        if(Blaze) Blaze->SetVisibility(false);
        LastPoseTime=LastFlexTime=-1.;
        if(Springs.Active()) Springs.Reset();
    }
    bool Headlamps(FVector& Left,FVector& Right,FQuat& Rotation) const
    {
        if(!Actor || Actor->IsHidden() || !Shell || Wrecked || Clamps[0]) return false;
        const auto& Pose=Shell->GetComponentTransform();
        Rotation=Pose.GetRotation();
        Left=Pose.TransformPosition(Projectors[0]);
        Right=Pose.TransformPosition(Projectors[1]);
        return Right!=Left;
    }
    FVector DriverEye() const
    {
        // The eye sits inside the visor, relative to each model's neck
        // socket. Ignore helmet look animation while keeping chassis roll.
        return Shell->GetComponentTransform().TransformPosition(
            Driver.Head->GetRelativeLocation()+FVector(11,0,15*Driver.Head->GetRelativeScale3D().Z));
    }
    void Apply(UWorld* W,int Id,const RivWay::Setup& Options,bool Law,bool Room,int Quality,int Number=0,bool Cockpit=false,bool Debris=false,bool Detained=false)
    {
        // Both sets have transparent glass. The cockpit always uses the
        // high-detail dashboard with calibrated gauge and pointer sockets.
        const bool Direct=Library.bOriginalBodies && !Cockpit;
        const int Mode=Room ? (Law ? 2 : 1) : 0;
        const FString Tag=Number ? FString::Printf(TEXT("%s %03d"),Law ? TEXT("PD") : TEXT("RW"),
            (119+Number*183+Id*37)%1000) : FString(ANSI_TO_TCHAR(Options.plate.data()));
        if(Last==Id && Detail==Quality && Paint==Options.paint && Rims==Options.rims && Stripe==Options.stripe &&
           Wrecked==Debris && (Clamps[0]!=nullptr)==Detained && Studio==Mode && Police==Law && Text==Tag && Direct==(Exterior!=nullptr))
        {
            if(Actor->IsHidden()) Actor->SetActorHiddenInGame(false);
            return;
        }
        Destroy(Debris && !Wrecked && Last==Id && Police==Law && !Studio && !Room && LastFlexTime>=0.);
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
        const bool Civil=Id>=RivWay::CarCount;
        if(Direct)
        {
            // Keep the chassis sockets and suspension unmodified. Only the
            // wheel-free skin follows the sprung body, never the knuckles.
            Shell->SetVisibility(false);
            // Force mip residency on the player's component only. A flag
            // on the shared texture would persist after changing cars.
            Exterior=Part(Actor,Library.Donors[Id].Get(),Shell,FVector::ZeroVector,FVector::OneVector,AxleIndex==0);
            BodyFinish=Exterior->CreateDynamicMaterialInstance(Exterior->GetMaterialIndex(TEXT("Donor")));
            const int Factory=Civil ? RivWay::CivilFleet[Id-RivWay::CarCount].paint : RivWay::Fleet[Id].paint;
            BodyFinish->SetVectorParameterValue(TEXT("Paint"),RGB(RivWay::Paints[Paint]));
            BodyFinish->SetScalarParameterValue(TEXT("Repaint"),Paint==Factory ? 0.f : 1.f);
            BodyFinish->SetScalarParameterValue(TEXT("Stripe"),float(Stripe));
            BodyFinish->SetScalarParameterValue(TEXT("Law"),Police ? 1.f : 0.f);
        }
        auto* Glazed=Direct ? Exterior : Shell;
        Glass=Glazed->CreateDynamicMaterialInstance(Glazed->GetMaterialIndex(TEXT("Glazing")),Library.CabinGlass.Get());
        Rear=Material(0xf20b16,.59f,Room && Law ? .16f : .73f);
        // The Divo door folds inward just above the standard lettering.
        const bool HighMark=Id==15 || Id==17 || Id==19;
        Enamel=Material(RivWay::Paints[Paint],.932f,0,.49f,Police ? (HighMark ? 5 : 4) : Stripe);
        Shell->SetMaterialByName(TEXT("Paint"),Enamel);
        Ports[0]=Socket(TEXT("ExhaustL"));
        Ports[1]=Socket(TEXT("ExhaustR"));
        Projectors[0]=Socket(TEXT("HeadL"));
        Projectors[1]=Socket(TEXT("HeadR"));
        const bool SealedBeam=Id==RivWay::CarCount+9;
        Shell->SetMaterialByName(TEXT("Ice"),Material(SealedBeam ? 0xffeab9 : 0xbde7ff,.86f,
            !Room ? 3.11f : Law ? .28f : Id==9 ? 68.f : 22.f));
        if(Id==18 && !Direct)
        {
            // Keep the perforated reflector dark. Lighting every cutout
            // creates unstable red subpixels as the car moves away.
            Shell->SetMaterialByName(TEXT("Lamp"),Material(0x41070a,.52f,.065f));
            if(!Room) Rear->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.55f,2.15f,0.f));
            DivoLights();
        }
        else Shell->SetMaterialByName(TEXT("Lamp"),Rear);
        constexpr uint32 RimPaint[]={0x8994a1,0x242932,0xb7bec9,0xb98446,0xe7ebed,0xba2421};
        const bool Black=Id==1 || Id==7 || Id==9 || Id==13 || Id==16 || Id==17 || Id==19;
        Spokes=Debris ? Mat::Create(Library.DentedEnamel.Get(),Actor)
                      : Material(!Rims && Black ? 0x333840 : RimPaint[Rims%6],.81f,0,.79f);
        if(Debris)
        {
            Spokes->SetVectorParameterValue(TEXT("Color"),RGB(!Rims && Black ? 0x333840 : RimPaint[Rims%6]));
            Spokes->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.81f,0.f,0.f));
        }
        Mat* Brake=Debris ? Spokes : Material(Civil ? 0x58585d : Id==7 ? 0xb4e936 : Id==5 ? 0xf4cf33 : 0xe72a16,.63f,0,.38f);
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
            // Align local Z with the axle. The continuously varying angle
            // is now yaw, so crossing 90 degrees cannot snap the pitch
            // or perturb the steering in UE's relative rotator cache.
            auto* Pivot=NewObject<USceneComponent>(Actor);
            Actor->AddInstanceComponent(Pivot);
            Pivot->SetupAttachment(Actor->GetRootComponent());
            Pivot->SetMobility(EComponentMobility::Movable);
            Pivot->SetRelativeLocationAndRotation(Hubs[I],FRotator(0.,0.,90.));
            Pivot->RegisterComponent();
            Knuckles[I]=Pivot;
            Wheels[I]=Part(Actor,WheelModel,Pivot,FVector::ZeroVector,FVector(Scale));
            Wheels[I]->SetMaterialByName(TEXT("Rim"),Spokes);
            if(!Debris) Wheels[I]->SetMaterialByName(TEXT("Coach"),Library.FlatTyre.Get());
            Calipers[I]=Part(Actor,Library.Cars[CaliperKit].Get(),nullptr,Hubs[I],
                             FVector(CarrierScale,Outside,CarrierScale));
            Calipers[I]->SetMaterialByName(TEXT("Caliper"),Brake);
            Calipers[I]->SetCullDistance(3650.f);
            if(Detained && I<2)
            {
                // A boot turns with the steering knuckle but never spins with the rim.
                const double Width=(BrakeOffset+8.6*Scale)/12.5;
                Clamps[I]=Part(Actor,Library.Cars[BootKit].Get(),nullptr,Hubs[I],FVector(Scale,Width,Scale));
                Clamps[I]->SetCullDistance(5500.f);
            }
            if(Debris)
            {
                Wheels[I]->SetMaterialByName(TEXT("Coach"),Library.DentedCoach.Get());
                Calipers[I]->SetMaterialByName(TEXT("Coach"),Library.DentedCoach.Get());
            }
        }
        Yoke=Part(Actor,Library.Cars[Civil ? SteeringKit : YokeKit].Get(),Shell,Socket(TEXT("Column")));
        Yoke->SetCullDistance(2850.f);
        if(Police && !Debris) LawKit();
        if(!Text.IsEmpty() && !Debris)
        {
            if(Direct)
            {
                const FVector Panel=Socket(TEXT("Plate"))+FVector(1.15,0,0);
                auto* Backing=Part(Actor,Library.Box.Get(),Shell,Panel,FVector(.021,.526,.119));
                Backing->SetMaterial(0,Material(0xe7e9e8,.52f));
                Backing->SetCullDistance(3650.f);
                PlatePanel=Backing;
            }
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
            Registration=Plate;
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
    void SeatPlate(const uint8* Pixels)
    {
        if(!Registration) return;
        using Grid=RivWay::CoachWear::PanelLattice;
        // Match the atlas coordinates, BGRA packing and trilinear interpolation
        // of the coach material. Sample the two ends to rotate the rigid plate.
        const FVector Rest=Socket(TEXT("Plate"));
        auto Offset=[&](FVector P)
        {
            if(!Pixels) return FVector::ZeroVector;
            const FVector Q=P/Grid::Spacing+FVector(36,16,1);
            const FVector G(FMath::Clamp(Q.X,0.,Grid::X-1.),FMath::Clamp(Q.Y,0.,Grid::Y-1.),FMath::Clamp(Q.Z,0.,Grid::Z-1.));
            const int X=FMath::Min(int(G.X),Grid::X-2),Y=FMath::Min(int(G.Y),Grid::Y-2),Z=FMath::Min(int(G.Z),Grid::Z-2);
            FVector D=FVector::ZeroVector;
            for(int I=0;I<8;++I)
            {
                const int A=I&1,B=(I>>1)&1,C=I>>2;
                const auto* V=Pixels+4*(X+A+(Y+B)*Grid::X+(Z+C)*Grid::Layer);
                const double W=(A?G.X-X:1.-G.X+X)*(B?G.Y-Y:1.-G.Y+Y)*(C?G.Z-Z:1.-G.Z+Z);
                D+=FVector(V[2]-128,V[1]-128,V[0]-128)*(.25*W);
            }
            return D;
        };
        const FVector Across=FVector(0,42,0)+Offset(Rest+FVector(0,21,0))-Offset(Rest-FVector(0,21,0));
        const FVector Up=FVector(0,0,10)+Offset(Rest+FVector(0,0,5))-Offset(Rest-FVector(0,0,5));
        const auto Rotation=FRotationMatrix::MakeFromYZ(Across,Up).Rotator();
        const FVector Origin=Rest+Offset(Rest);
        Registration->SetRelativeLocationAndRotation(Origin,Rotation.Quaternion()*FRotator(0,180,0).Quaternion());
        if(PlatePanel) PlatePanel->SetRelativeLocationAndRotation(Origin+Rotation.RotateVector(FVector(1.15,0,0)),Rotation);
    }
    void PublishFlex()
    {
        using Grid=RivWay::CoachWear::PanelLattice;
        static_assert(Grid::X==73 && Grid::Y==33 && Grid::Z==25 && Grid::Spacing==8.f,
                      "Update PanelGrid sampling in Tools/dent_materials.py");
        TArray<uint8> Pixels;
        Pixels.SetNumUninitialized(Grid::Count*4);
        RestShape.Encode(Springs,Pixels.GetData());
        SeatPlate(Pixels.GetData());
        if(!FlexMap)
        {
            FlexMap.Reset(RivTextures::Linear(Grid::X,Grid::Y*Grid::Z,PF_B8G8R8A8,Pixels,TF_Bilinear));
            if(!FlexMap) return;
            auto* Body=Exterior ? Exterior : Shell;
            if(LightGuides) Rear->SetTextureParameterValue(TEXT("PanelGrid"),FlexMap.Get());
            // Paint, glazing and lamps already have individual instances.
            // Only allocate a per-car coach material on the first impulse.
            for(int I=0;I<Body->GetNumMaterials();++I)
            {
                auto* Finish=Body->GetMaterial(I);
                auto* Dynamic=Finish==Library.DentedCoach.Get() ?
                    Body->CreateDynamicMaterialInstance(I) : Cast<Mat>(Finish);
                if(Dynamic) Dynamic->SetTextureParameterValue(TEXT("PanelGrid"),FlexMap.Get());
            }
            return;
        }
        static const FUpdateTextureRegion2D Region(0,0,0,0,Grid::X,Grid::Y*Grid::Z);
        const auto Upload=MakeShared<TArray<uint8>,ESPMode::ThreadSafe>(MoveTemp(Pixels));
        FlexMap->UpdateTextureRegions(0,1,&Region,4*Grid::X,4,Upload->GetData(),
            [Upload](uint8* Data,const FUpdateTextureRegion2D*) { check(Data==Upload->GetData()); (void)Upload; });
    }
    void BodyWear(const RivWay::Car& State,double Fraction,double Clock)
    {
        const bool Damaged=!Studio && (Wrecked || Fraction<1. || State.wearRevision || State.dents);
        // Legacy saves may contain a panel mask at rounded full health.
        Wear.Update(State,Damaged && State.dents ? FMath::Min(Fraction,.99999) : Fraction);
        const double Elapsed=Clock-LastFlexTime;
        const bool Continuous=LastFlexTime>=0. && Elapsed>=0. && Elapsed<=.45;
        LastFlexTime=Clock;
        const bool NewImpact=State.wearRevision!=LastImpact;
        LastImpact=State.wearRevision;
        if(!Damaged && !Deformed) return;
        const float Ash=Wrecked ? float(Burn.charred) : 0.f;
        if(Deformed!=Damaged)
        {
            FlexMap.Reset();
            DamageFinish(Damaged);
            Deformed=Damaged;
        }
        RivWay::CoachWear::Surface Shape(State,Wear,Last,Exterior ? DonorPanels[Last] : nullptr,Ash);
        if(Wrecked)
        {
            if(!AxleChosen)
            {
                BreakAxle(Shape.data);
                AxleChosen=true;
            }
            if(Ash!=LastSkin[32])
                for(int I=0;I<4;++I)
                {
                    Wheels[I]->SetCustomPrimitiveDataFloat(32,Ash*(I==LooseHub ? .35f : .83f));
                    Calipers[I]->SetCustomPrimitiveDataFloat(32,Ash*.88f);
                }
            Shape.data[34]=float(RivWay::WreckMotion::EngineEnd(Last));
            Shape.data[33]=float(Last*.713+AxleIndex*1.181);
        }
        // Keep the permanent shape after the 450 ms spring response, even
        // on a parked vehicle or after a cull / save / mesh replacement.
        if(!Damaged || !Continuous) Springs.Reset();
        if(!Damaged) { RestShape.Reset(); SeatPlate(nullptr); }
        else
        {
            const bool SurfaceChanged=FMemory::Memcmp(LastSkin,Shape.data,32*sizeof(float))!=0;
            const bool Rebuild=NewImpact || SurfaceChanged || !Continuous;
            const bool Moved=Springs.Advance(Elapsed);
            if(Rebuild)
            {
                const bool Recoil=Continuous && (!Wrecked || NewImpact);
                RestShape.Form(State,Shape,Recoil ? &Springs : nullptr);
                if(Recoil) Springs.Strike(LastSkin,Shape.data);
            }
            if(RestShape.Loaded())
            {
                // Upload once more on the final tick to clear elastic offset.
                if(Rebuild || Moved || !FlexMap) PublishFlex();
                if(FlexMap) Shape.data[35]=1.f;
            }
        }
        static_assert(sizeof(LastSkin)==sizeof(Shape.data));
        if(!FMemory::Memcmp(LastSkin,Shape.data,sizeof(LastSkin))) return;
        FMemory::Memcpy(LastSkin,Shape.data,sizeof(LastSkin));
        (Exterior ? Exterior : Shell)->SetCustomPrimitiveDataFloatArray(0,TConstArrayView<float>(Shape.data));
        if(LightGuides) LightGuides->SetCustomPrimitiveDataFloatArray(0,TConstArrayView<float>(Shape.data));
    }
    void Wreck(double Fire,double Range)
    {
        Wrecked=Fire>=0.;
        if(Wrecked)
        {
            const auto Stage=RivWay::WreckMotion::At(Fire);
            if(Stage.age+.2<Burn.age) AxleChosen=Released=false;
            Burn=Stage;
        }
        if(!Wrecked || Fire<=0. || Range>45.)
        {
            if(Blaze) Blaze->SetVisibility(false);
            return;
        }
        if(!Blaze)
        {
            Blaze=NewObject<UPointLightComponent>(Actor);
            Actor->AddInstanceComponent(Blaze);
            Blaze->SetupAttachment(Shell);
            Blaze->SetMobility(EComponentMobility::Movable);
            Blaze->SetRelativeLocation(FVector(118.*RivWay::WreckMotion::EngineEnd(Last),0,128));
            Blaze->SetCastShadows(false);
            Blaze->SetLightColor(FLinearColor(1.f,.158f,.018f));
            Blaze->SetAttenuationRadius(480.f);
            Blaze->RegisterComponent();
        }
        Blaze->SetVisibility(true);
        Blaze->SetIntensity(float((2350.+270.*std::sin(19.*Fire)+330.*std::cos(32.*Fire))*
            Burn.flame*RivWay::Smooth((45.-Range)/12.)));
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
    void AuditWheels(const RivWay::Motorist& Bot,int Frame) const
    {
        // Inspect the live scene components after Pose. Axis vectors avoid
        // Euler flips past 90 degrees and include the left rims' half-turn.
        const auto& Root=Actor->GetActorTransform();
        const double Radius=RivWay::RollingRadius(Bot.model);
        const double Phase=Bot.progress/Radius;
        double Spin[4]{},Steer[4]{},Brake[4]{};
        bool OK=Library.bOriginalBodies ?
            (Exterior && Exterior->GetStaticMesh()==Library.Donors[Bot.model].Get() && Exterior->IsVisible() && !Shell->IsVisible()) :
            (!Exterior && Shell->IsVisible());
        if(!OK) UE_LOG(LogTemp,Error,TEXT("RivWay WheelAudit FAIL | model=%d unexpected exterior"),Bot.model);
        for(int I=0;I<4;++I)
        {
            const auto& Wheel=Wheels[I]->GetComponentTransform();
            const auto& Caliper=Calipers[I]->GetComponentTransform();
            const double Side=I%2 ? 1. : -1.;
            const double Yaw=I<2 ? Bot.body.steer : 0.;
            const FVector Forward(std::cos(Yaw),std::sin(Yaw),0.);
            const FVector Axle(-Forward.Y,Forward.X,0.);
            auto Outward=[&](const FTransform& Component)
            {
                return Root.InverseTransformVectorNoScale(Component.GetScaledAxis(EAxis::Y)).GetSafeNormal()*Side;
            };
            const FVector WheelAxis=Outward(Wheel),BrakeAxis=Outward(Caliper);
            const FVector WheelUp=Root.InverseTransformVectorNoScale(Wheel.GetUnitAxis(EAxis::Z));
            const FVector BrakeUp=Root.InverseTransformVectorNoScale(Caliper.GetUnitAxis(EAxis::Z))*(I<2 ? 1. : -1.);
            Spin[I]=Degrees*std::atan2(WheelUp.Dot(Forward),WheelUp.Z);
            Steer[I]=Degrees*std::atan2(-WheelAxis.X,WheelAxis.Y);
            Brake[I]=Degrees*std::atan2(BrakeUp.Dot(Forward),BrakeUp.Z);
            const FVector Centre=Root.InverseTransformPosition(Wheel.GetLocation());
            const FVector Mount=Root.InverseTransformPosition(Caliper.GetLocation());
            const FVector Up=Forward*std::sin(Phase)+FVector::UpVector*std::cos(Phase);
            const bool Aligned=WheelAxis.Equals(Axle,.0001) && BrakeAxis.Equals(Axle,.0001) &&
                WheelUp.Equals(Up,.0001) && BrakeUp.Equals(FVector::UpVector,.0001);
            // Only the road spring can displace a hub, up to 15 cm vertically.
            const bool Seated=FVector::Dist2D(Centre,Hubs[I])<.01 && FMath::Abs(Centre.Z-Hubs[I].Z)<15.01 &&
                FMath::Abs(Hubs[I].Z-100.*Radius)<.01 && BrakeOffset>0. &&
                Mount.Equals(Centre+Axle*(Side*BrakeOffset),.01);
            if(!Aligned || !Seated || Wheels[I]->GetStaticMesh()!=Library.Cars[FleetBodyCount+Bot.model].Get() ||
               Calipers[I]->GetStaticMesh()!=Library.Cars[CaliperKit].Get() ||
               (Frame==24 && (Spin[I]<90. || (I<2 && Steer[I]<10.))))
            {
                OK=false;
                UE_LOG(LogTemp,Error,TEXT("RivWay WheelAudit FAIL | model=%d frame=%d hub=%d spin=%.3f steer=%.3f brake=%.3f axes=%d seated=%d"),
                    Bot.model,Frame,I,Spin[I],Steer[I],Brake[I],int(Aligned),int(Seated));
            }
        }
        if(Frame==24 && (!Glass || !Yoke->IsVisible() ||
             (Exterior ? Exterior : Shell)->GetMaterialIndex(TEXT("Coach"))==INDEX_NONE))
        {
            UE_LOG(LogTemp,Error,TEXT("RivWay WheelAudit FAIL | model=%d missing glass, trim or steering wheel"),Bot.model);
            OK=false;
        }
        if(OK && Frame==24)
            UE_LOG(LogTemp,Display,TEXT("RivWay WheelAudit PASS | model=%d frame=%d spin=%.2f,%.2f,%.2f,%.2f steer=%.2f,%.2f,%.2f,%.2f brake=%.2f,%.2f,%.2f,%.2f"),
                Bot.model,Frame,Spin[0],Spin[1],Spin[2],Spin[3],Steer[0],Steer[1],Steer[2],Steer[3],
                Brake[0],Brake[1],Brake[2],Brake[3]);
    }
    void Pose(const RivWay::Car& State,const FTransform& Position,double Clock,bool Sirens,bool Boost=false,
              bool Inside=true,bool Airborne=false,bool Cockpit=false,double RPM=0.)
    {
        Actor->SetActorTransform(Position);
        // Keep wheel contact patches on the road as the sprung body rolls.
        if(Studio || Airborne || Wrecked || LastPoseTime<0. || Clock<LastPoseTime || Clock-LastPoseTime>.45)
            Suspension={};
        const double Pitch=Studio || Airborne || Wrecked ? 0. :
            Suspension.Step(State.longitudinalG,LastPoseTime<0. ? 0. : FMath::Clamp(Clock-LastPoseTime,0.,.10));
        LastPoseTime=Clock;
        const double Roll=FMath::Clamp(-State.lateralG*1.63,-1.29,1.29);
        const FVector Up=Position.GetUnitAxis(EAxis::Z);
        if(!Studio && AxleIndex>=0 && Library.Tyres)
            Library.Tyres->RearAxle(AxleIndex,Position,Hubs[2],Hubs[3]);
        double Load=0.;
        const double Twist=Degrees*State.steer*11.8;
        Yoke->SetRelativeRotation(FRotator(-16.39,0,Twist));
        if(!Studio && Inside) PoseDriver(State,Clock,Twist);
        if(Driver.Head) Driver.Head->SetVisibility(!Cockpit);
        if(Cockpit || Needles[0]) Instruments(Cockpit,RPM,State.speed);
        // Keep the road readable from inside even at maximum external tint.
        const int Film=Wrecked ? FMath::RoundToInt(Library.Tint+(100.-Library.Tint)*Burn.charred) :
            Cockpit ? Library.Tint/3 : Library.Tint;
        if(Glass && (Film!=Tint || DriverView!=Cockpit))
        {
            DriverView=Cockpit;
            Tint=Film;
            Glass->SetScalarParameterValue(TEXT("WindowTint"),Tint*.01f);
            Glass->SetScalarParameterValue(TEXT("DriverView"),Cockpit ? 1.f : 0.f);
        }
        for(int I=0;I<4;++I)
        {
            const double Rotation=Degrees*State.WheelAngle(I);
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
            if(Wrecked)
            {
                BrokenWheel(I,Hub,Rotation,Position,State.mainRoad);
                continue;
            }
            // Keep rim and brake circular. Feed the road normal into the
            // rotating rubber material so only the footprint flattens.
            const double Flat=(State.flatMask&(1<<I)) && !Studio ?
                RivWay::Smooth((10.-State.flatTime)/.16)*RivWay::Smooth(State.flatTime/.42) : 0.;
            const double Sag=Hubs[I].Z*(4.2/34.)*Flat;
            Hub.Z-=Sag;
            Load-=Sag*.25;
            Knuckles[I]->SetRelativeLocationAndRotation(Hub,FRotator(0.,Yaw,90.));
            // On the left, rotate the whole rim by a half turn to keep
            // lettering readable. Both rims still roll in world +X.
            Wheels[I]->SetRelativeRotation(I%2 ? FRotator(0.,Rotation,-90.) : FRotator(0.,Rotation+180.,90.));
            const auto Down=Wheels[I]->GetComponentQuat().UnrotateVector(-Up)*Flat;
            Wheels[I]->SetCustomPrimitiveDataVector3(0,Down);
            const FRotator Knuckle(I<2 ? 0. : 180.,Yaw,0.);
            const FVector Offset=Knuckle.RotateVector(FVector(0,(I%2 ? 1 : -1)*BrakeOffset,0));
            Calipers[I]->SetRelativeLocationAndRotation(Hub+Offset,Knuckle);
            if(I<2 && Clamps[I])
                Clamps[I]->SetRelativeLocationAndRotation(Hub,FRotator(0.,Yaw+(I ? 0. : 180.),0.));
        }
        const double Drop=Wrecked ? Burn.sag : 0.;
        Shell->SetRelativeLocationAndRotation(FVector(0,0,Load-5.1*Drop),
            FRotator(Pitch+(LooseHub<2 ? -.78 : .78)*Drop,0,Roll+(LooseHub%2 ? 1.21 : -1.21)*Drop));
        const bool Stop=State.longitudinalG<-.35;
        if(Stop!=Braking)
        {
            Braking=Stop;
            if(BodyFinish) BodyFinish->SetScalarParameterValue(TEXT("Brake"),Stop ? 1.f : 0.f);
            Rear->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.55f,Stop ? 4.8f : LightGuides ? 2.15f : .77f,float(Studio)));
        }
        if(Police && !Wrecked)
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
        if(!Studio && AxleIndex>=0 && !Wrecked && !Clamps[0] && Library.Tyres)
            Library.Tyres->Exhaust(AxleIndex,Shell->GetComponentTransform(),Ports,State,Clock,Boost && !Airborne);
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
    const bool Legacy=FParse::Param(FCommandLine::Get(),TEXT("RivWayLegacyMarkers")) &&
                      FParse::Param(FCommandLine::Get(),TEXT("RivWayMeter"));
    if(!Legacy) Layer=IRivMarkerLayer::Create(Player.GetWorld());
    const FString Root=TEXT("/Game/Models/Vehicles/Fleet/");
    const FString Cut=TEXT("/Game/Models/Vehicles/Donors/");
    bOriginalBodies=FParse::Param(FCommandLine::Get(),TEXT("RivWayDonors")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("RivWayCoachwork"));
    TArray<FString> Names;
    TArray<FString> WheelNames;
    for(int I=0;I<FleetBodyCount;++I)
    {
        const FString Name=I<RivWay::CarCount ? FString(ANSI_TO_TCHAR(RivWay::Fleet[I].mesh)) : FString(ANSI_TO_TCHAR(RivWay::CivilFleet[I-RivWay::CarCount].mesh));
        // Body, garage image and (where applicable) bespoke wheel are one
        // installation. Shared wheels retain their original axle and brake rig.
        const FString PackName=Name+TEXT("AM");
        const bool MatchedWheel=Name==TEXT("Revuelto");
        const bool Installed=FPackageName::DoesPackageExist(Root+TEXT("SM_")+PackName) &&
            (!MatchedWheel || FPackageName::DoesPackageExist(Root+TEXT("SM_Wheel")+PackName)) &&
            (I>=RivWay::CarCount || FPackageName::DoesPackageExist(Root+TEXT("T_")+PackName));
        const FString RaceName=Installed ? PackName : Name;
        WheelNames.Add(TEXT("Wheel")+(MatchedWheel ? RaceName : Name));
        if(Installed) UE_LOG(LogTemp,Display,TEXT("RivWay %s AM | full cabin and independent wheels"),*Name);
        Names.Add(RaceName);
        Donors.Emplace(LoadObject<UStaticMesh>(nullptr,*(Cut+TEXT("SM_Donor")+Name)));
        if(I<RivWay::CarCount)
        {
            Thumbs.Emplace(LoadObject<UTexture2D>(nullptr,*(Root+TEXT("T_")+RaceName)));
            DonorThumbs.Emplace(LoadObject<UTexture2D>(nullptr,*(Cut+TEXT("T_Preview")+Name)));
        }
    }
    Names.Append(WheelNames);
    for(const TCHAR* Name:{TEXT("Caliper"),TEXT("Yoke"),TEXT("Steering"),TEXT("Patrol"),TEXT("NudgeBar"),
            TEXT("Pilot"),TEXT("Commuter"),TEXT("RaceLid"),TEXT("Cap"),TEXT("UpperArm"),TEXT("Forearm"),TEXT("Glove"),
            TEXT("Pointer"),TEXT("ParkingBoot")})
        Names.Add(Name);
    for(const FString& Name:Names)
        Cars.Emplace(LoadObject<UStaticMesh>(nullptr,*(Root+TEXT("SM_")+Name)));
    TerrainMap.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_IslandAtlas")));
    CabinGlass.Reset(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_CabinGlass")));
    Finish.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Enamel"))));
    DentedEnamel.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_DentedEnamel"))));
    FlatTyre.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_TyreFlat"))));
    DentedCoach.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_DentedCoach"))));
    DentedGlass.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_DentedCabinGlass"))));
    DentedDonor.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_DentedDonor"))));
    BayFocus.Reset(LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_BayFocus"))));
    Box.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    auto* W=Player.GetWorld();
    Rubber=Rig(W);
    for(int I=0;I<RivWay::Trap::Count;++I)
    {
        if(RivWay::Trap::Cruiser(I))
        {
            BlockCars[I/7]=MakeShared<FRivMesh>(*this,-1);
            continue;
        }
        const bool Flying=RivWay::Trap::Aircraft(I);
        const TCHAR* Name=Flying ? TEXT("Sparrow") : RivWay::Trap::Barrier(I) ? TEXT("RoadGate") : TEXT("SpikeMat");
        auto* Shape=LoadObject<UStaticMesh>(nullptr,*(Root+TEXT("SM_")+Name));
        auto* Node=DispatchParts[I]=Part(Rubber,Shape);
        if(Flying)
        {
            auto& Flight=Flights[I/7];
            Flight.Rotor=Part(Rubber,LoadObject<UStaticMesh>(nullptr,*(Root+TEXT("SM_Rotor"))),Node,FVector(0,0,125.58));
            Flight.Tail=Part(Rubber,LoadObject<UStaticMesh>(nullptr,*(Root+TEXT("SM_TailFan"))),Node,FVector(-588.68,-11.25,40.84));
        }
        else Node->SetBoundsScale(1.22f);
        Node->SetVisibility(false,true);
    }
    Tyres=MakeShared<FTyreEffects>();
    if(!Tyres->Create(Rubber,LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_TyreFX"))),
                     LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Tread"))))) Tyres.Reset();
    Showroom.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/World/Studio/SM_Showroom.SM_Showroom")));
    CommandPost.Reset(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/World/Studio/SM_CommandPost.SM_CommandPost")));
    Hangar=Rig(W);
    Hangar->SetActorLocation(StudioOrigin);
    auto* Workshop=LoadObject<UMaterialInterface>(nullptr,*(Root+TEXT("M_Workshop")));
    Walls=UMaterialInstanceDynamic::Create(Workshop,Hangar);
    if(!ensure(Ready())) return;
    // Precache alternate material pipelines on the vehicle vertex factory
    // while loading. Otherwise the first dent can hide an entire body until
    // the driver has compiled its new shaders.
    if(FleetHasRenderData())
    {
        auto* Primer=Part(Rubber,Donors[0].Get());
        Primer->SetVisibility(false);
        Primer->SetMaterialByName(TEXT("Donor"),DentedDonor.Get());
        Primer->SetMaterialByName(TEXT("Coach"),DentedCoach.Get());
        Primer->SetMaterialByName(TEXT("Glazing"),DentedGlass.Get());
        Primer->SetMaterialByName(TEXT("Liner"),DentedEnamel.Get());
        static_cast<UPrimitiveComponent*>(Primer)->PrecachePSOs();
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay body sets | direct=%d coachwork=%d previews=%d usingDirect=%d"),
           Donors.Num(),FleetBodyCount,DonorThumbs.Num(),int(bOriginalBodies));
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
    Post.SceneFringeIntensity=0.f;
    Post.bOverride_MotionBlurAmount=true;
    Post.MotionBlurAmount=0.f;
    for(int I=0;I<RivWay::BotCount+2;++I)
        Models.Add(MakeShared<FRivMesh>(*this,I==0 ? 0 : I==RivWay::BotCount+1 ? 1 : I+1));
}
bool FFleetView::Headlamps(int Index,FVector& Left,FVector& Right,FQuat& Rotation) const
{
    return Models.IsValidIndex(Index) && Models[Index]->Headlamps(Left,Right,Rotation);
}

void FFleetView::ResetTrails() { if(Tyres) Tyres->Clear(true); }
FString FFleetView::TrailSummary() const { return Tyres ? Tyres->Summary() : TEXT("missing"); }
bool FFleetView::Skidding() const { return Tyres && Tyres->HasTracks(); }
bool FFleetView::Ready() const
{
    if(!Tyres || !TerrainMap || !Finish || !Box || !Showroom || !CommandPost || !Walls || Cars.Num()!=KitCount || Thumbs.Num()!=RivWay::CarCount) return false;
    for(const auto& Mesh:Cars) if(!Mesh) return false;
    for(const auto& Image:Thumbs) if(!Image) return false;
    if(Donors.Num()!=FleetBodyCount || DonorThumbs.Num()!=RivWay::CarCount) return false;
    for(const auto& Image:DonorThumbs) if(!Image) return false;
    if(!CabinGlass || !BayFocus || !FlatTyre || !DentedEnamel || !DentedCoach || !DentedGlass || !DentedDonor) return false;
    const bool CheckLevels=FleetHasRenderData();
    for(int Index:{PilotKit,CommuterKit})
        for(const TCHAR* Joint:{TEXT("Neck"),TEXT("ShoulderL"),TEXT("ShoulderR")})
            if(!Cars[Index]->FindSocket(FName(Joint))) return false;
    for(int I=0;I<FleetBodyCount;++I)
    {
        const auto* Model=Cars[I].Get();
        const auto* Cut=Donors[I].Get();
        if(!Cut || !Cut->FindSocket(TEXT("Plate")) ||
           (CheckLevels && Cut->GetNumLODs()!=4)) return false;
        for(const TCHAR* Slot:{TEXT("Donor"),TEXT("Glazing"),TEXT("Coach"),TEXT("Liner")})
        {
            const int32 Index=Cut->GetMaterialIndex(FName(Slot));
            if(Index==INDEX_NONE || !Cut->GetMaterial(Index)) return false;
        }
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
    Layer.Reset();
    if(Captions) Captions->Close();
    Captions.Reset();
    for(auto& Mesh:Models) Mesh->Destroy();
    Models.Reset();
    for(auto& Guest:Guests) Guest.Value->Destroy();
    Guests.Reset();
    for(auto& Unit:BlockCars) if(Unit) { Unit->Destroy(); Unit.Reset(); }
    if(IsValid(Hangar)) Hangar->Destroy();
    for(auto* Marker:Gate) if(IsValid(Marker)) Marker->Destroy();
    for(const auto& Start:Entrances)
    {
        if(IsValid(Start->Board)) Start->Board->SetSlateWidget(nullptr);
        if(IsValid(Start->Actor)) Start->Actor->Destroy();
    }
    Entrances.Reset();
    for(int I=0;I<2;++I)
    {
        Gate[I]=nullptr; Beam[I]=nullptr; BeamLight[I]=nullptr; Legend[I]=nullptr;
        LastGate[I]=LastLanguage[I]=-1;
    }
    Tyres.Reset();
    if(IsValid(Rubber)) Rubber->Destroy();
    Rubber=nullptr;
    if(IsValid(Camera)) Camera->Destroy();
    Cars.Reset();
    Donors.Reset();
    DonorThumbs.Reset();
    Thumbs.Reset();
    Hangar=nullptr;
    WorkshopSet=MobileSet=nullptr;
    for(auto& Light:WorkshopLights) Light=nullptr;
    BayFocus.Reset();
    DentedEnamel.Reset();
    FlatTyre.Reset();
    DentedCoach.Reset();
    DentedGlass.Reset();
    DentedDonor.Reset();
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
    const auto& S=Game.Run;
    const auto* Host=Game.Solo && !S.groupSize && Player.Lobby ? Player.Lobby->Other() : nullptr;
    const auto Transform=Host ? RoadTransform(*Host) : Player.GetActorTransform();
    RivWay::CameraRig::ArrivalFrame Pack;
    bool Arriving=false;
    for(const auto& B:S.bots)
    {
        if(!S.Arriving(B) || (S.grid>0 && !B.competitor)) continue;
        Arriving=true;
        const FVector Local=Transform.InverseTransformPosition(RoadTransform(B.body).GetLocation()+FVector(0,0,80));
        Pack.Add({Local.X,Local.Y},Local.Z);
    }
    // The approach path must not switch mid-shot if contact releases
    // the final scripted entrant into ordinary traffic.
    if(S.countdown>S.IntroDuration-.45) bArrivalPack=false;
    bArrivalPack|=Arriving;
    const auto View=RivWay::CameraRig::Introduction(S.countdown,bArrivalPack,Pack.Target(),Pack.Height());
    FVector Eye=Transform.TransformPosition(FVector(View.eye.x,View.eye.y,View.height));
    const double Ground=RivWay::Pavement::Height({Eye.X*.01,Eye.Y*.01},Host ? Host->mainRoad : Player.State.mainRoad);
    Eye.Z=FMath::Max(Eye.Z,100.*Ground+44.);
    const FRotator Lens(View.pitch,View.yaw,View.roll);
    const double CockpitMix=Game.CameraMode==3 && !Game.bLookBack ? RivWay::Smooth((.82-S.countdown)/.82) : 0.;
    const auto Forward=Player.GetActorQuat()*FRotator(-2.98,0.,0.).Quaternion();
    if(CockpitMix>0.) Eye=FMath::Lerp(Eye,Models[0]->DriverEye(),CockpitMix);
    Camera->SetActorLocationAndRotation(Eye,FQuat::Slerp(Transform.TransformRotation(Lens.Quaternion()),Forward,CockpitMix));
    Camera->GetCameraComponent()->SetFieldOfView(float(FMath::Lerp(View.fov,92.,CockpitMix)));
    Camera->GetCameraComponent()->PostProcessBlendWeight=0;
    auto* PC=Player.GetWorld()->GetFirstPlayerController();
    if(!PC) return;
    // Blend to the live boom (including collision sweep, pace and FOV)
    // before control returns. Do not restart or cancel it on the next tick.
    if(S.countdown>.82 || (Game.CameraMode==3 && !Game.bLookBack))
    {
        bArrivalBlend=false;
        if(!bArrivalEntry && PC->GetViewTarget()!=Camera)
        {
            // The live chase boom can be pointing into a bend at entry.
            // Follow its moving pose until the pan has taken over.
            PC->SetViewTargetWithBlend(Camera,.52f,VTBlend_Cubic,0.f,false);
        }
        bArrivalEntry=true;
    }
    else if(!bArrivalBlend)
    {
        bArrivalBlend=true;
        PC->SetViewTargetWithBlend(&Player,float(S.countdown*.92),VTBlend_Cubic,0.f,false);
    }
}
FTransform FFleetView::Accident(APadCar& Player,const FRivGame& Game)
{
    const auto& Shot=Game.Run.crash;
    const auto Source=Player.GetActorTransform();
    // Translation and yaw come from simulation. Roll about the centre of
    // mass and leave enough ground clearance for the flank on touchdown.
    const double HalfHeight=RivWay::Fleet[Game.Model()].roof*50.;
    const FVector Pivot(0,0,HalfHeight);
    const FRotator Tilt(Shot.pitch*Degrees,0,Shot.roll*Degrees);
    const FVector Centre=Pivot+FVector(0,0,100.*Shot.lift);
    const FTransform Body(Tilt.Quaternion()*Source.GetRotation(),
        Source.GetLocation()+Centre-Tilt.RotateVector(Source.GetRotation().RotateVector(Pivot)));

    const FVector AimPoint=Source.GetLocation()+Centre;
    const auto View=RivWay::CameraRig::ClearVerge(RivWay::CameraRig::Track(Shot,Player.State.heading),
        {AimPoint.X*.01,AimPoint.Y*.01},Player.State.mainRoad,AimPoint.Z*.01);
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
    // Surface-specific fragments and hot trails share the tyre draw call.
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
    const bool Prepare=NativeMarkers() && Game.OnRoad() && S.phase==RivWay::Phase::Intro &&
        S.countdown<S.IntroDuration-1. && !S.RacePolice() && S.Mission().gates>0;
    const RivWay::Point Driver{Player.State.x,Player.State.y};
    for(int I=0;I<2;++I)
    {
        const auto& Mark=I ? Game.CourseMarkers.departing : Game.CourseMarkers.current;
        const double Range=Mark.Visible() ? (Mark.lane.Centre()-Driver).length() : 1100.;
        const double Alpha=Mark.Strength(Range);
        const bool Warm=Prepare && I==0;
        if(!PC || !PC->PlayerCameraManager || (Alpha<.005 && !Warm))
        {
            if(Gate[I] && !Gate[I]->IsHidden()) Gate[I]->SetActorHiddenInGame(true);
            continue;
        }
        if(!Gate[I])
        {
            Gate[I]=Rig(Player.GetWorld());
            Beam[I]=Part(Gate[I],Box.Get());
            BeamLight[I]=UMaterialInstanceDynamic::Create(Finish.Get(),Gate[I]);
            BeamLight[I]->SetVectorParameterValue(TEXT("Color"),FLinearColor::White);
            Beam[I]->SetMaterial(0,BeamLight[I]);
            Beam[I]->SetCastShadow(false);
            Legend[I]=WorldPanel(Gate[I],FVector2D(1280,128),NativeMarkers());
        }
        const bool Last=Warm ? S.Mission().gates==1 : Mark.last;
        if(LastGate[I]!=int(Last) || LastLanguage[I]!=S.profile.settings.language)
        {
            LastGate[I]=int(Last);
            LastLanguage[I]=S.profile.settings.language;
            const FString Title=Last ? RIV_TEXT("ФІНІШ") : RIV_TEXT("КОНТРОЛЬНА ТОЧКА");
            Legend[I]->SetSlateWidget(Layer ? Lettering(Title,77) : WorldLabel(Title,74,4));
            Legend[I]->RequestRenderUpdate();
        }
        if(Gate[I]->IsHidden()!=Warm) Gate[I]->SetActorHiddenInGame(Warm);
        if(Warm) continue;
        GateAlpha[I]=float(Alpha);
        bGateCovered[I]=Mark.Covered();
        const auto P=Mark.lane.Centre();
        const FVector Base=FVector(P.x,P.y,RivWay::Pavement::Height(P,Mark.lane.Road().main())+.04)*100.;
        const double Height=Mark.Height()*(.64+.36*Alpha);
        const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
        const double Depth=FVector::Distance(Base,Eye)*.01;
        const double Size=RivWay::CameraRig::LegendSize(Depth,bGateCovered[I],Last);
        const double Width=(.116+.002*Depth)*Alpha;
        const FVector Centre=Base+FVector(0,0,100.*(Height+Size*.59));
        Gate[I]->SetActorLocation(Base);
        Legend[I]->SetWorldLocationAndRotation(Centre,(Eye-Centre).Rotation());
        Legend[I]->SetRelativeScale3D(FVector(Size*100./128.));
        Beam[I]->SetRelativeLocation(FVector(0,0,Height*50.));
        Beam[I]->SetRelativeScale3D(FVector(Width,Width,Height));
        BeamLight[I]->SetVectorParameterValue(TEXT("Finish"),FLinearColor(.1f,float(2.3*Alpha),0.f));
    }
}

void FFleetView::EventEntrances(APadCar& Player,FRivGame& Game)
{
    const auto& S=Game.Run;
    auto* PC=Player.GetWorld()->GetFirstPlayerController();
    int Used=0;
    if(Game.OnRoad() && !Game.Solo && S.StartMarkAlpha()>.001 && !S.crash.Active() &&
       (Game.FinishTime<=0 || std::abs(Player.State.speed)<12.) &&
       S.health>0 && PC && PC->PlayerCameraManager)
    {
        const RivWay::Point Here{Player.State.x,Player.State.y};
        const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
        for(int I=0;I<RivWay::EventCount;++I)
        {
            const auto& Event=RivWay::Events[I];
            if(Event.kind==RivWay::Event::Cruise || !Event.Available(S.profile.police)) continue;
            const auto& Lane=RivWay::StartLine(I);
            if((Lane.Centre()-Here).length()>185. ||
               (Lane.Road().main()!=Player.State.mainRoad && RivWay::DeckRise(Here)>4)) continue;
            if(Entrances.Num()==Used)
                Entrances.Add(MakeShared<FRivEventGate>(Player.GetWorld(),Finish.Get(),NativeMarkers()));
            Entrances[Used++]->Show(Game,I,Lane,Eye,Player.State);
        }
    }
    for(int I=Used;I<Entrances.Num();++I)
        if(!Entrances[I]->Actor->IsHidden()) Entrances[I]->Actor->SetActorHiddenInGame(true);
}

void FFleetView::Update(APadCar& Player,FRivGame& Game,double Dt)
{
    if(!Camera) return;
    const auto& S=Game.Run;
    if(S.phase!=RivWay::Phase::Intro) bArrivalPack=bArrivalBlend=bArrivalEntry=false;
    CheckFraming(Player,Game);
    Tint=S.profile.settings.tint;
    const int Detail=Game.Picture().distance;
    const int OtherDetail=RivWay::Graphics::TrafficDetail(Detail,Game.bOptimizeRendering);
    const auto Cabin=RivWay::Graphics::Select(OtherDetail);
    const auto Distances=RivWay::Graphics::Select(Detail);
    const bool Room=Game.InGarage();
    for(int I=0;I<RivWay::Trap::Count;++I)
    {
        const auto& Device=S.traps[I];
        const bool Visible=!Room && Device.remaining>0.;
        if(RivWay::Trap::Cruiser(I))
        {
            auto& Unit=*BlockCars[I/7];
            if(!Visible || Device.level==RivWay::Trap::Crewed) { Unit.Hide(); continue; }
            auto Car=Device.Parked();
            const bool Wreck=Device.armour<=0.;
            RivWay::Setup Look;
            Look.paint=RivWay::Fleet[RivWay::Trap::ParkedModel].paint;
            Unit.Apply(Player.GetWorld(),RivWay::Trap::ParkedModel,Look,true,false,OtherDetail,0,false,Wreck);
            Unit.Wreck(Wreck ? 0. : -1.,(Device.pos-RivWay::Point{Player.State.x,Player.State.y}).length());
            if(Device.armour<240.) Car.Dent(Car.Direction().normal(),1.-Device.armour/240.);
            Unit.BodyWear(Car,Device.armour/240.,S.clock);
            Unit.Pose(Car,RoadTransform(Car),S.clock,!Wreck,false,false);
            continue;
        }
        auto* Node=DispatchParts[I];
        const bool New=Visible && !Node->IsVisible();
        if(Visible!=Node->IsVisible()) Node->SetVisibility(Visible,true);
        if(!Visible) continue;
        const auto P=Device.pos;
        if(!RivWay::Trap::Aircraft(I))
        {
            RivWay::Car Ground;
            Ground.x=P.x; Ground.y=P.y; Ground.mainRoad=Device.main;
            Ground.heading=Device.Axis().heading()+(Device.spikes ? 0. : Device.yaw);
            auto Pose=RoadTransform(Ground);
            Pose.SetScale3D(FVector(1.,Device.width,1.));
            double Height=Device.lift;
            if(Device.spikes)
            {
                const double Fall=RivWay::Limit(Device.Age()/.75,0.,1.);
                if(Device.airdrop) Height+=14.3*(1.-Fall*Fall);
                else Height+=.36*(1.-RivWay::Smooth(Device.Age()/.28));
                Node->SetCustomPrimitiveDataFloat(0,float(1.-Device.Extension()));
                Node->SetCustomPrimitiveDataFloat(1,float(1.-RivWay::Smooth((Device.remaining-.93)/.25)));
                Node->SetCustomPrimitiveDataFloat(2,float(1.-RivWay::Smooth(Device.remaining/.33)));
            }
            else if(Device.loose)
            {
                Pose.ConcatenateRotation(FRotator(88.*Device.Fallen()+FMath::Clamp(Device.spin*Device.lift*8.,-140.,140.),0.,0.).Quaternion());
                Height+=.19*Device.Fallen();
            }
            Pose.AddToTranslation(FVector(0.,0.,100.*Height));
            if(!New && Device.loose && Game.Solo)
                Pose.Blend(Node->GetComponentTransform(),Pose,float(RivWay::Limit(Dt*32.,0.,1.)));
            Node->SetWorldTransform(Pose);
            continue;
        }
        auto& Flight=Flights[I/7];
        const double Heading=FMath::RadiansToDegrees(Device.yaw);
        Flight.Yaw=New ? Heading : Flight.Yaw+FMath::FindDeltaAngleDegrees(Flight.Yaw,Heading)*FMath::Clamp(Dt*5.,0.,1.);
        const double Altitude=RivWay::Pavement::Height(P,Device.main)+16.+Device.lift+.58*std::sin(S.clock*1.6);
        Flight.Height=New ? Altitude : FMath::Max(Altitude-3.,FMath::FInterpTo(Flight.Height,Altitude,Dt,3.));
        FVector Location=FVector(P.x,P.y,Flight.Height)*100.;
        if(!New && Game.Solo) Location=FMath::VInterpTo(Node->GetComponentLocation(),Location,Dt,29.);
        Node->SetWorldLocationAndRotation(Location,
            FRotator(Device.departing?6.:-4.,Flight.Yaw,FMath::Clamp(FMath::FindDeltaAngleDegrees(Flight.Yaw,Heading)*.4,-21.,21.)));
        const double Range=(Location-Player.GetActorLocation()).Size()*.01;
        const double Reveal=RivWay::Smooth((620.-Range)/230.)*RivWay::Smooth((255.-Device.lift)/95.);
        Node->SetWorldScale3D(FVector(FMath::Max(.0001,Reveal)));
        Flight.Rotor->SetRelativeRotation(FRotator(0.,S.clock*2360.,0.));
        Flight.Tail->SetRelativeRotation(FRotator(S.clock*9210.,0.,0.));
    }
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
        Lens->PostProcessSettings.SceneFringeIntensity=0.f;
        const auto Tone=Police ? FLinearColor(.31f,.56f,.99f) : FLinearColor(1,.625f,.31f);
        Walls->SetVectorParameterValue(TEXT("Tone"),Tone);
    }
    auto* World=Player.GetWorld();
    const bool Emergency=S.suspects || S.RacePolice() || S.Kind()==RivWay::Event::Response || S.pursuit;
    const bool Impact=!Room && S.crash.Active();
    const bool Busted=Game.Page==ERivPage::Results && S.result.busted && S.health>0;
    const bool CabinReview=Game.Gallery.StartsWith(TEXT("Cabins"));
    const bool Cockpit=CabinReview || (!Room && !Busted && !Impact && Game.CameraMode==3 && !Game.bLookBack &&
        S.phase!=RivWay::Phase::Intro && Game.Gallery.IsEmpty());
    const double Time=Room ? Game.Clock : S.clock;
    Models[0]->Apply(World,Game.Model(),Game.Look(),Police,Room,Detail,0,Cockpit,false,!Room && Busted);
    const FTransform Body=Room ? FTransform(StudioOrigin) : Impact ? Accident(Player,Game) : Player.GetActorTransform();
    Models[0]->BodyWear(Player.State,Room ? 1. : S.health/S.profile.Specs().armour,Time);
    Models[0]->Pose(Room ? RivWay::Car{} : Player.State,Body,
                    Time,!Room && (Emergency || Game.bLights),!Room && S.boosting,!Busted,S.crash.Sliding(),Cockpit,
                    CabinReview ? 4250. : Game.Dials.rpm);
    if(Game.UsesShotCamera())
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
    else if(!Impact && S.phase==RivWay::Phase::Intro) Introduction(Player,Game);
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
        const auto& Shake=Player.Vibration;
        const auto Aim=Body.TransformVectorNoScale(FRotator(Shake.pitch*.72,Shake.yaw*.72,0).RotateVector(FVector(1000,0,-52)));
        FrameScene(Player,Eye,Eye+Aim,92.);
        Camera->GetCameraComponent()->PostProcessBlendWeight=0;
    }
    else if(auto* PC=World->GetFirstPlayerController(); !Impact && PC && PC->GetViewTarget()==Camera)
        PC->SetViewTarget(&Player);
    const auto* Other=Player.Lobby ? Player.Lobby->Other() : nullptr;
    const auto& Viewer=Game.Solo && !S.groupSize && S.phase==RivWay::Phase::Intro && Other ? *Other : Player.State;
    const RivWay::Point Me{Viewer.x,Viewer.y};
    const auto HostSetup=Game.Solo && Other ? Player.Lobby->Style().Look() : S.profile.Current();
    for(int I=0;I<RivWay::BotCount;++I)
    {
        const auto& B=S.bots[I];
        auto& Graphic=*Models[I+1];
        const double Distance=(Me-B.Pos()).length();
        if(Room || S.Concealed(B) || (!B.active && !B.Retained()) || !Distances.InRange(Distance,510.)) { Graphic.Hide(); continue; }
        RivWay::Setup Look;
        Look.paint=B.paint;
        if(B.role==RivWay::Role::Racer) Look.rims=B.model%4;
        const bool Wreck=B.Wreck();
        Graphic.Apply(World,B.model,Look,B.Cop(),false,OtherDetail,I+1,false,Wreck,B.Impounded());
        Graphic.Wreck(Wreck ? B.FireLeft() : -1.,Distance);
        const double Armour=B.model<RivWay::CarCount ? B.TunedSpecs(HostSetup).armour : B.Specs(S.profile).armour;
        Graphic.BodyWear(B.body,B.health/Armour,Time);
        Graphic.Pose(B.body,RoadTransform(B.body),Time+.19*I,B.active && (B.Responding() || S.Guarding(B) || (B.Cop() && Emergency)),B.active && B.boosting,
                     B.active && Cabin.InRange(Distance,51.));
        if(I==0 && Game.ReplayFrame>0 && Game.Gallery.StartsWith(TEXT("WheelAudit")))
            Graphic.AuditWheels(B,FMath::RoundToInt(S.clock*60.));
    }
    auto& Peer=*Models.Last();
    if(!Room && Other)
    {
        const auto& Friend=Player.Lobby->Style();
        Peer.Apply(World,Friend.model,Friend.Look(),Police,false,OtherDetail,RivWay::BotCount+1);
        Peer.BodyWear(*Other,Player.Lobby->FriendCondition(),Time);
        const auto Air=Player.Lobby->FriendBody();
        const auto Source=RoadTransform(*Other);
        const FVector Pivot(0,0,RivWay::Fleet[Friend.model].roof*50.);
        const FRotator Tilt(Air.pitch*Degrees,0,Air.roll*Degrees);
        const FTransform Pose(Tilt.Quaternion()*Source.GetRotation(),
            Source.GetLocation()+Pivot+FVector(0,0,100.*Air.lift)-Tilt.RotateVector(Source.GetRotation().RotateVector(Pivot)));
        Peer.Pose(*Other,Pose,Time,Emergency || Player.Lobby->FriendLights(),Player.Lobby->FriendBoost(),true,Air.lift>.02);
    }
    else Peer.Hide();
    TSet<uint64> VisibleGuests;
    if(!Room && Player.Lobby) for(const auto& D:Player.Lobby->Drivers())
    {
        const double Range=std::hypot(Me.x-D.Car.x,Me.y-D.Car.y);
        if(!Distances.InRange(Range,510.)) continue;
        VisibleGuests.Add(D.Id);
        auto& Vehicle=Guests.FindOrAdd(D.Id);
        if(!Vehicle) Vehicle=MakeShared<FRivMesh>(*this,1);
        RivWay::Setup Look;
        Look.paint=D.Paint; Look.rims=D.Rims; Look.stripe=D.Stripe;
        FCStringAnsi::Strncpy(Look.plate.data(),TCHAR_TO_ANSI(*D.Plate),int(Look.plate.size()));
        Vehicle->Apply(World,D.Model,Look,RivWay::InGarage(true,D.Model),false,OtherDetail);
        Vehicle->BodyWear(D.Car,D.Condition,Time);
        Vehicle->Pose(D.Car,RoadTransform(D.Car),Time,D.Lights,D.Boost,Cabin.InRange(Range,51.));
    }
    for(auto It=Guests.CreateIterator();It;++It) if(!VisibleGuests.Contains(It.Key()))
    {
        It.Value()->Destroy(); It.RemoveCurrent();
    }
    Checkpoint(Player,Game);
    EventEntrances(Player,Game);
    DrawMarkers(Player,Game);
    if(Tyres)
    {
        Tyres->Update(S,Player.State,Other,Other ? Player.Lobby->Style().model : 0,
                      Game.bWorldPaused ? 0 : Dt,!Room,BrakePressure,Game.RoadRain,Game.WorldLight,
                      Other ? Player.Lobby->Style().paint : 0,Game.FallingRain,Game.StandingWater);
        Models[0]->Grime(*Tyres,0,Game.WorldLight);
        Peer.Grime(*Tyres,1,Game.WorldLight);
        for(int I=0;I<RivWay::BotCount;++I) Models[I+1]->Grime(*Tyres,I+2,Game.WorldLight);
    }
    BrakePressure=-1.;
}
