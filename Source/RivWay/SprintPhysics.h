#pragma once
#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "WheeledVehiclePawn.h"
#include "SprintPhysics.generated.h"

UCLASS()
class USprintFrontWheel : public UChaosVehicleWheel
{
    GENERATED_BODY()
public:
    USprintFrontWheel();
};

UCLASS()
class USprintRearWheel : public USprintFrontWheel
{
    GENERATED_BODY()
public:
    USprintRearWheel();
};

UCLASS()
class ASprintPhysics : public AWheeledVehiclePawn
{
    GENERATED_BODY()
public:
    ASprintPhysics(const FObjectInitializer& Init);
    virtual void PreRegisterAllComponents() override;
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    bool bShowFPS=false;
    int32 FPS=0;
private:
    int32 Samples=0;
    double LastSample=0;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Hubs;
    bool bTest=false;
    double Elapsed=0;
};
