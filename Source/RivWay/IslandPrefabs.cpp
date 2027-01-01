#include "PadGameMode.h"
#include "Scenery.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/RectLightComponent.h"

#include "RivSceneryGroup.h"

using RivScenery::SocketTransform;

UInstancedStaticMeshComponent* RivScenery::Place(ARivPad& Pad,RivWay::Prefab Model,const TArray<FTransform>& Batch)
{
    using namespace RivWay;
    const int32 I=int(Model);
    const auto& Info=Prefabs[I];
    const FName Key(ANSI_TO_TCHAR(Info.name));
    UStaticMesh* Mesh=Pad.PrefabOverrides.FindRef(Key);
    if(!Mesh)
    {
        const FString Path=FString::Printf(TEXT("/Game/World/%hs/SM_%hs.SM_%hs"),Info.group,Info.name,Info.name);
        Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
    }
    if(!Mesh)
    {
        UE_LOG(LogTemp,Error,TEXT("RivWay missing prefab %s"),*Key.ToString());
        return nullptr;
    }
    const bool Driver=Model>=Prefab::CivicHatch && Model<=Prefab::CivicSaloon;
    const bool Moves=Driver || Model==Prefab::CivicSpiral ||
                     Model==Prefab::WindBlade || Model==Prefab::PumpRotor || Model==Prefab::TunnelRotor ||
                     Model==Prefab::BeaconLens || Harbour::Floats(Model);
    UInstancedStaticMeshComponent* Group=Moves ?
        NewObject<UInstancedStaticMeshComponent>(&Pad) :
        NewObject<UHierarchicalInstancedStaticMeshComponent>(&Pad);
    Group->CreationMethod=EComponentCreationMethod::UserConstructionScript;
    Group->ComponentTags.Add(Key);
    Group->SetupAttachment(Pad.GetRootComponent());
    if(Harbour::Floats(Model)) Group->ComponentTags.Add(TEXT("Floating"));
    if(Driver) Group->ComponentTags.Add(TEXT("LocalTraffic"));
    if(Model>=Prefab::Granite && Model<=Prefab::Sandstone)
        Group->ComponentTags.Add(TEXT("StoneScatter"));
    if((Model>=Prefab::SlateCut && Model<=Prefab::BasaltCut) ||
       (Model>=Prefab::Schist && Model<=Prefab::LavaRock))
        Group->ComponentTags.Add(TEXT("CliffDetail"));
    // Cut lettering and inset colours are separate, millimetre-thin
    // surfaces. Their coverage matters even when a sign is only 20 px.
    if((Model>=Prefab::SignStop && Model<=Prefab::GantryWest) ||
       (Model>=Prefab::Limit50 && Model<=Prefab::GuideTown) ||
       Model==Prefab::Precinct || Model==Prefab::Fuel)
        Group->ComponentTags.Add(TEXT("CutSign"));
    Group->SetMobility(Moves ? EComponentMobility::Movable : EComponentMobility::Static);
    Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Group->SetGenerateOverlapEvents(false);
    Group->SetCanEverAffectNavigation(false);
    Group->InstancingRandomSeed=int32((uint32(Pad.ScenerySeed)+uint32(I)*131071u)|1u);
    Group->SetForceDisableNanite(true);
    Group->SetStaticMesh(Mesh);
    if((Model>=Prefab::Fir && Model<=Prefab::Fireweed) || Model==Prefab::WindCone ||
       (Model>=Prefab::JoshuaTree && Model<=Prefab::Ocotillo) || Model==Prefab::GrapeTrellis)
    {
        Group->ComponentTags.Add(TEXT("IslandBreeze"));
        Group->SetEvaluateWorldPositionOffset(true);
        Group->SetWorldPositionOffsetDisableDistance(Model==Prefab::WindCone ? 51800 : 43500);
        Group->SetBoundsScale(Model<Prefab::BentGrass ? 1.054f : 1.136f);
    }
    else if((Model>=Prefab::Granite && Model<=Prefab::MossPatch) || Model==Prefab::Workshop)
        Group->SetEvaluateWorldPositionOffset(false);
    Group->SetCullDistances(Info.range*85,Info.range*100);
    Group->SetCastShadow(Info.shadow);
    Group->AddInstances(Batch,false,false,false);
    Pad.RegisterCrowns(I,Batch);
    Group->RegisterComponent();
    return Group;
}

