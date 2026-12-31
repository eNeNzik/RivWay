#pragma once
#include "CoreMinimal.h"

class UWorld;
class UTexture;

// The source object is only inspected by Submit on the game thread.
// World panels carry dimensions in cm. Small HUD badges use a 720p
// reference height but still project from an actual world-space position.
struct FRivMarker
{
    enum class EStyle : uint8 { Gate, Event, Badge, Name, Distance, Traffic, Pointer };
    EStyle Style=EStyle::Gate;
    FVector Position=FVector::ZeroVector;
    UTexture* Source=nullptr;
    FVector2D Dimensions=FVector2D::ZeroVector;
    FLinearColor Tint=FLinearColor::White;
    float Level=1.f;
    float VerticalOffset=0.f;
    bool bKeepClear=false;
    // Width of the laid-out caption relative to its Slate target.
    float Span=1.f;
};

class RIVWAYRASTER_API IRivMarkerLayer
{
public:
    static TSharedPtr<IRivMarkerLayer> Create(UWorld* World);
    virtual ~IRivMarkerLayer()=default;
    virtual void Submit(TConstArrayView<FRivMarker> Signs)=0;
};
