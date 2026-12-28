#include "RivHorizon.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

// HLOD visibility in 5.9 needs a static batch on the parent. A procedural
// mesh only submits dynamic batches and would overlap its own children.
// Build the static resource from the current survey, never a second map.
UStaticMeshComponent* RivHorizonMesh(AActor& Owner,UMaterialInterface* Material,
    TConstArrayView<FVector> Positions,TConstArrayView<int32> Indices,TConstArrayView<FVector> Normals,
    TConstArrayView<FVector2D> Coordinates,TConstArrayView<FColor> Tints)
{
    const FName Slot(TEXT("Land"));
    FMeshDescription Mesh;
    FStaticMeshAttributes Attributes(Mesh);
    Attributes.Register();
    Mesh.ReserveNewVertices(Positions.Num());
    Mesh.ReserveNewVertexInstances(Positions.Num());
    Mesh.ReserveNewTriangles(Indices.Num()/3);
    Mesh.ReserveNewEdges(Indices.Num()/2);
    Mesh.ReserveNewPolygons(Indices.Num()/3);
    auto Points=Attributes.GetVertexPositions();
    auto Up=Attributes.GetVertexInstanceNormals();
    auto Forward=Attributes.GetVertexInstanceTangents();
    auto Signs=Attributes.GetVertexInstanceBinormalSigns();
    auto Colour=Attributes.GetVertexInstanceColors();
    auto UV=Attributes.GetVertexInstanceUVs();
    UV.SetNumChannels(1);
    const auto Group=Mesh.CreatePolygonGroup();
    Attributes.GetPolygonGroupMaterialSlotNames()[Group]=Slot;
    for(int32 I=0;I<Positions.Num();++I)
    {
        const auto V=Mesh.CreateVertex();
        Points[V]=FVector3f(Positions[I]);
        const auto Id=Mesh.CreateVertexInstance(V);
        check(Id.GetValue()==I);
        Up[Id]=FVector3f(Normals[I]);
        Forward[Id]=FVector3f::ForwardVector;
        Signs[Id]=1.f;
        // Fast-build converts from linear back to the byte colour used
        // by the source procedural mesh, including the original AO.
        Colour[Id]=FVector4f(FLinearColor::FromSRGBColor(Tints[I]));
        UV.Set(Id,0,FVector2f(Coordinates[I]));
    }
    for(int32 I=0;I<Indices.Num();I+=3)
    {
        const FVertexInstanceID Corners[]={FVertexInstanceID(Indices[I]),FVertexInstanceID(Indices[I+1]),
                                           FVertexInstanceID(Indices[I+2])};
        Mesh.CreateTriangle(Group,Corners);
    }
    UStaticMesh* Asset=NewObject<UStaticMesh>(&Owner,NAME_None,RF_Transient);
    // Fast builds in a packaged game don't run the editor UV analyser.
    // UV0 stores drainage and basin masks, not texture coordinates. Land
    // is world projected, so give the streamer its widest repeat in cm.
    auto& Land=Asset->GetStaticMaterials().Emplace_GetRef(Material,Slot);
    Land.UVChannelData.LocalUVDensities[0]=RivLandUV::Density(RivLandUV::MaxRepeatMetres);
    Land.UVChannelData.bOverrideDensities=true;
    Land.UVChannelData.bInitialized=true;
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild=true;
    Params.bCommitMeshDescription=false;
    Params.bMarkPackageDirty=false;
    if(!Asset->BuildFromMeshDescriptions({&Mesh},Params) ||
       Asset->GetStaticMaterials().Num()!=1 || !Asset->GetStaticMaterials()[0].UVChannelData.IsInitialized())
    {
        UE_LOG(LogTemp,Warning,TEXT("RivWay retaining terrain children after static parent build failed"));
        return nullptr;
    }
    auto* Parent=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
    Parent->CreationMethod=EComponentCreationMethod::UserConstructionScript;
    Parent->ComponentTags.Add(TEXT("TerrainHLOD"));
    Parent->SetupAttachment(Owner.GetRootComponent());
    Parent->SetMobility(EComponentMobility::Static);
    Parent->SetCanEverAffectNavigation(false);
    Parent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Parent->SetGenerateOverlapEvents(false);
    Parent->SetCastShadow(false);
    Parent->MinDrawDistance=470000.f;
    Parent->SetStaticMesh(Asset);
    Parent->RegisterComponent();
    return Parent;
}
