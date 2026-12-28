#include "PadGameMode.h"
#include "Scenery.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/RectLightComponent.h"

namespace
{
FTransform SocketTransform(const RivWay::Placement& P)
{
    const RivWay::Point F{std::cos(P.heading),std::sin(P.heading)};
    const auto Rot=FRotationMatrix::MakeFromXZ(FVector(F.x,F.y,P.grade.dot(F)),FVector(-P.grade.x,-P.grade.y,1));
    return FTransform(Rot.ToQuat(),FVector(P.position.x,P.position.y,P.height)*100,FVector(P.sx,P.sy,P.sz));
}
}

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
                Pose.SetRotation(Rock.Quaternion()*Zero.GetRotation());
            }
            Group->BatchUpdateInstancesTransforms(0,B.Current,B.Previous,false,true,false);
            Swap(B.Current,B.Previous);
        }
    }
};

void ARivPad::BuildScenery()
{
    using namespace RivWay;
    TArray<TArray<FTransform>> Instances;
    Instances.SetNum(int(Prefab::Count));
    int32 Count=0,Missing=0,Groups=0;
    AssembleIsland(LayoutSettings{uint32(ScenerySeed),FMath::Clamp(PlantDensity,0.f,2.f)},[&](const Placement& P)
    {
        const auto Pose=SocketTransform(P);
        // Clearings only remove dressing. Road protection stays paired
        // with the physical road graph, just like garages and pumps.
        const bool Safety=(P.model>=Prefab::WBeam && P.model<=Prefab::SlateWall) || P.model==Prefab::CrashDrum;
        if(P.model>Prefab::Fuel && !Safety)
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
        UStaticMesh* Mesh=PrefabOverrides.FindRef(Key);
        if(!Mesh)
        {
            const FString Path=FString::Printf(TEXT("/Game/World/%hs/SM_%hs.SM_%hs"),Info.group,Info.name,Info.name);
            Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        }
        if(!Mesh)
        {
            UE_LOG(LogTemp,Error,TEXT("RivWay missing prefab %s"),*Key.ToString());
            ++Missing;
            continue;
        }
        const auto Model=Prefab(I);
        const bool Moves=Model==Prefab::WindBlade || Harbour::Floats(Model);
        UInstancedStaticMeshComponent* Group=Moves ?
            NewObject<UInstancedStaticMeshComponent>(this) :
            NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        Group->CreationMethod=EComponentCreationMethod::UserConstructionScript;
        Group->ComponentTags.Add(Key);
        Group->SetupAttachment(GetRootComponent());
        if(Harbour::Floats(Model)) Group->ComponentTags.Add(TEXT("Floating"));
        Group->SetMobility(Moves ? EComponentMobility::Movable : EComponentMobility::Static);
        Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Group->SetGenerateOverlapEvents(false);
        Group->SetCanEverAffectNavigation(false);
        Group->InstancingRandomSeed=int32((uint32(ScenerySeed)+uint32(I)*131071u)|1u);
        Group->SetStaticMesh(Mesh);
        if((Model>=Prefab::Fir && Model<=Prefab::Fireweed) || Model==Prefab::WindCone)
        {
            Group->ComponentTags.Add(TEXT("IslandBreeze"));
            Group->SetEvaluateWorldPositionOffset(true);
            Group->SetWorldPositionOffsetDisableDistance(Model==Prefab::WindCone ? 51800 : 43500);
            Group->SetBoundsScale(Model<Prefab::BentGrass ? 1.054f : 1.136f);
        }
        else if(Model>=Prefab::Granite && Model<=Prefab::MossPatch)
            Group->SetEvaluateWorldPositionOffset(false);
        Group->SetCullDistances(Info.range*85,Info.range*100);
        Group->SetCastShadow(Info.shadow);
        Group->AddInstances(Batch,false,false,false);
        Group->RegisterComponent();
        if(I==int(Prefab::TunnelRib))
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

void ARivPad::BindWind()
{
    Moorings=MakeShared<FSeaSwell>();
    RotorHubs.Reset();
    Blades=nullptr;
    WindTime=0.;
    WindScale=FParse::Param(FCommandLine::Get(),TEXT("RivWayNoWind")) ? 0.f :
        FMath::Clamp(WindStrength,0.f,1.65f);
    TMap<UMaterialInterface*,UMaterialInstanceDynamic*> WindMaterials;
    TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(this);
    for(auto* Group:Groups)
    {
        if(Group->ComponentHasTag(TEXT("Floating")) && Group->GetInstanceCount()>0)
            Moorings->Add(Group);
        if(Group->ComponentHasTag(TEXT("WindBlade")) && Group->GetInstanceCount()>0)
        {
            Blades=Group;
            RotorHubs.SetNum(Group->GetInstanceCount());
            for(int32 I=0;I<RotorHubs.Num();++I) Group->GetInstanceTransform(I,RotorHubs[I]);
            RotorCurrent=RotorPrevious=RotorHubs;
            Group->SetHasPerInstancePrevTransforms(true);
        }
        if(!Group->ComponentHasTag(TEXT("IslandBreeze"))) continue;
        Group->SetEvaluateWorldPositionOffset(WindScale>0.f);
        if(WindScale<=0.f || WindScale==1.f) continue;
        for(int Slot=0;Slot<Group->GetNumMaterials();++Slot)
        {
            auto* Parent=Group->GetMaterial(Slot);
            if(!Parent) continue;
            auto*& Motion=WindMaterials.FindOrAdd(Parent);
            if(!Motion)
            {
                Motion=UMaterialInstanceDynamic::Create(Parent,this);
                Motion->SetScalarParameterValue(TEXT("WindStrength"),WindScale);
            }
            Group->SetMaterial(Slot,Motion);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay wind | rotors=%d strength=%.2f"),RotorHubs.Num(),WindScale);
}

void ARivPad::UpdateWind(float DeltaSeconds)
{
    if(WindScale<=0.f) return;
    WindTime+=DeltaSeconds;
    if(Moorings) Moorings->Update(WindTime,WindScale);
    auto* Group=Blades.Get();
    if(!Group || Group->GetInstanceCount()!=RotorHubs.Num()) return;
    // Each shaft is fixed. Rotate the blades around its local Y axis with a
    // different start phase per tower. Send both frames for motion vectors.
    for(int32 I=0;I<RotorHubs.Num();++I)
    {
        const auto& Hub=RotorHubs[I];
        const double Key=I*2.399963;
        const double Rate=(.817+.084*std::cos(Key))*.92*std::sqrt(double(WindScale));
        const double Angle=WindTime*Rate+Key+.192*std::sin(WindTime*.329+Key);
        RotorCurrent[I].SetRotation(Hub.GetRotation()*FQuat(FVector::RightVector,Angle));
    }
    Group->BatchUpdateInstancesTransforms(0,RotorCurrent,RotorPrevious,false,true,false);
    Swap(RotorCurrent,RotorPrevious);
}
