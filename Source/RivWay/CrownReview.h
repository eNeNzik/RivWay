#pragma once
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "PadGameMode.h"
#include "Scenery.h"

// Offscreen gallery only. Project four specimens against an unobstructed
// sky, with the same materials, Nanite selection and LOD scale as the play
// world. A moving pass catches foliage that vanishes between individual
// stills. Do not add the specimens to the island or to saved maps.
namespace RivCrownReview
{
constexpr int Samples=9;
constexpr int Width=4;
constexpr int Species=int(RivWay::Prefab::Palm)-int(RivWay::Prefab::Fir)+1;
static_assert(Species%Width==0);
constexpr int Views=Samples*(Species/Width);
constexpr double Pitch=22.;

inline FVector Origin(int Row)
{
    return FVector(2400.,-2820.+1760.*Row,2640.)*100.;
}

inline bool Plant(UWorld* World)
{
    using namespace RivWay;
    const FName Trial(TEXT("RivCrownReview"));
    for(TActorIterator<ARivPad> It(World);It;++It)
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> Sources(*It);
        for(auto* Set:Sources) if(Set->ComponentHasTag(Trial)) return true;
        for(int N=0;N<Species;++N)
        {
            const FName Key(ANSI_TO_TCHAR(Prefabs[int(Prefab::Fir)+N].name));
            auto* const* Found=Sources.FindByPredicate([&](const auto* Set) {
                return Set->ComponentHasTag(Key) && Set->IsVisible() && Set->GetStaticMesh();
            });
            if(!Found) return false;
            auto* Model=*Found;
            auto* Group=NewObject<UHierarchicalInstancedStaticMeshComponent>(*It,NAME_None,RF_Transient);
            Group->ComponentTags.Add(Trial);
            Group->SetupAttachment(It->GetRootComponent());
            Group->SetMobility(EComponentMobility::Static);
            Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Group->SetCanEverAffectNavigation(false);
            Group->SetHiddenInSceneCapture(true);
            Group->InstancingRandomSeed=8723+N*117;
            Group->SetForceDisableNanite(Model->IsForceDisableNanite());
            Group->SetStaticMesh(Model->GetStaticMesh());
            Group->SetLODDistanceScale(Model->GetLODDistanceScale());
            Group->SetEvaluateWorldPositionOffset(Model->bEvaluateWorldPositionOffset);
            Group->SetWorldPositionOffsetDisableDistance(Model->GetWorldPositionOffsetDisableDistance());
            Group->SetBoundsScale(1.054f);
            for(int Mat=0;Mat<Model->GetNumMaterials();++Mat) Group->SetMaterial(Mat,Model->GetMaterial(Mat));
            const FVector Base=Origin(N/Width)+FVector(0.,(N%Width-1.5)*Pitch*100.,0.);
            Group->AddInstance(FTransform(FRotator(0.,17.+N*101.,0.),Base),true);
            Group->RegisterComponent();
        }
        return true;
    }
    return false;
}

inline void Lens(int Step,int Frame,int Hold,bool Moving,FVector& Eye,FVector& Aim,double& Fov)
{
    constexpr double Range[]={68.,85.,110.,150.,198.,255.,343.,480.,720.};
    static_assert(std::size(Range)==Samples);
    const int Sample=Step%Samples;
    const int Row=Step/Samples;
    const double D=Moving && Sample+1<Samples ?
        FMath::Lerp(Range[Sample],Range[Sample+1],double(Frame)/Hold) : Range[Sample];
    Aim=Origin(Row)+FVector(0.,0.,Row==1 ? 1480. : 1060.);
    Eye=Aim-FVector(100.*D,0.,302.);
    Fov=71.;
}
}
