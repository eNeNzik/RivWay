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
    bool GatePanel(int Index,FVector& Centre,double& Height,double& Aspect) const;
    bool Headlamps(int Index,FVector& Left,FVector& Right,FQuat& Rotation) const;
    bool Skidding() const;
    const class FTyreEffects* TyreEffects() const { return Tyres.Get(); }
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
    bool bOriginalBodies=false;
    TStrongObjectPtr<UTexture2D> TerrainMap;
    TStrongObjectPtr<UMaterialInterface> Finish, CabinGlass, BayFocus;
    TStrongObjectPtr<UMaterialInterface> FlatTyre, DentedEnamel, DentedCoach, DentedGlass, DentedDonor;
    TStrongObjectPtr<UStaticMesh> Box;
    TStrongObjectPtr<UStaticMesh> Showroom,CommandPost;
    TArray<TSharedPtr<FRivMesh>> Models;
    TMap<uint64,TSharedPtr<FRivMesh>> Guests;
    ACameraActor* Camera=nullptr;
    bool bArrivalBlend=false,bArrivalEntry=false;
    bool bArrivalPack=false;
    AActor* Hangar=nullptr;
    class UStaticMeshComponent* WorkshopSet=nullptr;
    class UStaticMeshComponent* MobileSet=nullptr;
    class URectLightComponent* WorkshopLights[3]{};
    void DrawMarkers(APadCar& Player,FRivGame& Game);
    TSharedPtr<class IRivMarkerLayer> Layer;
    TSharedPtr<struct FRivLabelCache> Captions;
    AActor* Gate[2]{};
    class UStaticMeshComponent* Beam[2]{};
    class UMaterialInstanceDynamic* BeamLight[2]{};
    class UWidgetComponent* Legend[2]{};
    int LastGate[2]{-1,-1},LastLanguage[2]{-1,-1};
    bool bGateCovered[2]{};
    float GateAlpha[2]{};
    TArray<TSharedPtr<struct FRivEventGate>> Entrances;
    bool bFramed=false;
    AActor* Rubber=nullptr;
    UStaticMeshComponent* DispatchParts[RivWay::Trap::Count]{};
    struct FPatrolFlight
    {
        UStaticMeshComponent *Rotor=nullptr,*Tail=nullptr;
        double Yaw=0.,Height=0.;
    } Flights[2];
    TSharedPtr<FRivMesh> BlockCars[2];
    TSharedPtr<class FTyreEffects> Tyres;
    UMaterialInstanceDynamic* Walls=nullptr;
    double BrakePressure=-1.;
    bool bStudio=false, bPolice=false;
    int Tint=60;
    double Angle=-.82, Radius=720, Elevation=147, Focus=67, Pan=54, Fov=44;
};