void RivScenery::FBreeze::Bind(UInstancedStaticMeshComponent* Group,float WindScale)
{
    if(!Group->ComponentHasTag(TEXT("IslandBreeze"))) return;
    Group->SetEvaluateWorldPositionOffset(WindScale>0.f);
    if(WindScale<=0.f) return;
    for(int Slot=0;Slot<Group->GetNumMaterials();++Slot)
    {
        auto* Parent=Group->GetMaterial(Slot);
        if(!Parent) continue;
        auto*& Motion=WindMaterials.FindOrAdd(Parent);
        if(!Motion)
        {
            Motion=UMaterialInstanceDynamic::Create(Parent,Group->GetOwner());
            Motion->SetScalarParameterValue(TEXT("WindStrength"),WindScale);
            if(auto* Pad=Cast<ARivPad>(Group->GetOwner())) Pad->BindFoliageWind(Motion);
        }
        Group->SetMaterial(Slot,Motion);
    }
}

struct FRivCityMovement
{
    struct Batch
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Group;
        TArray<FTransform> Previous,Current;
        TArray<TPair<int,int>> Drivers;
    };
    TArray<Batch> Groups;
    int32 Count=0;

    // Match the surviving initial transforms. Parked cars, overrides and
    // additional parked vehicles from the level editor stay in their bays.
    void Bind(UInstancedStaticMeshComponent* Group)
    {
        using namespace RivWay;
        auto& B=Groups.AddDefaulted_GetRef();
        B.Group=Group;
        const auto& Drivers=Civic::LocalTraffic().cars;
        B.Current.SetNum(Group->GetInstanceCount());
        for(int N=0;N<B.Current.Num();++N)
        {
            Group->GetInstanceTransform(N,B.Current[N]);
            for(int I=0;I<int(Drivers.size());++I)
            {
                const auto Start=Drivers[I].At(0.);
                if(!Group->ComponentHasTag(FName(ANSI_TO_TCHAR(Prefabs[int(Start.model)].name)))) continue;
                if(!B.Current[N].GetLocation().Equals(SocketTransform(Start).GetLocation(),.32)) continue;
                B.Drivers.Emplace(N,I);
                ++Count;
                break;
            }
        }
        Group->SetHasPerInstancePrevTransforms(true);
        B.Previous=B.Current;
    }
    void Update(double Time)
    {
        const auto& Routes=RivWay::Civic::LocalTraffic().cars;
        for(auto& B:Groups)
        {
            auto* Group=B.Group.Get();
            if(!Group || Group->GetInstanceCount()!=B.Current.Num() || B.Drivers.IsEmpty()) continue;
            for(const auto& D:B.Drivers) B.Current[D.Key]=SocketTransform(Routes[D.Value].At(Time));
            Group->BatchUpdateInstancesTransforms(0,B.Current,B.Previous,false,true,false);
            Swap(B.Current,B.Previous);
        }
    }
};

