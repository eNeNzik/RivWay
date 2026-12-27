#include "PadGameMode.h"
#include "Terrain.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"

namespace
{
FLinearColor Channel(const FVector& V)
{
    return FLinearColor(float(V.X),float(V.Y),float(V.Z),1.f);
}
constexpr int MirrorWidth=768,MirrorHeight=480;
constexpr double MirrorRatio=double(MirrorWidth)/MirrorHeight;
constexpr double WorkshopZ=150000.;
enum EPlane { OceanPlane, LakePlane, StudioPlane, RiverPlane, NoPlane };
}

void ARivPad::BuildSky(UStaticMesh* Shape)
{
    auto* Clouds=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Cloudscape.M_Cloudscape"));
    if(!Clouds || !Shape) return;
    auto* Sky=NewObject<UStaticMeshComponent>(this);
    Sky->CreationMethod=EComponentCreationMethod::UserConstructionScript;
    Sky->SetupAttachment(GetRootComponent());
    Sky->SetMobility(EComponentMobility::Static);
    Sky->SetStaticMesh(Shape);
    Sky->SetRelativeScale3D(FVector(168000.));
    Sky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sky->SetCanEverAffectNavigation(false);
    Sky->SetCastShadow(false);
    auto* Light=FindComponentByClass<UDirectionalLightComponent>();
    auto* Dome=UMaterialInstanceDynamic::Create(Clouds,Sky);
    Dome->SetVectorParameterValue(TEXT("Solar"),Channel(-Light->GetForwardVector()));
    Sky->SetMaterial(0,Dome);
    Sky->RegisterComponent();
}

// One clipped HDR view, reused across the island. All reflective geometry
// opts out of scene captures, including the studio floor itself. The dynamic
// materials and capture target are owned by registered components.
struct FRivPlanarViews
{
    TWeakObjectPtr<UMaterialInstanceDynamic> Surface[NoPlane];
    TWeakObjectPtr<USceneCaptureComponent2D> Lens;
    EPlane Active=NoPlane;
    double Elapsed=1.;
    FVector LastEye=FVector::ZeroVector;
    FVector LastDir=FVector::ZeroVector;
    bool bDisabled=FParse::Param(FCommandLine::Get(),TEXT("RivWayNoMirrors")) || !FApp::CanEverRender();
    bool bSeen[NoPlane]{};

    EPlane Select(const FVector& Eye,const FVector& Ahead,RivWay::Point& Bend) const
    {
        using namespace RivWay;
        if(std::abs(Eye.Z-WorkshopZ)<910 && FMath::Abs(Eye.X)<1450 && FMath::Abs(Eye.Y)<1250)
            return StudioPlane;
        if(Eye.Z>125000 || Ahead.Z>.82) return NoPlane;
        const Point P{Eye.X*.01,Eye.Y*.01};
        const Point Look{Ahead.X,Ahead.Y};
        const double LakeRange=LakeDistance(P);
        if(Eye.Z>LakeLevel*100 && LakeRange<LakeRadius+775 &&
            (LakeRange<LakeRadius+170 || (Lake-P).dot(Look)>-310)) return LakePlane;
        const double ToRiver=RiverDistance(P,&Bend);
        if(ToRiver<255 && Eye.Z>100.*(RivWay::Surface(Bend,false)-14.) &&
            (ToRiver<92 || (Bend-P).dot(Look)>-43.)) return RiverPlane;
        const auto Coast=Nearest(P,-1,true);
        const Point Offshore=Coast.dir.normal();
        const double Inland=(Coast.centre-P).dot(Offshore);
        if(Eye.Z>SeaLevel*100 && Inland<733 && (Inland<6 || Look.dot(Offshore)>-.62))
            return OceanPlane;
        return NoPlane;
    }

    USceneCaptureComponent2D* Camera(ARivPad& Owner)
    {
        if(auto* Existing=Lens.Get()) return Existing;
        auto* C=NewObject<USceneCaptureComponent2D>(&Owner,NAME_None,RF_Transient);
        C->SetupAttachment(Owner.GetRootComponent());
        C->SetMobility(EComponentMobility::Movable);
        C->bCaptureEveryFrame=false;
        C->bCaptureOnMovement=false;
        C->bEnableClipPlane=true;
        C->ClipPlaneNormal=FVector::UpVector;
        C->CaptureSource=SCS_SceneColorHDRNoAlpha;
        C->ShowFlags.SetScreenSpaceReflections(false);
        C->ShowFlags.SetDynamicShadows(false);
        C->ShowFlags.SetMotionBlur(false);
        C->ShowFlags.SetVolumetricFog(false);
        C->ShowFlags.SetLightShafts(false);
        C->ShowFlags.SetTemporalAA(false);
        auto* Target=NewObject<UTextureRenderTarget2D>(C,NAME_None,RF_Transient);
        Target->ClearColor=FLinearColor::Black;
        Target->InitCustomFormat(MirrorWidth,MirrorHeight,PF_FloatRGBA,true);
        Target->UpdateResourceImmediate(true);
        C->TextureTarget=Target;
        Lens=C;
        C->RegisterComponent();
        return C;
    }

