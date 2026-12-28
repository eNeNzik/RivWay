#pragma once
#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMeshComponent;

// The far representation has no gameplay, physics or independent
// coordinate system. One vertex per retained sample, one opaque section.
UStaticMeshComponent* RivHorizonMesh(AActor& Owner,UMaterialInterface* Material,
    TConstArrayView<FVector> Positions,TConstArrayView<int32> Indices,TConstArrayView<FVector> Normals,
    TConstArrayView<FVector2D> Coordinates,TConstArrayView<FColor> Tints);