// Water motion affects only floating craft. Shore piles and rigging on
// the pier keep their transforms. The phase is continuous across models.
struct FSeaSwell
{
    struct Batch
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Parts;
        TArray<FTransform> Anchor,Current,Previous;
        double Response=1.;
    };
    TArray<Batch> Groups;
    void Add(UInstancedStaticMeshComponent* Group)
    {
        Batch& B=Groups.AddDefaulted_GetRef();
        B.Parts=Group;
        B.Anchor.SetNum(Group->GetInstanceCount());
        for(int I=0;I<B.Anchor.Num();++I) Group->GetInstanceTransform(I,B.Anchor[I]);
        if(Group->ComponentHasTag(TEXT("Freighter"))) B.Response=.108;
        if(Group->ComponentHasTag(TEXT("Skiff"))) B.Response=1.16;
        if(Group->ComponentHasTag(TEXT("ChannelBuoy"))) B.Response=1.89;
        B.Current=B.Previous=B.Anchor;
        Group->SetHasPerInstancePrevTransforms(true);
    }
    void Update(double Time,double Strength)
    {
        for(auto& B:Groups)
        {
            auto* Group=B.Parts.Get();
            if(!Group || B.Anchor.Num()!=Group->GetInstanceCount()) continue;
            for(int I=0;I<B.Anchor.Num();++I)
            {
                const auto& Zero=B.Anchor[I];
                const auto P=Zero.GetLocation();
                const double A=Time*1.837+P.X*.00117+P.Y*.00051;
                const double C=Time*2.486-P.Y*.00182+P.X*.00039;
                const double Swell=Strength*B.Response*(P.Z<0. ? 1. : .51);
                const double Lift=(std::sin(A)*5.3+std::sin(C)*2.061)*Swell;
                const FRotator Rock(Swell*std::cos(A)*.691,0.,Swell*std::cos(C)*1.619);
                auto& Pose=B.Current[I];
                Pose.SetLocation(P+FVector(0,0,Lift));
                // Heel around the keel even when a berth faces due north.
                Pose.SetRotation(Zero.GetRotation()*Rock.Quaternion());
            }
            Group->BatchUpdateInstancesTransforms(0,B.Current,B.Previous,false,true,false);
            Swap(B.Current,B.Previous);
        }
    }
};

// The machines have different axes and motors. Each instance rotates
// locally around its own surveyed socket, even on a sloped or banked road.
struct FRivShaftSet
{
    enum class Motor { Wind,Jet,Optic,Spiral };
    TWeakObjectPtr<UInstancedStaticMeshComponent> Parts;
    TArray<FTransform> Hubs,Current,Previous;
    void Bind(UInstancedStaticMeshComponent* Group)
    {
        Parts=Group;
        Hubs.SetNum(Group->GetInstanceCount());
        for(int I=0;I<Hubs.Num();++I) Group->GetInstanceTransform(I,Hubs[I]);
        Current=Previous=Hubs;
        Group->SetHasPerInstancePrevTransforms(true);
    }
    void Spin(double Time,double Strength,Motor Drive)
    {
        auto* Group=Parts.Get();
        if(!Group || Group->GetInstanceCount()!=Hubs.Num() || Strength<=0.) return;
        for(int I=0;I<Hubs.Num();++I)
        {
            const double Key=I*2.399963;
            double Angle;
            FVector Axis;
            switch(Drive)
            {
                case Motor::Spiral:
                    Angle=Time*(UE_DOUBLE_PI/15.)+.071*std::sin(Time*.141);
                    Axis=FVector::UpVector;
                    break;
                case Motor::Jet:
                    Angle=Time*(12.24+.37*std::cos(Key))*(I%2 ? -1. : 1.)+Key;
                    Axis=FVector::ForwardVector;
                    break;
                case Motor::Optic:
                    // Two opposing beams. One flash per six seconds.
                    Angle=Time*(UE_DOUBLE_PI/6.)+Key;
                    Axis=FVector::UpVector;
                    break;
                default:
                    Angle=Time*(.817+.084*std::cos(Key))*.92*std::sqrt(Strength)+Key+.192*std::sin(Time*.329+Key);
                    Axis=FVector::RightVector;
                    break;
            }
            const FQuat Twist(Axis,Angle);
            Current[I].SetRotation(Hubs[I].GetRotation()*Twist);
        }
        Group->BatchUpdateInstancesTransforms(0,Current,Previous,false,true,false);
        Swap(Current,Previous);
    }
};

