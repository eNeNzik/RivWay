#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "RivDetailMesh.generated.h"

// Apply the driver's mesh distance to the moving vehicle without changing
// renderer globals or the detail level in an unrelated editor viewport.
UCLASS()
class RIVWAY_API URivDetailMesh : public UStaticMeshComponent
{
    GENERATED_BODY()
    float ScreenScale=1.f;
    virtual FPrimitiveSceneProxy* CreateStaticMeshSceneProxy(Nanite::FMaterialAudit& Materials,bool bNanite) override;
public:
    void SetDetail(int Quality);
};
