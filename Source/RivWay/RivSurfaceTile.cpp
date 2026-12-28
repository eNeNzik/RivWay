#include "RivSurfaceTile.h"
#include "RivHorizon.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureStreamingTypes.h"
#include "EngineUtils.h"
#include "IO/IoHash.h"
#include "PadGameMode.h"

void URivSurfaceTile::GetStreamingRenderAssetInfo(FStreamingTextureLevelContext& Level,
    TArray<FStreamingRenderAssetPrimitiveInfo>& Out) const
{
    const int32 Begin=Out.Num();
    Super::GetStreamingRenderAssetInfo(Level,Out);
    // Procedural geometry has no precomputed UV table. Its default factor
    // stretches a single tile over a whole district. Use the longest repeat
    // of each projection including the rotated layers in uplands.py.
    for(int32 I=Begin;I<Out.Num();++I)
    {
        auto& Item=Out[I];
        const UTexture2D* Texture=Cast<UTexture2D>(Item.RenderAsset.Get());
        if(!Texture || Item.TexelFactor<=0.f || Texture->IsCurrentlyVirtualTextured()) continue;
        const FString Key=Texture->GetName();
        if(!Key.StartsWith(TEXT("T_"))) continue;
        float Metres=0.f;
        if(Key.StartsWith(TEXT("T_Haven_")))
        {
            Metres=Key.Contains(TEXT("_BrokenRock_")) ? RivLandUV::MaxRepeatMetres : Key.Contains(TEXT("_Hillside_")) ? 64.f :
                Key.Contains(TEXT("_Marble_")) ? 22.f : Key.Contains(TEXT("_Clifftop_")) ? 84.f : 6.f;
        }
        else if(Key.StartsWith(TEXT("T_Loam_"))) Metres=RivLandUV::MaxRepeatMetres;
        else if(Key.StartsWith(TEXT("T_RoadWear_"))) Metres=36.f;
        else if(Key.StartsWith(TEXT("T_Aggregate_")) || Key.StartsWith(TEXT("T_Cinder_"))) Metres=32.f;
        else if(Key.StartsWith(TEXT("T_Grain_"))) Metres=5.f;
        if(Metres>0.f) Item.TexelFactor=RivLandUV::Density(Metres)*float(GetComponentTransform().GetMaximumAxisScale());
    }
}

void URivSurfaceTile::GetMeshId(FString& OutMeshId)
{
    // Large procedural components can be cooked through the editor DDC.
    // In UE 5.9 body setup IDs are derived from the *simple* shape data.
    // A collision provider must include its triangle geometry explicitly.
    // Unreal can request this key after each individual section is added.
    FIoHashBuilder Key;
    for(int32 Id=0;Id<GetNumSections();++Id)
    {
        const auto* Part=GetProcMeshSection(Id);
        if(!Part || !Part->bEnableCollision) continue;
        const int32 Header[]={Id,Part->ProcVertexBuffer.Num(),Part->ProcIndexBuffer.Num()};
        Key.Update(Header,sizeof(Header));
        for(const auto& Vertex:Part->ProcVertexBuffer)
        {
            Key.Update(&Vertex.Position,sizeof(Vertex.Position));
            Key.Update(&Vertex.UV0,sizeof(Vertex.UV0));
        }
        Key.Update(Part->ProcIndexBuffer.GetData(),Part->ProcIndexBuffer.Num()*sizeof(uint32));
    }
    OutMeshId=FString(TEXT("RivRoad_"))+LexToString(Key.Finalize());
}

bool URivSurfaceTile::CheckRoadSurfaces(UWorld* World)
{
    // Query each collider independently. A correct road can conceal a
    // misplaced copy of a neighbouring section in an ordinary world ray.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RivWayTile),true);
    int32 Tiles=0,Sections=0,Checks=0,Missing=0;
    for(TActorIterator<ARivPad> It(World);It;++It)
    {
        TInlineComponentArray<URivSurfaceTile*> Components(*It);
        for(auto* Tile:Components)
        {
            bool Active=false;
            const auto Pose=Tile->GetComponentTransform();
            for(int32 Id=0;Id<Tile->GetNumSections();++Id)
            {
                const auto* Part=Tile->GetProcMeshSection(Id);
                if(!Part || !Part->bEnableCollision || Part->ProcIndexBuffer.Num()<3) continue;
                ++Sections;
                Active=true;
                const auto& Tri=Part->ProcIndexBuffer;
                const auto& V=Part->ProcVertexBuffer;
                const int32 Count=Tri.Num()/3;
                const int32 Stride=FMath::Max(1,Count/17);
                for(int32 I=Stride/2;I<Count;I+=Stride)
                {
                    const auto A=Pose.TransformPosition(V[Tri[I*3]].Position);
                    const auto B=Pose.TransformPosition(V[Tri[I*3+1]].Position);
                    const auto C=Pose.TransformPosition(V[Tri[I*3+2]].Position);
                    const FVector Normal=(C-A)^(B-A);
                    if(Normal.Size()<FMath::Max3((A-B).Size(),(B-C).Size(),(C-A).Size())*2.) continue;
                    const FVector Centre=(A+B+C)/3.;
                    const FVector Cast=Normal.GetSafeNormal()*1.;
                    FHitResult Result;
                    ++Checks;
                    if(!Tile->LineTraceComponent(Result,Centre+Cast,Centre-Cast,Query))
                    {
                        if(++Missing<=4) UE_LOG(LogTemp,Warning,TEXT("Missing road triangle %s section=%d face=%d at %s"),
                            *Tile->GetName(),Id,I,*Centre.ToString());
                    }
                }
            }
            if(Active) ++Tiles;
        }
    }
    const bool Pass=Tiles>0 && Checks>0 && !Missing;
    UE_LOG(LogTemp,Display,TEXT("RivWay surface cook %s | tiles=%d sections=%d checks=%d missing=%d"),
        Pass ? TEXT("PASS") : TEXT("FAIL"),Tiles,Sections,Checks,Missing);
    return Pass;
}