void ARivPad::BuildScenery()
{
    using namespace RivWay;
    DisplayGroups.Reset();
    TArray<TArray<FTransform>> Instances;
    Instances.SetNum(int(Prefab::Count));
    int32 Count=0,Missing=0,Groups=0;
    AssembleIsland(LayoutSettings{uint32(ScenerySeed),FMath::Clamp(PlantDensity,0.f,2.f)},[&](const Placement& P)
    {
        const auto Pose=SocketTransform(P);
        // Clearings only remove dressing. Road protection stays paired
        // with the physical road graph, just like garages and pumps.
        const bool Safety=(P.model>=Prefab::WBeam && P.model<=Prefab::SlateWall) ||
                          P.model==Prefab::CrashDrum || P.model==Prefab::WorkStrip || P.model==Prefab::HazardStrip;
        const bool Structure=P.model>=Prefab::CutStone && P.model<=Prefab::WindBrace;
        if(P.model>Prefab::Fuel && P.model!=Prefab::CommandGlass && !Structure && !Safety)
        {
            const FVector Anchor=FVector(P.anchor.x,P.anchor.y,P.base)*100;
            for(const auto& Box:Clearings)
                if(Box.IsInsideOrOn(Anchor) || Box.IsInsideOrOn(Pose.GetLocation())) return;
        }
        Instances[int(P.model)].Add(Pose);
    });
    for(int32 I=0;I<Instances.Num();++I)
    {
        const auto& Info=Prefabs[I];
        const FName Key(ANSI_TO_TCHAR(Info.name));
        auto& Batch=Instances[I];
        for(const auto& Extra:ExtraPrefabs)
            if(Extra.Prefab==Key) Batch.Add(Extra.Transform);
        if(!Batch.Num()) continue;
        const auto Model=Prefab(I);
        if(!RivScenery::Place(*this,Model,Batch))
        {
            ++Missing;
            continue;
        }
        if(Model==Prefab::Workshop || Model==Prefab::Fuel)
        {
            // One short-range source for the entire canopy and one under
            // the porch sconce. No shadow pass or fog injection per lamp.
            const bool Barn=Model==Prefab::Workshop;
            for(const auto& Site:Batch)
            {
                auto* Light=NewObject<URectLightComponent>(this);
                Light->CreationMethod=EComponentCreationMethod::UserConstructionScript;
                Light->SetupAttachment(GetRootComponent());
                Light->SetMobility(EComponentMobility::Movable);
                const FVector Origin=Barn ? FVector(0.,550.,442.) : FVector(0.,0.,494.);
                Light->SetRelativeLocation(Site.TransformPosition(Origin));
                const FRotator Facing=Barn ? FRotator(-58.,90.,0.) : FRotator(-90.,90.,0.);
                Light->SetRelativeRotation(Site.TransformRotation(Facing.Quaternion()));
                Light->SetLightColor(Barn ? FLinearColor(1.f,.416f,.138f) : FLinearColor(.906f,1.f,.898f));
                Light->SetIntensityUnits(ELightUnits::Candelas);
                Light->SetIntensity(Barn ? 4.25f : 71.f);
                Light->SetSourceWidth(Barn ? 38.f : 1467.f);
                Light->SetSourceHeight(Barn ? 28.f : 573.f);
                Light->SetAttenuationRadius(Barn ? 443.f : 979.f);
                Light->SetCastShadows(false);
                Light->SetVolumetricScatteringIntensity(0.f);
                Light->SetMaxDrawDistance(Barn ? 22200.f : 31000.f);
                Light->SetMaxDistanceFadeRange(Barn ? 6900.f : 10100.f);
                Light->RegisterComponent();
            }
        }
        if(Model==Prefab::TunnelRib || Model==Prefab::TunnelWideRib)
        {
            for(int J=0;J<Batch.Num();J+=2)
            {
                const auto& Tunnel=Batch[J];
                auto* Lamp=NewObject<URectLightComponent>(this);
                Lamp->CreationMethod=EComponentCreationMethod::UserConstructionScript;
                Lamp->SetupAttachment(GetRootComponent());
                Lamp->SetMobility(EComponentMobility::Movable);
                Lamp->SetRelativeLocation(Tunnel.TransformPosition(FVector(0,0,739)));
                Lamp->SetRelativeRotation(FRotator(-90.,Tunnel.Rotator().Yaw,0.));
                Lamp->SetLightColor(FLinearColor(1.f,.736f,.439f));
                Lamp->SetIntensityUnits(ELightUnits::Candelas);
                Lamp->SetIntensity(171.f);
                Lamp->SetSourceWidth(960.f);
                Lamp->SetSourceHeight(719.f);
                Lamp->SetAttenuationRadius(2050.f);
                Lamp->SetVolumetricScatteringIntensity(.127f);
                Lamp->SetMaxDrawDistance(17000.f);
                Lamp->SetMaxDistanceFadeRange(4700.f);
                Lamp->SetCastShadows(false);
                Lamp->RegisterComponent();
            }
        }
        Count+=Batch.Num();
        ++Groups;
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay prefabs | groups=%d placements=%d missing=%d"),Groups,Count,Missing);
}

void ARivPad::BindFoliageWind(UMaterialInstanceDynamic* Material)
{
    if(Material) WindMaterials.AddUnique(Material);
}

void ARivPad::BindWind()
{
    Moorings=MakeShared<FSeaSwell>();
    WindRotors=MakeShared<FRivShaftSet>();
    FarmRotors=MakeShared<FRivShaftSet>();
    JetFans=MakeShared<FRivShaftSet>();
    Beacons=MakeShared<FRivShaftSet>();
    Rotunda=MakeShared<FRivShaftSet>();
    Commuters=MakeShared<FRivCityMovement>();
    const bool StopFans=FParse::Param(FCommandLine::Get(),TEXT("RivWayStillFans"));
    WindTime=RotorTime=0.;
    WindScale=FParse::Param(FCommandLine::Get(),TEXT("RivWayNoWind")) ? 0.f :
        FMath::Clamp(WindStrength,0.f,1.65f);
    RivScenery::FBreeze Breeze;
    TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(this);
    for(auto* Group:Groups)
    {
        if(Group->ComponentHasTag(TEXT("Floating")) && Group->GetInstanceCount()>0)
            Moorings->Add(Group);
        if(Group->ComponentHasTag(TEXT("WindBlade")) && Group->GetInstanceCount()>0)
            WindRotors->Bind(Group);
        if(Group->ComponentHasTag(TEXT("PumpRotor")) && Group->GetInstanceCount()>0)
            FarmRotors->Bind(Group);
        if(!StopFans && Group->ComponentHasTag(TEXT("TunnelRotor")) && Group->GetInstanceCount()>0)
            JetFans->Bind(Group);
        if(Group->ComponentHasTag(TEXT("BeaconLens")) && Group->GetInstanceCount()>0)
            Beacons->Bind(Group);
        if(Group->ComponentHasTag(TEXT("CivicSpiral")) && Group->GetInstanceCount()>0)
            Rotunda->Bind(Group);
        if(Group->ComponentHasTag(TEXT("LocalTraffic"))) Commuters->Bind(Group);
        Breeze.Bind(Group,WindScale);
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay underpass | streets=%d commuters=%d rotunda=%d"),
        int(RivWay::Civic::District().streets.size()),Commuters->Count,Rotunda->Hubs.Num());
    UE_LOG(LogTemp,Display,TEXT("RivWay wind | rotors=%d strength=%.2f ventilation=%d lanterns=%d pumps=%d"),
        WindRotors->Hubs.Num(),WindScale,JetFans->Hubs.Num(),Beacons->Hubs.Num(),FarmRotors->Hubs.Num());
}

void ARivPad::UpdateWind()
{
    using Motor=FRivShaftSet::Motor;
    if(JetFans) JetFans->Spin(WindTime,1.,Motor::Jet);
    if(Beacons) Beacons->Spin(WindTime,1.,Motor::Optic);
    if(Rotunda) Rotunda->Spin(WindTime,1.,Motor::Spiral);
    if(Commuters) Commuters->Update(WindTime);
    if(WindScale<=0.f) return;
    if(Moorings) Moorings->Update(WindTime,WindScale);
    if(WindRotors) WindRotors->Spin(RotorTime,WindScale,Motor::Wind);
    if(FarmRotors) FarmRotors->Spin(RotorTime*1.73,WindScale,Motor::Wind);
}
