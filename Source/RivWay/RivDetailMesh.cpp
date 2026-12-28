#include "RivDetailMesh.h"
#include "Graphics.h"
#include "StaticMeshSceneProxy.h"

namespace
{
class FRivPartProxy final : public FStaticMeshSceneProxy
{
    float Scale;
public:
    FRivPartProxy(UStaticMeshComponent* Mesh,float Factor) : FStaticMeshSceneProxy(Mesh,false),Scale(Factor) {}
    virtual float GetLodScreenSizeScale() const override { return Scale; }
    virtual SIZE_T GetTypeHash() const override
    {
        static const char Unique=0;
        return reinterpret_cast<SIZE_T>(&Unique);
    }
};
}

FPrimitiveSceneProxy* URivDetailMesh::CreateStaticMeshSceneProxy(Nanite::FMaterialAudit& Materials,bool bNanite)
{
    if(bNanite || ScreenScale==1.f) return Super::CreateStaticMeshSceneProxy(Materials,bNanite);
    return ::new FRivPartProxy(this,ScreenScale);
}

void URivDetailMesh::SetDetail(int Quality)
{
    const auto Mode=RivWay::Graphics::Select(Quality);
    const float Wanted=Mode.source ? 1.f : Mode.ScreenScale();
    SetForcedLodModel(Mode.source ? 1 : 0);
    if(ScreenScale==Wanted) return;
    ScreenScale=Wanted;
    MarkRenderStateDirty();
}
