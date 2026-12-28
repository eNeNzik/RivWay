#include "PadGameMode.h"
#include "Terrain.h"
#include "WaterSight.h"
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
enum EPlane { OceanPlane, LakePlane, RiverPlane, NoPlane };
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

// One clipped HDR view reused by the sea, lake and river. Water surfaces
// opt out of captures. The workshop floor needs only diffuse lighting.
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
    bool bEconomy=false,bInSight=false;
    double LastFov=-1.,CheckIn=0.;
    FVector ProbeEye=FVector::ZeroVector,ProbeDir=FVector::ZeroVector;
    EPlane Checked=NoPlane;
    double ProbeFov=-1.;

    bool Exposed(EPlane Body,const FVector& Eye,const FVector& Look,double Fov,float Dt)
    {
        if(Body==NoPlane || !bEconomy) return true;
        CheckIn-=Dt;
        if(Body==Checked && (Eye-ProbeEye).SizeSquared()<384.*384. && Look.Dot(ProbeDir)>.9988 &&
           FMath::Abs(Fov-ProbeFov)<1. && (CheckIn>0. ||
           ((Eye-ProbeEye).SizeSquared()<.5 && Look.Dot(ProbeDir)>.999999))) return bInSight;
        const auto Unit=Look.GetSafeNormal2D();
        const RivWay::Shore::Sight View{{Eye.X*.01,Eye.Y*.01},{Unit.X,Unit.Y},Eye.Z*.01,
                                          FMath::DegreesToRadians(Fov*.5+6.)};
        using RivWay::Shore::Water;
        const Water Kind=Body==OceanPlane ? Water::Sea : Body==LakePlane ? Water::Reservoir : Water::Stream;
        // Retain high-angle and close overhead reflections. The side rays
        // are conservative for a normal chase view and include FOV padding.
        bInSight=Look.Z<-.61 || View.Visible(Kind);
        ProbeEye=Eye;
        ProbeDir=Look;
        ProbeFov=Fov;
        Checked=Body;
        CheckIn=.109;
        return bInSight;
    }

    EPlane Select(const FVector& Eye,const FVector& Ahead,RivWay::Point& Bend) const
    {
        using namespace RivWay;
        if(Eye.Z>125000 || Ahead.Z>.82) return NoPlane;
        const Point P{Eye.X*.01,Eye.Y*.01};
        const Point Look{Ahead.X,Ahead.Y};
        const double LakeRange=LakeDistance(P);
        if(Eye.Z>LakeLevel*100 && LakeRange<LakeRadius+775 &&
            (LakeRange<LakeRadius+170 || (Lake-P).dot(Look)>-310)) return LakePlane;
        const double ToRiver=RiverDistance(P,&Bend);
        if(ToRiver<255 && Eye.Z>100.*(RivWay::RiverLevel(Bend)) &&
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
        // Registering a capture copies its archetype flags. Store the
        // exclusions on the component so registration cannot undo them.
        TArray<FEngineShowFlagsSetting> Flags;
        for(const TCHAR* Flag:{TEXT("ScreenSpaceReflections"),TEXT("DynamicShadows"),
                               TEXT("MotionBlur"),TEXT("VolumetricFog"),TEXT("LightShafts"),
                               TEXT("TemporalAA"),TEXT("ContactShadows"),TEXT("AmbientOcclusion")})
        {
            auto& Setting=Flags.AddDefaulted_GetRef();
            Setting.ShowFlagName=Flag;
            Setting.Enabled=false;
        }
        C->SetShowFlagSettings(Flags);
        C->bAlwaysPersistRenderingState=bEconomy;
        auto* Target=NewObject<UTextureRenderTarget2D>(C,NAME_None,RF_Transient);
        Target->ClearColor=FLinearColor::Black;
        Target->InitCustomFormat(MirrorWidth,MirrorHeight,PF_FloatRGBA,true);
        Target->UpdateResourceImmediate(true);
        C->TextureTarget=Target;
        Lens=C;
        C->RegisterComponent();
        return C;
    }

    void Update(ARivPad& Owner,const APlayerController& PC,float Dt,bool Optimize)
    {
        if(bDisabled || !PC.PlayerCameraManager) return;
        FVector Eye;
        FRotator View;
        PC.GetPlayerViewPoint(Eye,View);
        const FVector Look=View.Vector();
        const double Fov=PC.PlayerCameraManager->GetFOVAngle();
        const bool Reconfigure=bEconomy!=Optimize;
        if(Reconfigure)
        {
            bEconomy=Optimize;
            Checked=NoPlane;
            if(auto* C=Lens.Get()) C->bAlwaysPersistRenderingState=Optimize;
        }
        RivWay::Point Bend;
        auto Plane=Select(Eye,Look,Bend);
        if(Plane!=NoPlane && !Surface[Plane].IsValid()) Plane=NoPlane;
        if(!Exposed(Plane,Eye,Look,Fov,Dt)) Plane=NoPlane;
        const bool Changed=Active!=Plane || Reconfigure;
        if(Changed && Active!=NoPlane && Surface[Active].IsValid())
            Surface[Active]->SetScalarParameterValue(TEXT("PlaneActive"),0.f);
        Active=Plane;
        if(Plane==NoPlane) return;

        Elapsed+=Dt;
        // Reprojection uses the last captured camera. The water shader
        // keeps rippling between captures even with a perfectly still car.
        const double Moved=(Eye-LastEye).SizeSquared();
        const double Heading=Look.Dot(LastDir);
        const bool Still=Moved<16.*16. && Heading>.99996;
        const double Cadence=Optimize ? (Still ? .34 : 1./12.) : 1./18.;
        if(!Changed && Elapsed<Cadence && Heading>.997 && Moved<368.*368. && FMath::Abs(Fov-LastFov)<1.5) return;
        LastFov=Fov;
        Elapsed=Changed ? 0. : FMath::Clamp(Elapsed-Cadence,0.,Cadence*.66);
        LastEye=Eye;
        LastDir=Look;
        FVector Point(0,0,100.*(Plane==LakePlane ? RivWay::LakeLevel : RivWay::SeaLevel));
        FVector Normal=FVector::UpVector;
        if(Plane==RiverPlane)
        {
            // The stream descends through several valleys. Approximate only
            // the local bend with its tangent plane. Distant slopes fade
            // to the water shader, so a second bend cannot mirror the sky
            // from the first one's angle.
            const auto G=RivWay::RiverGradient(Bend);
            Point=100.*FVector(Bend.x,Bend.y,RivWay::RiverLevel(Bend));
            Normal=FVector(-G.x,-G.y,1.).GetSafeNormal();
        }
        auto* C=Camera(Owner);
        int32 W=0,H=0;
        PC.GetViewportSize(W,H);
        const double Margin=W>0 ? FMath::Max(1.,MirrorRatio*H/W) : 1.;
        const double Half=FMath::DegreesToRadians(Fov*.5);
        const double Tangent=FMath::Clamp(FMath::Tan(Half)*Margin*1.13,.15,7.);
        C->FOVAngle=float(FMath::RadiansToDegrees(2.*FMath::Atan(Tangent)));
        C->LODDistanceFactor=Optimize ? 2.65f : 1.65f;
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
                Plane==LakePlane ? TEXT("lake") :
                Plane==RiverPlane ? TEXT("river") : TEXT("ocean"),MirrorWidth,MirrorHeight);
            bSeen[Plane]=true;
        }
    }
};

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
    if(Planar) Planar->Update(*this,Player,DeltaSeconds,bOptimizeRendering);
}
