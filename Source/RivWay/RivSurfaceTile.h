#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "RivSurfaceTile.generated.h"

// Procedural road tiles contribute their own mesh identity to the Chaos
// cook. A default body setup alone cannot distinguish two triangle soups.
UCLASS()
class URivSurfaceTile final : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    virtual void GetStreamingRenderAssetInfo(FStreamingTextureLevelContext& Level,
                                               TArray<FStreamingRenderAssetPrimitiveInfo>& Out) const override;
    virtual void GetMeshId(FString& OutMeshId) override;
    static bool CheckRoadSurfaces(UWorld* World);
};