    void Update(ARivPad& Owner,const APlayerController& PC,float Dt)
    {
        if(bDisabled || !PC.PlayerCameraManager) return;
        FVector Eye;
        FRotator View;
        PC.GetPlayerViewPoint(Eye,View);
        const FVector Look=View.Vector();
        RivWay::Point Bend;
        auto Plane=Select(Eye,Look,Bend);
        if(Plane!=NoPlane && !Surface[Plane].IsValid()) Plane=NoPlane;
        const bool Changed=Active!=Plane;
        if(Changed && Active!=NoPlane && Surface[Active].IsValid())
            Surface[Active]->SetScalarParameterValue(TEXT("PlaneActive"),0.f);
        Active=Plane;
        if(Plane==NoPlane) return;

        Elapsed+=Dt;
        const bool Studio=Plane==StudioPlane;
        const double Cadence=Studio ? 1./30. : 1./18.;
        if(!Changed && Elapsed<Cadence && Look.Dot(LastDir)>.997 && (Eye-LastEye).SizeSquared()<275.*275.) return;
        Elapsed=Changed ? 0. : FMath::Clamp(Elapsed-Cadence,0.,Cadence*.66);
        LastEye=Eye;
        LastDir=Look;
        FVector Point(0,0,Studio ? WorkshopZ : 100.*(Plane==LakePlane ? RivWay::LakeLevel : RivWay::SeaLevel));
        FVector Normal=FVector::UpVector;
        if(Plane==RiverPlane)
        {
            // The stream descends through several valleys. Approximate only
            // the local bend with its tangent plane. Distant slopes fade
            // to the water shader, so a second bend cannot mirror the sky
            // from the first one's angle.
            const auto G=RivWay::Gradient(Bend,false);
            Point=100.*FVector(Bend.x,Bend.y,RivWay::Surface(Bend,false)-14.);
            Normal=FVector(-G.x,-G.y,1.).GetSafeNormal();
        }
        auto* C=Camera(Owner);
        int32 W=0,H=0;
        PC.GetViewportSize(W,H);
        const double Margin=W>0 ? FMath::Max(1.,MirrorRatio*H/W) : 1.;
        const double Half=FMath::DegreesToRadians(double(PC.PlayerCameraManager->GetFOVAngle())*.5);
        const double Tangent=FMath::Clamp(FMath::Tan(Half)*Margin*1.13,.15,7.);
        C->FOVAngle=float(FMath::RadiansToDegrees(2.*FMath::Atan(Tangent)));
        C->LODDistanceFactor=Studio ? 1.f : 1.65f;
        C->MaxViewDistanceOverride=Studio ? 4700.f : -1.f;
        C->ClipPlaneBase=Point-Normal*.6;
        C->ClipPlaneNormal=Normal;
        Eye-=2.*(Eye-Point).Dot(Normal)*Normal;
        const FVector Right=FRotationMatrix(View).GetUnitAxis(EAxis::Y);
        const FRotator Flipped=FRotationMatrix::MakeFromXY(
            Look.MirrorByVector(Normal),Right.MirrorByVector(Normal)).Rotator();
        C->SetWorldLocationAndRotation(Eye,Flipped);
        C->CaptureScene();

        auto* Mat=Surface[Plane].Get();
        const FRotationMatrix Axes(Flipped);
        Mat->SetVectorParameterValue(TEXT("PlaneEye"),Channel(Eye));
        Mat->SetVectorParameterValue(TEXT("PlaneOrigin"),Channel(Point));
        Mat->SetVectorParameterValue(TEXT("PlaneNormal"),Channel(Normal));
        Mat->SetVectorParameterValue(TEXT("PlaneForward"),Channel(Axes.GetUnitAxis(EAxis::X)));
        Mat->SetVectorParameterValue(TEXT("PlaneRight"),Channel(Axes.GetUnitAxis(EAxis::Y)*(.5/Tangent)));
        Mat->SetVectorParameterValue(TEXT("PlaneUp"),Channel(Axes.GetUnitAxis(EAxis::Z)*(-.5*MirrorRatio/Tangent)));
        if(Changed)
        {
            Mat->SetTextureParameterValue(TEXT("PlaneView"),C->TextureTarget);
            Mat->SetScalarParameterValue(TEXT("PlaneActive"),1.f);
        }
        if(!bSeen[Plane])
        {
            UE_LOG(LogTemp,Display,TEXT("RivWay planar | surface=%s target=%dx%d"),
                Studio ? TEXT("studio") : Plane==LakePlane ? TEXT("lake") :
                Plane==RiverPlane ? TEXT("river") : TEXT("ocean"),MirrorWidth,MirrorHeight);
            bSeen[Plane]=true;
        }
    }
};

void ARivPad::RegisterStudio(UMaterialInstanceDynamic* Floor)
{
    if(!Planar) Planar=MakeShared<FRivPlanarViews>();
    Planar->Surface[StudioPlane]=Floor;
}
void ARivPad::BindWater()
{
    if(!Planar) Planar=MakeShared<FRivPlanarViews>();
    TInlineComponentArray<UProceduralMeshComponent*> Terrain(this);
    for(auto* Part:Terrain)
    {
        const auto Plane=Part->ComponentHasTag(TEXT("Ocean")) ? OceanPlane :
            Part->ComponentHasTag(TEXT("Lake")) ? LakePlane :
            Part->ComponentHasTag(TEXT("River")) ? RiverPlane : NoPlane;
        if(Plane!=NoPlane)
            Planar->Surface[Plane]=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
    }
}
void ARivPad::ReflectScene(float DeltaSeconds,const APlayerController& Player)
{
    if(Planar) Planar->Update(*this,Player,DeltaSeconds);
}
