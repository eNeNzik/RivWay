#include "PadGameMode.h"
#include "Graphics.h"
#include "RivPlantedLand.h"
#include "RivSurfaceTile.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "RenderUtils.h"
#include "HAL/IConsoleManager.h"

// Keep the source ranges. Scaling from the last applied values would lose
// every end distance on the first trip back from an unlimited view.
struct FRivDisplayGroups
{
    struct Entry
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Parts;
        int32 Begin=0,End=0,Wind=0;
        bool Extra=false;
        TWeakObjectPtr<UInstancedStaticMeshComponent> Shadows;
        int32 RockReach=0;

        // A low sun looks back through the entire mountain range. The
        // terrain already provides the silhouette there. Put the local
        // relief into a depth-only batch, independent of the view distance.
        void RockShadow(ARivPad& Pad,UInstancedStaticMeshComponent& Group,bool Enable)
        {
            if(!RockReach) return;
            if(!Enable)
            {
                Group.SetCastShadow(true);
                if(Shadows.IsValid()) Shadows->DestroyComponent();
                Shadows.Reset();
                return;
            }
            if(Shadows.IsValid() || !Group.GetStaticMesh() || !Group.GetInstanceCount()) return;
            TArray<FTransform> Poses;
            Poses.SetNumUninitialized(Group.GetInstanceCount());
            for(int32 I=0;I<Poses.Num();++I)
                if(!Group.GetInstanceTransform(I,Poses[I])) return;
            auto* Depth=NewObject<UInstancedStaticMeshComponent>(&Pad);
            // Use the same construction lifetime as the source rock group.
            Depth->CreationMethod=EComponentCreationMethod::UserConstructionScript;
            Depth->SetupAttachment(&Group);
            Depth->SetMobility(EComponentMobility::Static);
            Depth->SetStaticMesh(Group.GetStaticMesh());
            Depth->SetGenerateOverlapEvents(false);
            Depth->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Depth->SetCanEverAffectNavigation(false);
            Depth->SetAffectDistanceFieldLighting(false);
            Depth->SetVisibleInRayTracing(false);
            Depth->SetCastShadow(true);
            Depth->SetCastHiddenShadow(true);
            Depth->SetHiddenInGame(true);
            Depth->SetForceDisableNanite(false);
            Depth->SetEvaluateWorldPositionOffset(false);
            Depth->SetCullDistances(0,RockReach);
            Depth->InstancingRandomSeed=Group.InstancingRandomSeed;
            Depth->AddInstances(Poses,false,false,false);
            Depth->RegisterComponent();
            if(!ensure(Depth->IsRegistered() && Depth->GetInstanceCount()==Poses.Num()))
            {
                Depth->DestroyComponent();
                return;
            }
            Shadows=Depth;
            Group.SetCastShadow(false);
        }
    };
    TArray<Entry> All;
    FRivPlantedLand Land;
    int Level=-1;
    int32 Tracked=0;
    bool ShadowOverride=false;

    void ApplyShadows(bool Enable)
    {
        if(ShadowOverride==Enable) return;
        auto* Bias=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.NaniteLODBias"));
        if(!Bias) return;
        const FName Tag(TEXT("RivWayShadows"));
        // This adjusts the auxiliary cascades only. The main view keeps
        // its original triangle selection, texture scale and resolution.
        if(Enable) Bias->Set(5.1f,ECVF_SetByGameSetting,Tag);
        else Bias->Unset(ECVF_SetByGameSetting,Tag);
        ShadowOverride=Enable;
        UE_LOG(LogTemp,Display,TEXT("RivWay shadow geometry | optimized=%d bias=%.2f"),
            int(Enable),Bias->GetFloat());
    }
    ~FRivDisplayGroups()
    {
        if(ShadowOverride && IsInGameThread() && !IsEngineExitRequested()) ApplyShadows(false);
    }
    void Track(UInstancedStaticMeshComponent* Group,bool Extra)
    {
        if(!Group || !Group->GetStaticMesh() || Group->bHiddenInGame) return;
        auto& Item=All.AddDefaulted_GetRef();
        Item.Parts=Group;
        Item.Extra=Extra;
        if(Group->CastShadow && Group->GetInstanceCount()>0)
        {
            // Cover the elevated junction camera's ~855 m shadow range
            // and allow for the longer projected reach of cliff faces.
            if(Group->ComponentHasTag(TEXT("StoneScatter"))) Item.RockReach=92000;
            if(Group->ComponentHasTag(TEXT("CliffDetail"))) Item.RockReach=148000;
        }
        Group->GetCullDistances(Item.Begin,Item.End);
        Item.Wind=Group->GetWorldPositionOffsetDisableDistance();
    }
    void IncludeStands()
    {
        while(Tracked<Land.Stands.Num()) Track(Land.Stands[Tracked++].Get(),true);
    }
    explicit FRivDisplayGroups(ARivPad& Pad)
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(&Pad);
        All.Reserve(Groups.Num());
        for(auto* Group:Groups) Track(Group,false);
    }
};

