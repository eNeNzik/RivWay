#include "PadGameMode.h"
#include "Terrain.h"
#include "DriveLight.h"
#include "WaterSight.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureCube.h"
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
constexpr double MirrorRatio=8./5.;
enum EPlane { OceanPlane, LakePlane, RiverPlane, NoPlane };
}

void ARivPad::BuildSky(UStaticMesh* Shape)
{
    auto* SkyLight=FindComponentByClass<USkyLightComponent>();
    if(SkyLight && !FParse::Param(FCommandLine::Get(),TEXT("RivWayCapturedSky")))
    {
        ClearSky=LoadObject<UTextureCube>(nullptr,TEXT("/Game/World/Lighting/Env_Clear.Env_Clear"));
        CloudSky=LoadObject<UTextureCube>(nullptr,TEXT("/Game/World/Lighting/Env_Cloud.Env_Cloud"));
        if(ClearSky.IsValid() && CloudSky.IsValid())
        {
            SkyLight->SourceType=SLS_SpecifiedCubemap;
            // Linear HDR probes have a darker lower hemisphere than the
            // former unbounded scene capture, especially in shaded cuts.
            SkyLight->SetIntensity(1.298f);
            SkyLight->SetCubemapBlend(ClearSky.Get(),CloudSky.Get(),0.f);
            UE_LOG(LogTemp,Display,TEXT("RivWay HDRI | clear=%d cloud=%d probe=%d"),
                ClearSky->GetSizeX(),CloudSky->GetSizeX(),SkyLight->CubemapResolution);
        }
        else UE_LOG(LogTemp,Warning,TEXT("RivWay HDRI missing, using scene capture"));
    }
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
    SkyMaterial=Dome;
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
    int32 Width=0;
    double Elapsed=1.;
    FVector LastEye=FVector::ZeroVector;
    FVector LastDir=FVector::ZeroVector;
    bool bDisabled=FParse::Param(FCommandLine::Get(),TEXT("RivWayNoMirrors")) || !FApp::CanEverRender();
    bool bSeen[NoPlane]{};
    bool bMeasure=FParse::Param(FCommandLine::Get(),TEXT("RivWayPlaneLog"));
    bool bEconomy=false;
    double Area=0.,Strength=0.,LastStrength=-1.,ProbeAspect=0.,NearestWater=0.;
    double LastFov=-1.,CheckIn=0.;
    FVector ProbeEye=FVector::ZeroVector,ProbeDir=FVector::ZeroVector;
    EPlane Checked=NoPlane;
    double ProbeFov=-1.;

    bool Exposed(EPlane Body,const FVector& Eye,const FVector& Look,double Fov,double Aspect,float Dt,RivWay::Point Bend)
    {
        if(Body==NoPlane) return false;
        if(!bEconomy || FMath::Abs(Look.Z)>.61)
        {
            NearestWater=0.;
            Strength=Area=1.;
            Checked=NoPlane;
            return true;
        }
        CheckIn-=Dt;
        const double ProbeRadius=NearestWater>193. ? 950. : NearestWater>81. ? 580. : 384.;
        if(Body==Checked && FMath::Abs(Aspect-ProbeAspect)<.005 && (Eye-ProbeEye).SizeSquared()<ProbeRadius*ProbeRadius && Look.Dot(ProbeDir)>.9988 &&
           FMath::Abs(Fov-ProbeFov)<1. && (CheckIn>0. ||
           ((Eye-ProbeEye).SizeSquared()<.5 && Look.Dot(ProbeDir)>.999999))) return Strength>0.;
        const auto Unit=Look.GetSafeNormal2D();
        const double Half=FMath::DegreesToRadians(Fov*.5);
        const RivWay::Shore::Sight View{{Eye.X*.01,Eye.Y*.01},{Unit.X,Unit.Y},Eye.Z*.01,
                                          Half,FMath::Asin(Look.Z),FMath::Atan(FMath::Tan(Half)/Aspect)};
        using RivWay::Shore::Water;
        const Water Kind=Body==OceanPlane ? Water::Sea : Body==LakePlane ? Water::Reservoir : Water::Stream;
        const auto WaterPixels=View.Project(Kind,Bend);
        Area=WaterPixels.area;
        NearestWater=WaterPixels.nearest;
        Strength=WaterPixels.Strength();
        if(bMeasure)
            UE_LOG(LogTemp,Display,TEXT("RivWay reflection survey surface=%d area=%.5f slit=%.5f distance=%.1f weight=%.3f"),
                   int(Body),Area,WaterPixels.tallest,WaterPixels.nearest,Strength);
        ProbeAspect=Aspect;
        ProbeEye=Eye;
        ProbeDir=Look;
        ProbeFov=Fov;
        Checked=Body;
        CheckIn=.109;
        return Strength>0.;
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
        if(auto* Existing=Lens.Get())
        {
            auto* RT=Existing->TextureTarget.Get();
            if(RT->SizeX!=Width) RT->ResizeTarget(Width,Width*5/8);
            return Existing;
        }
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
        // Small ripples can span multiple captured pixels. Generate the mip
        // chain only when a new reflection is actually rendered.
        Target->bAutoGenerateMips=true;
        Target->Filter=TF_Trilinear;
        Target->MipsSamplerFilter=TF_Bilinear;
        Target->InitCustomFormat(Width,Width*5/8,PF_FloatRGBA,true);
        Target->UpdateResourceImmediate(true);
        C->TextureTarget=Target;
        Lens=C;
        C->RegisterComponent();
        return C;
    }

    void Update(ARivPad& Owner,const APlayerController& PC,float Dt,bool Optimize,int32 Quality)
    {
        if(bDisabled || !PC.PlayerCameraManager) return;
        FVector Eye;
        FRotator View;
        PC.GetPlayerViewPoint(Eye,View);
        const FVector Look=View.Vector();
        const double Fov=PC.PlayerCameraManager->GetFOVAngle();
        int32 W=0,H=0;
        PC.GetViewportSize(W,H);
        const int32 Requested=RivWay::DriveLight::MirrorPixels(Quality,W,Optimize);
        const bool Reconfigure=bEconomy!=Optimize || Requested!=Width;
        if(Reconfigure)
        {
            bEconomy=Optimize;
            Width=Requested;
            Checked=NoPlane;
            if(auto* C=Lens.Get()) C->bAlwaysPersistRenderingState=Optimize;
        }
        RivWay::Point Bend;
        auto Plane=Quality>0 ? Select(Eye,Look,Bend) : NoPlane;
        if(Plane!=NoPlane && !Surface[Plane].IsValid()) Plane=NoPlane;
        const double Aspect=W>0 && H>0 ? double(W)/H : 16./9.;
        if(!Exposed(Plane,Eye,Look,Fov,Aspect,Dt,Bend)) Plane=NoPlane;
        const bool Changed=Active!=Plane || Reconfigure;
        if(Changed && Active!=NoPlane && Surface[Active].IsValid())
            Surface[Active]->SetScalarParameterValue(TEXT("PlaneActive"),0.f);
        Active=Plane;
        if(Plane==NoPlane) return;

        if(!Changed && FMath::Abs(Strength-LastStrength)>.005)
        {
            Surface[Plane]->SetScalarParameterValue(TEXT("PlaneActive"),float(Strength));
            LastStrength=Strength;
        }
        Elapsed+=Dt;
        // Reprojection uses the last captured camera. The water shader
        // keeps rippling between captures even with a perfectly still car.
        const double Moved=(Eye-LastEye).SizeSquared();
        const double Heading=Look.Dot(LastDir);
        const bool Still=Moved<16.*16. && Heading>.99996;
        // The reflected view is reprojected between updates. A metre of
        // parallel travel at 150 m moves the image much less than on a pier.
        const double Far=Optimize ? RivWay::Smooth((NearestWater-38.)/104.) : 0.;
        const double Near=Quality>1 && Area>.093 ? RivWay::Smooth((67.-NearestWater)/42.) : 0.;
        const double Limit=368.+Far*690.-Near*126.;
        const double Cadence=Optimize && Still ? .34 :
            (Quality==1 ? 1./9. : Optimize ? 1./(12.+Near*4.) : 1./(18.+Near*4.))*(1.+Far);
        if(!Changed && Elapsed<Cadence && Heading>.997 && Moved<Limit*Limit && FMath::Abs(Fov-LastFov)<1.5) return;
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
        const double Margin=FMath::Max(1.,MirrorRatio/Aspect);
        const double Half=FMath::DegreesToRadians(Fov*.5);
        const double Tangent=FMath::Clamp(FMath::Tan(Half)*Margin*1.13,.15,7.);
        C->FOVAngle=float(FMath::RadiansToDegrees(2.*FMath::Atan(Tangent)));
        C->LODDistanceFactor=Quality==1 ? 3.1f : Optimize ? (Area<.06 ? 3.45f : 2.65f-float(Near)*.79f) : 1.65f;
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
            Mat->SetScalarParameterValue(TEXT("PlaneActive"),float(Strength));
            LastStrength=Strength;
        }
        if(!bSeen[Plane])
        {
            UE_LOG(LogTemp,Display,TEXT("RivWay planar | surface=%s target=%dx%d"),
                Plane==LakePlane ? TEXT("lake") :
                Plane==RiverPlane ? TEXT("river") : TEXT("ocean"),Width,Width*5/8);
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
    if(Planar) Planar->Update(*this,Player,DeltaSeconds,bOptimizeRendering,ReflectionQuality);
}
