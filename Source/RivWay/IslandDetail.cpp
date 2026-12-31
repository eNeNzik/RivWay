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
    int32 Unlimited=0,Count=0,Sources=0;
    for(const auto& Item:DisplayGroups->All)
    {
        auto* Group=Item.Parts.Get();
        if(!Group) continue;
        if(Item.Extra)
        {
            const bool Draw=RivWay::Graphics::GroundCover(Level);
            Group->SetVisibility(Draw);
            if(!Draw) continue;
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
        if(!Far) ++Unlimited;
        if(Full) ++Sources;
        ++Count;
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay detail | level=%d distance=%d groups=%d unlimited=%d source=%d"),
        Level,Mode.source ? 0 : Mode.factor,Count,Unlimited,Sources);
}
