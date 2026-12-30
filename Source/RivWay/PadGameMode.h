#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "CameraRig.h"
#include "PadGameMode.generated.h"

class UCameraComponent;
class USpringArmComponent;

// FName resolves against PrefabList.inl. Transforms use editor centimetres.
USTRUCT(BlueprintType)
struct FRivPrefabPlacement
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,Category="Layout")
    FName Prefab=NAME_None;
    UPROPERTY(EditAnywhere,Category="Layout",meta=(MakeEditWidget=true))
    FTransform Transform=FTransform::Identity;
};

UCLASS()
class RIVWAY_API ARivPad : public AActor
{
    GENERATED_BODY()
public:
    ARivPad();
    virtual void Tick(float DeltaSeconds) override;
    void BuildSurface(class UMaterialInterface* Base);
    void BuildScenery();
    void SetGraphics(int Level,bool Optimize);
    void BuildSky(UStaticMesh* Dome);
    void BindWater();
    void BindFoliageWind(class UMaterialInstanceDynamic* Material);
    void BindYards(class UMaterialInstanceDynamic* Material);
    void RegisterCrowns(int32 Model,const TArray<FTransform>& Instances);
    void ReflectScene(float DeltaSeconds,const class APlayerController& Player);

private:
    TWeakObjectPtr<class UTexture2D> YardAtlas;
    TSharedPtr<struct FRivCanopy> CanopyField;
    void UpdateCanopy(const FVector& Eye);
    bool bOptimizeRendering=false;
    int32 ReflectionQuality=2;
    TSharedPtr<struct FRivPlanarViews> Planar;
    TSharedPtr<struct FRivDisplayGroups> DisplayGroups;
    TSharedPtr<struct FSeaSwell> Moorings;
    double ClimateTime=0;
    TSharedPtr<struct FRivAtmosphere> WeatherScene;
    TWeakObjectPtr<class UMaterialInstanceDynamic> SkyMaterial;
    TWeakObjectPtr<class UTextureCube> ClearSky,CloudSky;
    UPROPERTY()
    TObjectPtr<class UPostProcessComponent> SceneFilm;
    TArray<TWeakObjectPtr<class UMaterialInstanceDynamic>> RoadMaterials,SeaMaterials,WindMaterials;
    void UpdateWeather(const class APadCar& Car,const class APlayerController& Controller,double Dt,int Quality);
    float FogMultiplier=1.f,AirFlow=1.f;
    double RotorTime=0.;
    RivWay::Point StreamPoint{};
    bool bHadStreamPoint=false;
    TSharedPtr<struct FRivShaftSet> WindRotors,FarmRotors,JetFans,Beacons,Rotunda;
    TSharedPtr<struct FRivCityMovement> Commuters;
    double WindTime=0;
    float WindScale=1;
    void BindWind();
    void UpdateWind();
    TSharedPtr<struct FRivWindScene> Air;
    void AnimateAir(const class APadCar& Car,const class APlayerController& Controller,double Dt,int Quality);
public:

    UPROPERTY(EditAnywhere,Category="Island|Layout")
    int32 ScenerySeed=392;
    UPROPERTY(EditAnywhere,Category="Island|Layout",meta=(ClampMin="0",ClampMax="2"))
    float PlantDensity=1;
    UPROPERTY(EditAnywhere,Category="Island|Weather",meta=(ClampMin="0",ClampMax="1.65"))
    float WindStrength=1;
    UPROPERTY(EditAnywhere,Category="Island|Layout")
    TMap<FName,TObjectPtr<class UStaticMesh>> PrefabOverrides;
    UPROPERTY(EditAnywhere,Category="Island|Layout")
    TArray<FRivPrefabPlacement> ExtraPrefabs;
    UPROPERTY(EditAnywhere,Category="Island|Layout")
    TArray<FBox> Clearings;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
};

UCLASS()
class RIVWAY_API APadGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APadGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};

UCLASS()
class RIVWAY_API APadCar : public APawn
{
    GENERATED_BODY()
public:
    APadCar();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    RivWay::Car State;
    RivWay::CameraRig::Vibration Vibration;
    TSharedPtr<struct FRivGame> Game;
private:
    friend struct FRivGame;
    friend class FProgressStore;
    UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> BodyMesh;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Hubs;
    UPROPERTY() TObjectPtr<AActor> FriendCar;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> FriendHubs;
    double SampleStart=0;
    int32 FrameCount=0;
    bool bFpsChecked=false;
    bool bPanelChecked=false;
    bool bDriveChecked=false;
    FVector FlightStart=FVector::ZeroVector;
    bool bLobbyTest=false;
    double TestStart=0;
    bool bHighView = false;
    RivWay::CameraRig::Follow Chase;
    double FollowTime=-1,FollowZoom=8;
    int FollowMode=-1;
    bool bRearView=false;
    bool bTestDrive = false;
    bool bBotDrive = false;
    double BotDistance = 0;
    void TickBot();
    bool bCapture = false;
    int32 TestFrame = 0;
    void SyncPose();
    void UpdateSteam();
    double UntilSteamCheck = 0.0;
public:
    bool bSteamLoggedIn = false;
    FString SteamApp;
    bool UsesHighView() const { return bHighView; }
    TSharedPtr<class FDriveLobby> Lobby;
    bool bShowFPS=false;
    int32 FPS=0;
};

UCLASS()
class RIVWAY_API APadHud : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    bool HandlePanel(float Dt,bool Chaos,bool Guest=false);
    class UTexture2D* IslandTexture();
    UPROPERTY(Transient) TObjectPtr<class UFont> CanvasFont;
    RivWay::Tuning Tune;
    bool bTuning=false;
    bool bMap=false;
    bool Flying() const { return FlightCamera!=nullptr; }
    float FlightSpeed=35.f;
private:
    UPROPERTY() TObjectPtr<class ACameraActor> FlightCamera;
    UPROPERTY() TObjectPtr<class UTexture2D> IslandMap;
    void UpdateFlight(float Dt);
    void DrawIsland();
    void DrawPanel();
    int32 Row=0;
    float Repeat=0;
    bool bReadOnly=false;
};
