#pragma once
#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMeshComponent;

namespace RivLandUV
{
    // Longest projection in uplands.py (BrokenRock, 91.79 m).
    constexpr float MaxRepeatMetres=92.f;
    // Streaming uses cm per texture repeat. Keep the same oblique-view
    // margin on the procedural patches and the static horizon.
    constexpr float Density(float Metres) { return Metres*100.f*1.65f; }
}

// The far representation has no gameplay, physics or independent
// coordinate system. One vertex per retained sample, one opaque section.
UStaticMeshComponent* RivHorizonMesh(AActor& Owner,UMaterialInterface* Material,
    TConstArrayView<FVector> Positions,TConstArrayView<int32> Indices,TConstArrayView<FVector> Normals,
    TConstArrayView<FVector2D> Coordinates,TConstArrayView<FColor> Tints);
