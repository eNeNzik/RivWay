#include "PadGameMode.h"
#include "DriveLobby.h"
#include "PadLayout.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "OnlineSubsystem.h"
#include "Interfaces/OnlineIdentityInterface.h"

namespace
{
template<class T> T* AddPart(USceneComponent* Parent)
{
    AActor* Owner = Parent->GetOwner();
    T* Part = NewObject<T>(Owner);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetupAttachment(Parent);
    Owner->AddInstanceComponent(Part);
    return Part;
}

struct FPadBuilder
{
    UStaticMesh* Meshes[3] = {
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone"))
    };
    UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    TMap<uint32, UMaterialInstanceDynamic*> Paint;

    void Put(USceneComponent* Parent, const RivWay::Part& P)
    {
        UStaticMesh* Mesh = Meshes[P.kind];
        if (!ensure(Mesh)) return;
        auto* M = AddPart<UStaticMeshComponent>(Parent);
        M->SetStaticMesh(Mesh);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetGenerateOverlapEvents(false);
        M->SetCanEverAffectNavigation(false);
        const FBoxSphereBounds B = Mesh->GetBounds();
        const FVector Scale = FVector(P.length,P.width,P.height)*50.0 / B.BoxExtent;
        const FRotator R(P.pitch,P.yaw,P.roll);
        M->SetRelativeScale3D(Scale);
        M->SetRelativeLocationAndRotation(FVector(P.x,P.y,P.z)*100.0 - R.RotateVector(B.Origin*Scale),R);
        if (Base)
        {
            auto*& Mat = Paint.FindOrAdd(P.rgb);
            if (!Mat)
            {
                Mat = UMaterialInstanceDynamic::Create(Base,Parent->GetOwner());
                const FColor C((P.rgb >> 16)&255,(P.rgb >> 8)&255,P.rgb&255);
                Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(C));
            }
            M->SetMaterial(0,Mat);
        }
        M->RegisterComponent();
    }
};
}

