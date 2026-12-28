#pragma once

#include "CoreMinimal.h"

class ARivPad;
class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;

// The surface survey and the plants have identical lifetime. Keep them
// outside the normal prefab LOD groups so a distance limit cannot turn
// off the vertex displacement that attaches the roots to the soil.
struct FRivPlantedLand
{
    TArray<TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Groups;

    TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Stands;

    void Set(class ARivPad& Pad,int Level,float WindStrength);
private:
    void Build(ARivPad& Pad,float WindStrength,bool Source);
};
