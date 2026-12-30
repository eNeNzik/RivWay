#pragma once
#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "RoadSession.h"

class APadCar;
class ACameraActor;
class FRivMesh;
class UTexture2D;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FRivGame;

class FFleetView
{
public:
    void Create(APadCar& Player);
    void Update(APadCar& Player,FRivGame& Game,double Dt);
    void FrameScene(APadCar& Player,const FVector& Eye,const FVector& Target,double FOV);
    void Destroy();
    UTexture2D* Thumbnail(int I) const { return (bOriginalBodies ? DonorThumbs : Thumbs)[I].Get(); }
    void ToggleBodies() { bOriginalBodies=!bOriginalBodies; }
    UTexture2D* IslandAtlas() const { return TerrainMap.Get(); }
    bool Ready() const;
    bool NativeMarkers() const { return Layer.IsValid(); }
    bool Skidding() const;
    void ResetTrails();
    FString TrailSummary() const;
    void Brakes(int Gas,double Pedal,bool Hand,double Speed)
    {
        BrakePressure=Hand ? 1. : Gas*Speed<0. ? Pedal : 0.;
    }
private:
    friend class FRivMesh;
    void Studio(APadCar& Player,const FRivGame& Game,double Dt);
    void Introduction(APadCar& Player,const FRivGame& Game);
    void CheckFraming(APadCar& Player,FRivGame& Game);
    void Checkpoint(APadCar& Player,const FRivGame& Game);
    void EventEntrances(APadCar& Player,FRivGame& Game);
    FTransform Accident(APadCar& Player,const FRivGame& Game);
    TArray<TStrongObjectPtr<UStaticMesh>> Cars,Donors;
    TArray<TStrongObjectPtr<UTexture2D>> Thumbs,DonorThumbs;
    bool bOriginalBodies=true;
    TStrongObjectPtr<UTexture2D> TerrainMap;
    TStrongObjectPtr<UMaterialInterface> Finish, CabinGlass, BayFocus;
    TStrongObjectPtr<UStaticMesh> Box;
    TStrongObjectPtr<UStaticMesh> Jet;
    TStrongObjectPtr<UStaticMesh> Showroom,CommandPost;
    TArray<TSharedPtr<FRivMesh>> Models;
    ACameraActor* Camera=nullptr;
    AActor* Hangar=nullptr;
    class UStaticMeshComponent* WorkshopSet=nullptr;
    class UStaticMeshComponent* MobileSet=nullptr;
    class URectLightComponent* WorkshopLights[3]{};
    void DrawMarkers(APadCar& Player,FRivGame& Game);
    TSharedPtr<class IRivMarkerLayer> Layer;
    TSharedPtr<struct FRivLabelCache> Captions;
    bool bGateCovered=false;
    AActor* Gate=nullptr;
    class UStaticMeshComponent* Beam=nullptr;
    class UWidgetComponent* Legend=nullptr;
    int LastGate=-1,LastLanguage=-1;
    TArray<TSharedPtr<struct FRivEventGate>> Entrances;
    bool bFramed=false;
    AActor* Rubber=nullptr;
    TSharedPtr<class FTyreEffects> Tyres;
    UMaterialInstanceDynamic* Walls=nullptr;
    double BrakePressure=-1.;
    bool bStudio=false, bPolice=false;
    int Tint=60;
    double Angle=-.82, Radius=720, Elevation=147, Focus=67, Pan=54, Fov=44;
};