void ARivPad::SetGraphics(int Level,bool Optimize)
{
    if(!RivWay::Graphics::Valid(Level)) Level=RivWay::Graphics::Low;
    if(!DisplayGroups) DisplayGroups=MakeShared<FRivDisplayGroups>(*this);
    if(DisplayGroups->Level==Level && bOptimizeRendering==Optimize) return;
    bOptimizeRendering=Optimize;
    const auto Mode=RivWay::Graphics::Select(Level);
    // At four times the visibility distance the number of tree crowns
    // can grow sixteenfold. Use the original geometry for these views
    // and allow Nanite to discard subpixel triangles on the GPU.
    const bool Virtual=Level>=RivWay::Graphics::High && UseNanite(GMaxRHIShaderPlatform);
    DisplayGroups->ApplyShadows(Virtual && Optimize);
    DisplayGroups->Level=Level;
    DisplayGroups->Land.Set(*this,Level,WindScale);
    DisplayGroups->IncludeStands();
    // Per-component data shares one shader and one material across all
    // instances. Include the road and terrain sections and new plant beds.
    const float Bias=RivWay::Graphics::FarMipBias(Level);
    TInlineComponentArray<UMeshComponent*> Sections(this);
    for(auto* Tile:Sections)
        if(Tile->IsA<URivSurfaceTile>() || Tile->IsA<UInstancedStaticMeshComponent>() ||
           Tile->ComponentHasTag(TEXT("TerrainHLOD")))
            Tile->SetCustomPrimitiveDataFloat(RivWay::Graphics::FarMipSlot,Bias);
    int32 Unlimited=0,Count=0,Sources=0,RockGroups=0,RockInstances=0;
    for(auto& Item:DisplayGroups->All)
    {
        auto* Group=Item.Parts.Get();
        if(!Group) continue;
        if(Item.Extra)
        {
            const bool Draw=RivWay::Graphics::GroundCover(Level);
            Group->SetVisibility(Draw);
            if(!Draw)
            {
                Item.RockShadow(*this,*Group,false);
                continue;
            }
        }
        const UStaticMesh* Mesh=Group->GetStaticMesh();
        // Cluster simplification can erase numerals and the white
        // backing behind the police badge. Signs retain their authored
        // glyphs at both distance levels and still share HISM batches.
        const bool Full=Virtual && Mesh && !Group->ComponentHasTag(TEXT("CutSign")) &&
                        Mesh->HasValidNaniteData();
        if(Group->IsForceDisableNanite()==Full) Group->SetForceDisableNanite(!Full);
        // Virtualized meshes use the unreduced source, without any of the
        // conventional LOD swaps. Older feature levels keep the authored
        // raster chain at an extended range as a compatibility path.
        const float Factor=!Mode.source ? float(Mode.factor) : Full ? 1.f : 4.f;
        Group->SetLODDistanceScale(Factor);
        Group->SetCullDistances(Mode.Visible(Item.Begin),Mode.Visible(Item.End));
        // Sway is mathematically zero beyond 427 m, even on Ultra.
        // Surface-conforming grass has a zero cutoff and must always
        // keep its offset path, including when there is no wind.
        if(Item.Wind>0) Group->SetWorldPositionOffsetDisableDistance(Optimize ? Item.Wind : Mode.Visible(Item.Wind));
        int32 Near=0,Far=0;
        Group->GetCullDistances(Near,Far);
        ensureAlwaysMsgf(Near==Mode.Visible(Item.Begin) && Far==Mode.Visible(Item.End) &&
            Group->GetLODDistanceScale()==Factor,TEXT("RivWay graphics ranges differ"));
        Item.RockShadow(*this,*Group,Full && Optimize);
        if(auto* Depth=Item.Shadows.Get())
        {
            ++RockGroups;
            RockInstances+=Depth->GetInstanceCount();
        }
        if(!Far) ++Unlimited;
        if(Full) ++Sources;
        ++Count;
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay rock shadows | optimized=%d groups=%d instances=%d"),
        int(Virtual && Optimize),RockGroups,RockInstances);
    UE_LOG(LogTemp,Display,TEXT("RivWay detail | level=%d distance=%d groups=%d unlimited=%d source=%d"),
        Level,Mode.source ? 0 : Mode.factor,Count,Unlimited,Sources);
}
