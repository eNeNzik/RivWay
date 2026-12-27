#include "PadGameMode.h"
#include "Scenery.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

void ARivPad::BuildScenery()
{
    using namespace RivWay;
    TArray<TArray<FTransform>> Instances;
    Instances.SetNum(int(Prefab::Count));
    int32 Count=0,Missing=0,Groups=0;
    AssembleIsland(LayoutSettings{uint32(ScenerySeed),FMath::Clamp(PlantDensity,0.f,2.f)},[&](const Placement& P)
    {
        const auto Pose=SocketTransform(P);
        if(P.model>Prefab::Fuel)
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
        auto* Group=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        Group->CreationMethod=EComponentCreationMethod::UserConstructionScript;
        Group->ComponentTags.Add(Key);
        Group->SetupAttachment(GetRootComponent());
        Group->SetMobility(EComponentMobility::Static);
        Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Group->SetGenerateOverlapEvents(false);
        Group->SetCanEverAffectNavigation(false);
        Group->InstancingRandomSeed=int32((uint32(ScenerySeed)+uint32(I)*131071u)|1u);
        Group->SetStaticMesh(Mesh);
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
