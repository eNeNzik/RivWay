#include "PadGameMode.h"
#include "Graphics.h"
#include "RivPlantedLand.h"
#include "RivSurfaceTile.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "RenderUtils.h"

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

void ARivPad::SetGraphics(int Level)
{
    if(!RivWay::Graphics::Valid(Level)) Level=RivWay::Graphics::Low;
    if(!DisplayGroups) DisplayGroups=MakeShared<FRivDisplayGroups>(*this);
    if(DisplayGroups->Level==Level) return;
    const auto Mode=RivWay::Graphics::Select(Level);
    // At four times the visibility distance the number of tree crowns
    // can grow sixteenfold. Use the original geometry for these views
    // and allow Nanite to discard subpixel triangles on the GPU.
    const bool Virtual=Level>=RivWay::Graphics::High && UseNanite(GMaxRHIShaderPlatform);
    DisplayGroups->Level=Level;
    DisplayGroups->Land.Set(*this,Level,WindScale);
    DisplayGroups->IncludeStands();
    // Per-component data shares one shader and one material across all
    // instances. Include the road and terrain sections and new plant beds.
    const float Bias=RivWay::Graphics::FarMipBias(Level);
    TInlineComponentArray<UMeshComponent*> Sections(this);
    for(auto* Tile:Sections)
        if(Tile->IsA<URivSurfaceTile>() || Tile->IsA<UInstancedStaticMeshComponent>())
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
        const bool Full=Virtual && Mesh && Mesh->HasValidNaniteData();
        if(Group->IsForceDisableNanite()==Full) Group->SetForceDisableNanite(!Full);
        // Virtualized meshes use the unreduced source, without any of the
        // conventional LOD swaps. Older feature levels keep the authored
        // raster chain at an extended range as a compatibility path.
        const float Factor=!Mode.source ? float(Mode.factor) : Full ? 1.f : 4.f;
        Group->SetLODDistanceScale(Factor);
        Group->SetCullDistances(Mode.Visible(Item.Begin),Mode.Visible(Item.End));
        if(Item.Wind>0) Group->SetWorldPositionOffsetDisableDistance(Mode.Visible(Item.Wind));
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