APadGameMode::APadGameMode()
{
    DefaultPawnClass = APadCar::StaticClass();
    HUDClass = APadHud::StaticClass();
}
void APadGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    GetWorld()->SpawnActor<APlayerStart>(FVector(-3400,0,100),FRotator::ZeroRotator);
}
APadCar::APadCar()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Chassis")));
    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
    Arm->SetupAttachment(GetRootComponent());
    Arm->TargetArmLength = 680;
    Arm->SetRelativeLocation(FVector(0,0,115));
    Arm->SetRelativeRotation(FRotator(-16,0,0));
    Arm->bDoCollisionTest = false;
    View = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    View->SetupAttachment(Arm, USpringArmComponent::SocketName);
    View->FieldOfView = 78;
}
void APadCar::BeginPlay()
{
    Super::BeginPlay();
    FPadBuilder Builder;
    AActor* Pad = GetWorld()->SpawnActor<AActor>();
    auto* Base = NewObject<USceneComponent>(Pad);
    Pad->SetRootComponent(Base);
    Pad->AddInstanceComponent(Base);
    Base->RegisterComponent();
    RivWay::BuildPad([&](const RivWay::Part& P){Builder.Put(Base,P);});
    auto* Sky = AddPart<USkyAtmosphereComponent>(Base);
    Sky->RegisterComponent();
    auto* Sun = AddPart<UDirectionalLightComponent>(Base);
    Sun->SetRelativeRotation(FRotator(-42,-38,0));
    Sun->SetIntensity(5.0f);
    Sun->SetAtmosphereSunLight(true);
    Sun->RegisterComponent();
    auto* Fill = AddPart<USkyLightComponent>(Base);
    Fill->SetIntensity(1.15f);
    Fill->RegisterComponent();
    Fill->RecaptureSky();
    FriendCar=GetWorld()->SpawnActor<AActor>();
    auto* FriendRoot=NewObject<USceneComponent>(FriendCar);
    FriendCar->SetRootComponent(FriendRoot);
    FriendCar->AddInstanceComponent(FriendRoot);
    FriendRoot->RegisterComponent();
    FriendCar->SetActorHiddenInGame(true);
    for(int32 I=0; I<4; ++I)
    {
        auto* Hub = AddPart<USceneComponent>(GetRootComponent());
        Hub->SetRelativeLocation(FVector((I<2 ? 50 : -50)*RivWay::Wheelbase,
            I%2 ? 79 : -79,100*RivWay::WheelRadius));
        Hub->RegisterComponent();
        Hubs.Add(Hub);
        auto* OtherHub=AddPart<USceneComponent>(FriendRoot);
        OtherHub->SetRelativeLocation(Hub->GetRelativeLocation());
        OtherHub->RegisterComponent();
        FriendHubs.Add(OtherHub);
    }
    RivWay::BuildCar([&](const RivWay::Part& P)
    {
        Builder.Put(P.hub<0 ? GetRootComponent() : Hubs[P.hub].Get(),P);
        auto Blue=P;
        if (Blue.rgb==0xf66321) Blue.rgb=0x168aff;
        Builder.Put(P.hub<0 ? FriendRoot : FriendHubs[P.hub].Get(),Blue);
    });
    SyncPose();
    bTestDrive = FParse::Param(FCommandLine::Get(),TEXT("RivWayTest"));
    bCapture = FParse::Param(FCommandLine::Get(),TEXT("RivWayCapture"));
    bLobbyTest = bCapture && FParse::Param(FCommandLine::Get(),TEXT("RivWayLobbyTest"));
    TestStart=SampleStart=FPlatformTime::Seconds();
    UE_LOG(LogTemp,Display,TEXT("RivWay ready | pad 100 x 100 m | hubs %d"),Hubs.Num());
    UpdateSteam();
}
void APadCar::EndPlay(const EEndPlayReason::Type Reason)
{
    Lobby.Reset();
    if (IsValid(FriendCar)) FriendCar->Destroy();
    Super::EndPlay(Reason);
}
void APadCar::UpdateSteam()
{
    IOnlineSubsystem* Service = IOnlineSubsystem::Get();
    const bool bSteam = Service && Service->GetSubsystemName() == FName(TEXT("STEAM"));
    const IOnlineIdentityPtr Identity = bSteam ? Service->GetIdentityInterface() : nullptr;
    const FUniqueNetIdPtr Account = Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
    const bool bValid = Account.IsValid() && Account->IsValid();
    const bool bOnline = bValid && Identity->GetLoginStatus(0)==ELoginStatus::LoggedIn;
    const FString App = bSteam ? Service->GetAppId() : FString();
    if (UntilSteamCheck == 0.0 || bOnline != bSteamLoggedIn || App != SteamApp)
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay Steam | provider=%s app=%s logged_in=%d valid_id=%d"),
            bSteam ? TEXT("Steam") : TEXT("offline"), App.IsEmpty() ? TEXT("none") : *App,
            static_cast<int32>(bOnline), static_cast<int32>(bValid));
    }
    SteamApp = App;
    bSteamLoggedIn = bOnline;
    if (bOnline && !Lobby) Lobby=MakeShared<FDriveLobby>();
    if (!bOnline) Lobby.Reset();
    UntilSteamCheck = 1.0;
}
void APadCar::SyncPose()
{
    constexpr double Deg = 180.0/RivWay::Pi;
    SetActorLocationAndRotation(FVector(100*State.x,100*State.y,0),FRotator(0,Deg*State.heading,0));
    for(int32 I=0; I<Hubs.Num(); ++I)
        Hubs[I]->SetRelativeRotation(FRotator(-Deg*State.wheelAngle,I<2 ? Deg*State.steer : 0,0));
    const auto* Other=Lobby ? Lobby->Other() : nullptr;
    if (FriendCar->IsHidden() == (Other!=nullptr)) FriendCar->SetActorHiddenInGame(!Other);
    if (Other)
    {
        FriendCar->SetActorLocationAndRotation(FVector(100*Other->x,100*Other->y,0),FRotator(0,Deg*Other->heading,0));
        for(int32 I=0; I<FriendHubs.Num(); ++I)
            FriendHubs[I]->SetRelativeRotation(FRotator(-Deg*Other->wheelAngle,I<2 ? Deg*Other->steer : 0,0));
    }
    Arm->TargetArmLength = bHighView ? 1550.f : 680.f;
    Arm->SetRelativeRotation(FRotator(bHighView ? -57 : -16,0,0));
}
void APadCar::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC = Cast<APlayerController>(GetController());
    if (!PC) return;
    UntilSteamCheck -= DeltaSeconds;
    if (UntilSteamCheck <= 0.0) UpdateSteam();
    if (!GIsEditor && PC->WasInputKeyJustPressed(EKeys::Escape))
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    const auto KeyEvent = [PC](FKey Key, EInputEvent Event)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0),
            Key, Event, Event==IE_Pressed ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
    };
    if ((bCapture || bTestDrive) && TestFrame==5) KeyEvent(EKeys::F3,IE_Pressed);
    if ((bCapture || bTestDrive) && TestFrame==6) KeyEvent(EKeys::F3,IE_Released);
    if (bTestDrive && TestFrame==40) KeyEvent(EKeys::F3,IE_Pressed);
    if (bTestDrive && TestFrame==41) KeyEvent(EKeys::F3,IE_Released);
    if (PC->WasInputKeyJustPressed(EKeys::F3)) bShowFPS=!bShowFPS;
    const double Now=FPlatformTime::Seconds();
    ++FrameCount;
    if (Now-SampleStart>=0.4)
    {
        FPS=FMath::RoundToInt32(FrameCount/(Now-SampleStart));
        FrameCount=0;
        SampleStart=Now;
    }
    if (bCapture)
    {
        if (bLobbyTest)
        {
            if (Lobby) Lobby->Tick(State,{},DeltaSeconds,TestFrame==1,TestFrame==108,true);
            SyncPose();
            if (TestFrame==99 && (!Lobby || !Lobby->Hosting()) && Now-TestStart<25) return;
            if (TestFrame==99) UE_LOG(LogTemp,Display,TEXT("RivWay lobby test %s"),
                Lobby && Lobby->Hosting() ? TEXT("PASS") : TEXT("FAIL"));
            if (TestFrame==109) UE_LOG(LogTemp,Display,TEXT("RivWay leave test %s"),
                Lobby && !Lobby->Hosting() ? TEXT("PASS") : TEXT("FAIL"));
        }
        if (TestFrame==99 && Now-TestStart<0.9) return;
        ++TestFrame;
        if (TestFrame==100)
        {
            const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
            IFileManager::Get().MakeDirectory(*Dir, true);
            FScreenshotRequest::RequestScreenshot(Dir / TEXT("RivWay.png"), false, false);
        }
        if (TestFrame>110 && !FScreenshotRequest::IsScreenshotRequested())
            FPlatformMisc::RequestExit(false);
        return;
    }
    const auto Down = [PC](FKey Key,FKey Alt){return int(PC->IsInputKeyDown(Key) || PC->IsInputKeyDown(Alt));};
    if (bTestDrive)
    {
        if (TestFrame==25) bFpsChecked=bShowFPS;
        if (TestFrame==0) KeyEvent(EKeys::W,IE_Pressed);
        if (TestFrame==45) KeyEvent(EKeys::D,IE_Pressed);
        if (TestFrame==90)
        {
            KeyEvent(EKeys::W,IE_Released);
            KeyEvent(EKeys::D,IE_Released);
            KeyEvent(EKeys::SpaceBar,IE_Pressed);
        }
        constexpr double Step = 1.0 / 60.0;
        State.Update(Step,Down(EKeys::W,EKeys::Up)-Down(EKeys::S,EKeys::Down),
            Down(EKeys::D,EKeys::Right)-Down(EKeys::A,EKeys::Left),PC->IsInputKeyDown(EKeys::SpaceBar));
        SyncPose();
        if (++TestFrame == 150)
        {
            const bool bPair=RivWay::TestPair();
            UE_LOG(LogTemp,Display,TEXT("RivWay pair=%d F3-on=%d F3-off=%d"),int(bPair),int(bFpsChecked),int(!bShowFPS));
            const bool bPassed = bPair && bFpsChecked && !bShowFPS && FriendHubs.Num()==4 && Hubs.Num()==4 && State.speed==0 && State.x > -30 && State.y > 0.1 && PC->IsInputKeyDown(EKeys::SpaceBar)
                && GetActorLocation().Equals(FVector(State.x*100, State.y*100, 0),0.01)
                && PC->GetViewTarget()==this && View->IsActive() && IsValid(PC->GetHUD());
            UE_LOG(LogTemp,Display,TEXT("RivWay engine test %s x=%.2f y=%.2f speed=%.2f"),
                bPassed ? TEXT("PASS") : TEXT("FAIL"),State.x,State.y,State.speed);
            bTestDrive = false;
            FPlatformMisc::RequestExit(false);
            State = RivWay::Car{};
            SyncPose();
        }
        return;
    }
    if (PC->WasInputKeyJustPressed(EKeys::C)) bHighView = !bHighView;
    RivWay::Input Keys{Down(EKeys::W,EKeys::Up)-Down(EKeys::S,EKeys::Down),
        Down(EKeys::D,EKeys::Right)-Down(EKeys::A,EKeys::Left),PC->IsInputKeyDown(EKeys::SpaceBar),
        PC->WasInputKeyJustPressed(EKeys::R)};
    if (Lobby) Lobby->Tick(State,Keys,DeltaSeconds,PC->WasInputKeyJustPressed(EKeys::I),
        PC->WasInputKeyJustPressed(EKeys::L),false);
    else if (Keys.reset) State=RivWay::Car{};
    else State.Update(DeltaSeconds,Keys.gas,Keys.turn,Keys.brake);
    SyncPose();
}
void APadHud::DrawHUD()
{
    Super::DrawHUD();
    const auto* Car = PlayerOwner ? Cast<APadCar>(PlayerOwner->GetPawn()) : nullptr;
    if (!Car || !Canvas) return;
    const float Y = Canvas->SizeY-105.f;
    const bool bOnline = Car->bSteamLoggedIn && !Car->SteamApp.IsEmpty();
    const FLinearColor Accent = bOnline ? FLinearColor(.12f,1.f,.52f) : FLinearColor(1.f,.46f,.12f);
    const FString Label = bOnline ? FString::Printf(TEXT("STEAM   ONLINE    /    APP %s"),*Car->SteamApp)
        : FString(TEXT("STEAM   OFFLINE    /    LOCAL"));
    DrawRect(FLinearColor(.012f,.021f,.034f,.89f),24,24,348,90);
    DrawRect(Accent,24,24,5,90);
    DrawText(Label,Accent,42,34,GEngine->GetMediumFont(),1.15f);
    DrawText(Car->Lobby ? Car->Lobby->Status() : FString(TEXT("Start Steam and restart the game")),
        FLinearColor::White,42,61,GEngine->GetSmallFont(),1.05f);
    DrawText(TEXT("SHIFT + TAB   Overlay     F3   FPS     ESC   Exit"),
        FLinearColor(.67f,.76f,.84f),42,86,GEngine->GetSmallFont(),1.f);
    if (Car->bShowFPS)
    {
        const float X=Canvas->SizeX-156.f;
        DrawRect(FLinearColor(.012f,.021f,.034f,.89f),X,24,132,44);
        DrawRect(FLinearColor(.12f,1.f,.52f),X+127,24,5,44);
        DrawText(Car->FPS ? FString::Printf(TEXT("%d FPS"),Car->FPS) : FString(TEXT("-- FPS")),
            FLinearColor::White,X+16,33,GEngine->GetMediumFont(),1.28f);
    }
    DrawRect(FLinearColor(.012f,.021f,.034f,.89f),24,Y,400,78);
    DrawRect(FLinearColor(1,.25f,.04f),24,Y,5,78);
    const auto& S = Car->State;
    const FString Line = FString::Printf(TEXT("%02d km/h    %s    /    100 x 100 m"),
        FMath::RoundToInt32(std::abs(S.speed)*3.6),S.contact ? TEXT("EDGE") : (S.speed < 0 ? TEXT("R") : TEXT("D")));
    DrawText(Line,FLinearColor::White,42,Y+8,GEngine->GetMediumFont(),1.35f);
    DrawText(TEXT("WASD   /   SPACE brake   /   C view   /   R reset"),FLinearColor::White,
        42,Y+48,GEngine->GetSmallFont(),1.f);
}
