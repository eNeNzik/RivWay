#pragma once
#include "CoreMinimal.h"
#include "SceneryKit.h"

class ARivPad;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

// Share transforms, visibility, mesh overrides and wind binding between
// the permanent groups and the extra stands on High and Ultra.
namespace RivScenery
{
inline FTransform SocketTransform(const RivWay::Placement& P)
{
    const RivWay::Point F{std::cos(P.heading),std::sin(P.heading)};
    const auto Rot=FRotationMatrix::MakeFromXZ(FVector(F.x,F.y,P.grade.dot(F)),FVector(-P.grade.x,-P.grade.y,1));
    return FTransform(Rot.ToQuat(),FVector(P.position.x,P.position.y,P.height)*100,FVector(P.sx,P.sy,P.sz));
}

UInstancedStaticMeshComponent* Place(ARivPad& Pad,RivWay::Prefab Model,const TArray<FTransform>& Batch);

struct FBreeze
{
    TMap<UMaterialInterface*,UMaterialInstanceDynamic*> WindMaterials;
    void Bind(UInstancedStaticMeshComponent* Group,float WindScale);
};
}
