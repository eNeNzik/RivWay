#include "PadGameMode.h"
#include "RoadGame.h"
#include "Skyfall.h"
#include "FleetView.h"
#include "Engine/TextureCube.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace RivSky
{
static FLinearColor Mix(FLinearColor A,FLinearColor B,double Ratio)
{
    return A+(B-A)*float(FMath::Clamp(Ratio,0.,1.));
}
static FLinearColor Channel(FVector Direction)
{
    return FLinearColor(float(Direction.X),float(Direction.Y),float(Direction.Z));
}

// Keep the studio lighting and the Neutral mode free of artistic overrides.
// The lift is small and in scene-linear values, before SDR/HDR output mapping.
static void Colour(FPostProcessSettings& Image,const RivWay::Weather::Conditions& W,int Look)
{
    using namespace RivWay::DriveLight;
    const bool Active=Look!=Neutral;
    Image.bOverride_ColorContrast=Active;
    Image.bOverride_ColorSaturation=Active;
    Image.bOverride_ColorGainShadows=Active;
    Image.bOverride_ColorGainHighlights=Active;
    Image.bOverride_ColorOffsetShadows=Active;
    if(!Active) return;
    const Grade G(W,Look);
    Image.ColorContrast=FVector4(1.,1.,1.,G.contrast);
    Image.ColorSaturation=FVector4(1.,1.,1.,G.saturation);
    Image.ColorGainShadows=FVector4(1.-.55*G.shade,1.,1.+G.shade,1.);
    Image.ColorGainHighlights=FVector4(1.+G.warm,1.+.19*G.warm,1.-G.warm,G.high);
    Image.ColorOffsetShadows=FVector4(.81*G.toe,G.toe,1.15*G.toe,0.);
}

// The main light follows the sun. During civil twilight the diffuse dome
// takes over briefly, so the same shadow maps can follow the moon at night.
struct FPalette
{
    FLinearColor Solar,Arc,Air,Haze,Forward,Reflected,Fill,Key;
    FRotator Rotation;
    float Direct,Ambient,Density;
    explicit FPalette(const RivWay::Weather::Conditions& W,double Farm)
    {
        const auto& S=W.sun;
        const double Day=S.daylight,Gold=S.gold,Cloud=W.cloud;
        const double Low=Farm*Gold*(1.-Cloud);
        const FLinearColor Dusk=Mix({1.f,.369f,.143f},{1.f,.621f,.407f},S.dawn);
        const FLinearColor Noon(1.f,.865f,.715f);
        const FLinearColor Ice(.516f,.693f,1.f);
        Solar=Channel(FRotator(S.elevation,S.azimuth,0.).Vector());
        Arc=FLinearColor(float(Day),float(Gold),float(S.dawn));
        Air=FLinearColor(float(Cloud),float(W.sand),float(W.rain));
        const bool Lunar=S.elevation<-7.;
        const double Altitude=Lunar ? S.moonHeight : FMath::Max(2.62,S.elevation);
        Rotation=FRotator(-Altitude,S.azimuth-(Lunar ? 0. : 180.),0.);
        // A moonlit road still gets directional cues, but very little
        // direct light. Headlamp throw is independent of this exposure.
        const double Height=RivWay::Weather::Rise(S.elevation,-1.7,28.);
        const double Sun=RivWay::Weather::Rise(S.elevation,-5.,.04)*(1.723+3.617*Height);
        // Cool skylight retains dark paint detail at night. Overcast
        // light stays diffuse. Windblown sand selectively absorbs blue.
        const double Screen=1.-.63*W.loft;
        Direct=float((Sun+.708*S.moon)*(1.-.925*Cloud)*Screen);
        Key=Mix(Mix(Mix(Ice,Noon,Day),Dusk,Gold),{.702f,.815f,.942f},Cloud*.718);
        Key=Mix(Key,{1.f,.694f,.405f},.61*W.loft*Day);
        Ambient=float((.607+.664*Day)*(1.-.154*Gold)*(1.-.156*Cloud)*
                      (1.-.223*W.storm-.154*W.loft)+W.flash*(.167+.211*Day));
        Fill=Mix(Mix(Mix({.58f,.721f,.932f},FLinearColor::White,Day),
                     {.893f,.631f,.601f},Gold),{.636f,.707f,.83f},Cloud*.418);
        Fill=Mix(Fill,{1.f,.759f,.524f},W.loft*.71*Day);
        Fill=Mix(Fill,{.611f,.774f,.996f},W.flash*.42);
        Haze=Mix({.029f,.051f,.107f},{.285f,.412f,.539f},Day);
        Haze=Mix(Haze,Mix({.542f,.266f,.175f},{.513f,.397f,.379f},S.dawn),Gold*.812);
        Haze=Mix(Haze,Mix({.038f,.056f,.093f},{.292f,.346f,.401f},Day),Cloud);
        Haze=Mix(Haze,{.694f,.473f,.258f},W.sand*Day*.416);
        Haze=Mix(Haze,Mix({.102f,.085f,.071f},{.549f,.311f,.138f},Day),W.loft*.947);
        Haze=Mix(Haze,Mix({.019f,.034f,.069f},{.15f,.2f,.271f},Day),W.storm*.68);
        Haze+=FLinearColor(.07f,.097f,.18f,0.f)*float(W.flash*(.39+.61*Day));
        Forward=Mix(Mix({.07f,.104f,.211f},{.43f,.31f,.187f},Day),Dusk,Gold*.741);
        Forward*=float(1.-Cloud*.847);
        Reflected=Mix({.115f,.161f,.26f},FLinearColor::White,Day);
        Reflected=Mix(Reflected,{.866f,.429f,.239f},Gold*.93)*float(1.-.561*Cloud);
        Reflected=Mix(Reflected,{.79f,.447f,.205f},W.loft*Day*.757);
        Reflected*=float(1.+.73*W.flash-.27*W.storm);
        // Low-lying airborne matter builds more rapidly than high cloud.
        Density=float(.918+.955*Cloud+.72*W.rain+.253*Gold+.318*W.sand+.388*Low+
                      3.78*W.loft+1.46*W.storm);
    }
};

// All four sets already have real luminaire sockets on their instanced
// meshes. Index the world positions once. Only the nearby bulbs draw, and
// each slot follows its own fixture through a smooth distance fade.
struct FStreetLights
{
    struct Socket
    {
        FVector Bulb;
        float Height=0;
        bool Warm=false;
    };
    struct Active
    {
        USpotLightComponent* Lens=nullptr;
        int Source=INDEX_NONE;
    };
    static FIntPoint Cell(FVector P)
    {
        return {int32(FMath::FloorToInt(P.X/17300.)),int32(FMath::FloorToInt(P.Y/17300.))};
    }
    TArray<Socket> Bulbs;
    TMap<FIntPoint,TArray<int32>> Squares;
    TArray<Active> Pool;
    double UpdateIn=0.;
    float Last=0.f;
    int Nearby=0;
    void Read(ARivPad& Pad)
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> Meshes(&Pad);
        for(auto* Group:Meshes)
        {
            FVector Offset;
            bool Warm=false;
            if(Group->ComponentHasTag(TEXT("StreetLamp"))) Offset=FVector(0.,-321.5,852.);
            else if(Group->ComponentHasTag(TEXT("HighLamp"))) Offset=FVector(0.,-433.5,1097.);
            else if(Group->ComponentHasTag(TEXT("FootLamp"))) { Offset=FVector(0.,0.,417.); Warm=true; }
            else if(Group->ComponentHasTag(TEXT("CivicLamp"))) { Offset=FVector(0.,-98.6,633.); Warm=true; }
            else continue;
            for(int32 I=0;I<Group->GetInstanceCount();++I)
            {
                FTransform Pose;
                if(!Group->GetInstanceTransform(I,Pose,true)) continue;
                const auto Bulb=Pose.TransformPosition(Offset);
                const auto Key=Bulbs.Add({Bulb,float(Offset.Z),Warm});
                Squares.FindOrAdd(Cell(Bulb)).Add(Key);
            }
        }
    }
    static USpotLightComponent* Create(ARivPad& Pad)
    {
        auto* Lamp=NewObject<USpotLightComponent>(&Pad);
        Pad.AddInstanceComponent(Lamp);
        Lamp->SetupAttachment(Pad.GetRootComponent());
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetOuterConeAngle(68.f);
        Lamp->SetInnerConeAngle(25.f);
        Lamp->SetSourceRadius(27.f);
        Lamp->SetSpecularScale(.723f);
        Lamp->SetCastShadows(false);
        Lamp->SetVolumetricScatteringIntensity(.086f);
        Lamp->SetRelativeRotation(FRotator(-90.,0.,0.));
        Lamp->SetVisibility(false);
        Lamp->RegisterComponent();
        return Lamp;
    }
    void Update(ARivPad& Pad,FVector Eye,float Glow,float Scattering,int Quality,double Dt,bool Cut)
    {
        UpdateIn-=Dt;
        if(Last<=.002f && Glow<=.002f) return;
        if(!Cut && UpdateIn>0.) return;
        UpdateIn=.122;
        Last=Glow;
        const auto Tile=Cell(Eye);
        const double Radius=Quality==3 ? 16900. : Quality==2 ? 13900. : Quality==1 ? 10200. : 7630.;
        TArray<int32,TInlineAllocator<32>> Visible;
        if(Glow>.002f) for(int X=-1;X<=1;++X) for(int Y=-1;Y<=1;++Y)
            if(const auto* List=Squares.Find(Tile+FIntPoint(X,Y)))
                for(int32 Key:*List)
                {
                    const auto& S=Bulbs[Key];
                    if(FVector::DistSquared(Eye,S.Bulb)<Radius*Radius) Visible.Add(Key);
                }
        Nearby=Visible.Num();
        for(auto& Slot:Pool) if(Slot.Source>=0 && !Visible.Contains(Slot.Source))
        {
            Slot.Source=INDEX_NONE;
            Slot.Lens->SetVisibility(false);
        }
        for(int Id:Visible)
        {
            const auto& S=Bulbs[Id];
            auto* Slot=Pool.FindByPredicate([&](const Active& A){return A.Source==Id;});
            if(!Slot)
            {
                Slot=Pool.FindByPredicate([](const Active& A){return A.Source<0;});
                if(!Slot) { Slot=&Pool.AddDefaulted_GetRef(); Slot->Lens=Create(Pad); }
                Slot->Source=Id;
                Slot->Lens->SetWorldLocation(S.Bulb);
                Slot->Lens->SetLightColor(S.Warm ? FLinearColor(1.f,.566f,.227f) : FLinearColor(1.f,.842f,.631f));
                Slot->Lens->SetAttenuationRadius(S.Height*2.64f);
                Slot->Lens->SetVisibility(true);
            }
            const double Fade=RivWay::Smooth((Radius-FVector::Distance(Eye,S.Bulb))/(.319*Radius));
            Slot->Lens->SetVolumetricScatteringIntensity(Scattering);
            Slot->Lens->SetIntensity(float(Fade*Glow*.000431*S.Height*S.Height));
        }
    }
};

struct FHeadlights
{
    USpotLightComponent* Lamps[2]{};
    USpotLightComponent* Passing[4]{};
    FVector Source=FVector::ZeroVector,Axis=FVector::ZeroVector;
    bool On=false,Anchored=false;
    int Nearby=0;

    static USpotLightComponent* Projector(ARivPad& Owner,bool Close)
    {
        auto* Lamp=NewObject<USpotLightComponent>(&Owner);
        Owner.AddInstanceComponent(Lamp);
        Lamp->SetupAttachment(Owner.GetRootComponent());
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetLightFalloffExponent(Close ? 3.14f : 2.63f);
        Lamp->SetIntensityUnits(ELightUnits::Unitless);
        Lamp->SetOuterConeAngle(Close ? 14.6f : 18.5f);
        Lamp->SetInnerConeAngle(Close ? 5.85f : 7.31f);
        Lamp->SetAttenuationRadius(Close ? 9880.f : 4750.f);
        Lamp->SetSourceRadius(Close ? 9.1f : 22.f);
        Lamp->SetCastShadows(false);
        Lamp->SetLightColor(FLinearColor(.875f,.943f,1.f));
        Lamp->SetSpecularScale(Close ? .45f : .33f);
        Lamp->SetVisibility(false);
        Lamp->RegisterComponent();
        return Lamp;
    }
    void Build(ARivPad& Owner)
    {
        for(auto*& Lamp:Lamps) Lamp=Projector(Owner,true);
    }
    void Aim(const APadCar& Car,double Amount,const RivWay::DriveLight::Scatter& Air,double Rain)
    {
        const bool Active=Amount>.012;
        if(Active!=On) for(auto* Lamp:Lamps) Lamp->SetVisibility(Active);
        On=Active;
        Anchored=false;
        if(!On) return;
        FVector Origin[2];
        FQuat Rotation;
        const auto& Fleet=Car.Game->Visuals;
        Anchored=Fleet && Fleet->Headlamps(0,Origin[0],Origin[1],Rotation);
        if(!Anchored)
        {
            const auto Pose=Car.GetActorTransform();
            Rotation=Pose.GetRotation();
            for(int I=0;I<2;++I)
                Origin[I]=Pose.TransformPosition(FVector(198.,I ? 64. : -64.,74.));
        }
        Source=(Origin[0]+Origin[1])*.5;
        Axis=Rotation.GetForwardVector()*Amount;
        // Start in front of the lens. The two optical axes overlap at distance
        // with a little extra throw on the shoulder, independent of the camera.
        for(int I=0;I<2;++I)
        {
            const double Side=I==0 ? -1. : 1.;
            const FVector Start=Origin[I]+Rotation.GetForwardVector()*9.;
            const FQuat Beam=Rotation*FRotator(-4.15+.46*Side,Side*2.35+.59,0.).Quaternion();
            Lamps[I]->SetWorldLocationAndRotation(Start,Beam);
            Lamps[I]->SetIntensity(float(Amount*(33.8+8.2*Rain)));
            Lamps[I]->SetVolumetricScatteringIntensity(float(Air.beam));
        }
    }
    void Traffic(ARivPad& Pad,const FRivGame& Game,const FVector& Eye,double Amount,
                 const RivWay::DriveLight::Scatter& Air,int Quality)
    {
        // A shorter shared cone per visible vehicle. Work from the live poses
        // of bots and the online peer, without spawning one light per car.
        const int Budget=Amount<.012 || !Game.Visuals ? 0 : Quality==3 ? 4 : Quality==2 ? 3 : Quality==1 ? 2 : 0;
        struct FPair { FVector Position; FQuat Basis; double Weight; };
        FPair Picks[4]{};
        Nearby=0;
        if(Budget>0) for(int I=1;I<=RivWay::BotCount+1;++I)
        {
            if(I<=RivWay::BotCount && Game.Run.bots[I-1].Retained()) continue;
            FVector L,R;
            FQuat Basis;
            if(!Game.Visuals->Headlamps(I,L,R,Basis)) continue;
            const FVector Position=.5*(L+R)+Basis.GetForwardVector()*26.;
            const double Distance=FVector::DistSquared(Position,Eye);
            if(Distance>=6810.*6810.) continue;
            const double Weight=1.-RivWay::Weather::Rise(FMath::Sqrt(Distance),2150.,6810.);
            int Slot=Nearby;
            while(Slot>0 && Picks[Slot-1].Weight<Weight) --Slot;
            if(Slot>=Budget) continue;
            Nearby=FMath::Min(Budget,Nearby+1);
            for(int J=Nearby-1;J>Slot;--J) Picks[J]=Picks[J-1];
            Picks[Slot]={Position,Basis,Weight};
        }
        for(int I=0;I<4;++I)
        {
            auto*& Light=Passing[I];
            if(I>=Nearby)
            {
                if(Light && Light->IsVisible()) Light->SetVisibility(false);
                continue;
            }
            if(!Light) Light=Projector(Pad,false);
            const auto& Pair=Picks[I];
            Light->SetWorldLocationAndRotation(Pair.Position,Pair.Basis*FRotator(-4.2,.76,0.).Quaternion());
            Light->SetIntensity(float(Amount*Pair.Weight*27.));
            Light->SetVolumetricScatteringIntensity(float(Air.beam*.36));
            if(!Light->IsVisible()) Light->SetVisibility(true);
        }
    }
};
}

struct FRivAtmosphere
{
    RivWay::Weather::System Model;
    RivWay::Weather::Thunder Echo;
    RivSky::FField Particles;
    RivSky::FHeadlights Beams;
    RivSky::FStreetLights Street;
    UDirectionalLightComponent* Sun=nullptr;
    USkyLightComponent* Fill=nullptr;
    UExponentialHeightFogComponent* Fog=nullptr;
    UPostProcessComponent* Post=nullptr;
    UMaterialInstanceDynamic* Airborne=nullptr;
    double Next=0.,Stamp=-1000.;
    bool Outdoors=false;
    int ReflectionLevel=0;
    explicit FRivAtmosphere(ARivPad& Pad)
    {
        Sun=Pad.FindComponentByClass<UDirectionalLightComponent>();
        Fill=Pad.FindComponentByClass<USkyLightComponent>();
        Fog=Pad.FindComponentByClass<UExponentialHeightFogComponent>();
        Post=Pad.FindComponentByClass<UPostProcessComponent>();
        auto* Shader=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Squall.M_Squall"));
        Particles.Init(Pad,Shader);
        if(Particles.Batch.Mesh) Airborne=Particles.Batch.Mesh->CreateDynamicMaterialInstance(0);
        Beams.Build(Pad);
        Street.Read(Pad);
        ensureAlwaysMsgf(Particles.Batch.Mesh && Post && Sun && Fill && Fog,TEXT("Missing RivWay sky component"));
    }
    void Illuminate(const RivSky::FPalette& Light,const RivWay::DriveLight::Scatter& Scatter,int Reflections)
    {
        Sun->SetWorldRotation(Light.Rotation);
        Sun->SetLightColor(Light.Key);
        Sun->SetIntensity(Light.Direct);
        Sun->ContactShadowCastingIntensity=float(Scatter.contact);
        Sun->SetLightSourceAngle(float(Scatter.angle));
        Sun->SetLightSourceSoftAngle(float(Scatter.penumbra));
        Fog->SetVolumetricFogExtinctionScale(float(Scatter.fog));
        Fog->SetVolumetricFogScatteringDistribution(float(Scatter.phase));
        Fill->SetIntensity(Light.Ambient*(Fill->SourceType==SLS_CapturedScene ? .63f : 1.f));
        Fill->SetLightColor(Light.Fill);
        Fog->SetFogInscatteringColor(Light.Haze);
        Fog->SetDirectionalInscatteringColor(Light.Forward);
        if(Reflections!=ReflectionLevel)
        {
            ReflectionLevel=Reflections;
            const bool Wet=Reflections>0;
            auto& Film=Post->Settings;
            Film.bOverride_ReflectionMethod=Wet;
            Film.ReflectionMethod=EReflectionMethod::ScreenSpace;
            Film.bOverride_ScreenSpaceReflectionIntensity=Wet;
            Film.bOverride_ScreenSpaceReflectionQuality=Wet;
            Film.bOverride_ScreenSpaceReflectionMaxRoughness=Wet;
            // Include the wet perimeter in the roughness fade so the
            // reflected scene doesn't end in a hard line at the waterline.
            Film.ScreenSpaceReflectionIntensity=100.f;
            Film.ScreenSpaceReflectionQuality=Reflections==2 ? 78.f : 54.f;
            Film.ScreenSpaceReflectionMaxRoughness=.387f;
        }
    }
};

void ARivPad::UpdateWeather(const APadCar& Car,const APlayerController& Controller,double Dt,int Quality)
{
    auto& Game=*Car.Game;
    if(!Controller.PlayerCameraManager) return;
    // Stable daytime reference for galleries that measure unrelated assets.
    const bool Fixed=(Game.bDemo || Game.bCheck || Game.bCapture) && !Game.bWeatherReview;
    const bool Outside=!Game.InGarage() && !Fixed;
    Game.ThunderSound=0.f;
    if(!Outside) Game.RainSound=Game.WindSound=Game.SandSound=Game.TunnelSound=0.f;
    const int Look=Game.InGarage() ? int(RivWay::DriveLight::Neutral) : Game.ColourLook;
    if(!Outside && (!WeatherScene || !WeatherScene->Outdoors))
    {
        RivSky::Colour(SceneFilm->Settings,{},Look);
        return;
    }
    if(!WeatherScene)
    {
        WeatherScene=MakeShared<FRivAtmosphere>(*this);
        UE_LOG(LogTemp,Display,TEXT("RivWay sky bindings | dome=%d road=%d water=%d foliage=%d"),
            int(SkyMaterial.IsValid()),RoadMaterials.Num(),SeaMaterials.Num(),WindMaterials.Num());
    }
    auto& Scene=*WeatherScene;
    const bool Shot=Game.UsesShotCamera();
    const FVector Eye=(Shot ? Game.ShotEye : Controller.PlayerCameraManager->GetCameraLocation())*.01;
    const FVector Front=Shot ? (Game.ShotTarget-Game.ShotEye).GetSafeNormal() :
        Controller.PlayerCameraManager->GetCameraRotation().Vector();
    const RivWay::Point Driver{Car.State.x,Car.State.y};
    const RivWay::Point Camera{Eye.X,Eye.Y};
    const bool Local=(Camera-Driver).length()<24.;
    const auto Here=Local ? Driver : Camera;
    const bool Upper=Local ? Car.State.mainRoad : RivWay::Nearest(Here).main();
    const RivWay::Weather::Habitat Zone(Here);
    const RivWay::Weather::Cover Roof(Here,Upper);
    auto& Climate=Scene.Model;
    Dt=Game.bWorldPaused || !Outside ? 0. : Game.bDemo ? 1./60. : FMath::Clamp(Dt,0.,.16);
    const bool Cut=!Game.Gallery.IsEmpty() && (Scene.Stamp!=Game.WeatherStamp || Climate.choice!=Game.Atmosphere);
    const bool Changed=Outside!=Scene.Outdoors || Cut || Climate.choice!=Game.Atmosphere;
    if(Outside)
    {
        if(Cut)
        {
            Climate.Reset(Game.WeatherStamp,Game.Atmosphere);
            Scene.Stamp=Game.WeatherStamp;
            Scene.Particles.Reset();
        }
        Climate.Advance(Dt,Game.Atmosphere);
    }
    auto W=Outside ? Climate.Sample(Zone.arid) : RivWay::Weather::Conditions{};
    if(WindScale<=0.f) W.loft=W.sand=0.;
    const RivSky::FPalette Palette(W,Zone.grain);
    const RivWay::DriveLight::Scatter Scatter(W);
    RivSky::Colour(SceneFilm->Settings,W,Look);
    FogMultiplier=Palette.Density;
    Game.WorldLight=float((.225+.775*W.sun.daylight)*(1.-.371*W.cloud)*(1.-.223*W.storm-.277*W.loft)
                          +.18*W.flash);
    // Let each vehicle test its own canopy and rain shadow. Residual
    // water on the tarmac still lifts behind tyres as the sky clears.
    Game.FallingRain=Outside ? float(Climate.current.rain) : 0.f;
    Game.StandingWater=float(W.pools);
    Game.RoadRain=Outside ? float(.31*Climate.current.rain+.42*Climate.film+.27*Climate.basin) : 0.f;
    const float Exposure=Outside ? float(1.-Roof.Shade(Here)) : 0.f;
    Game.RainSound=Exposure*float(W.rain);
    Game.WindSound=Exposure*float(RivWay::Weather::Rise(W.gust,.51,1.84));
    Game.SandSound=Exposure*float(.547*W.sand+.453*W.loft);
    if(Changed) Scene.Echo={};
    Game.ThunderSound=float(Scene.Echo.Advance(Climate.seconds,Dt,W)*RivWay::Weather::RainShare(Zone.arid))*
                      (.367f+.633f*Exposure);
    Game.TunnelSound=Outside && Roof.tunnel ? 1.f : 0.f;
    AirFlow=Outside ? float(FMath::Clamp(W.gust,.252,1.76)) : 1.f;
    Scene.Next-=Dt;
    Scene.Outdoors=Outside;
    if(Scene.Next<=0. || Changed || W.flash>.003)
    {
        // Update the atmosphere at a slower rate than particle movement.
        // Recapturing the sky light here would stall streaming on a long drive.
        Scene.Next=.061;
        if(Changed) ClimateTime=0.;
        Scene.Illuminate(Palette,Scatter,W.pools>.17 ? ReflectionQuality : 0);
        if(ClearSky.IsValid() && CloudSky.IsValid())
            Scene.Fill->SetCubemapBlend(ClearSky.Get(),CloudSky.Get(),float(Scatter.skyMix));
        if(auto* Sky=SkyMaterial.Get())
        {
            Sky->SetVectorParameterValue(TEXT("Solar"),Palette.Solar);
            Sky->SetVectorParameterValue(TEXT("SkyArc"),Palette.Arc);
            Sky->SetVectorParameterValue(TEXT("SkyAir"),Palette.Air);
            Sky->SetVectorParameterValue(TEXT("WeatherCell"),
                FLinearColor(float(W.loft),float(W.storm),float(W.flash)));
            Sky->SetScalarParameterValue(TEXT("FlashBearing"),float(W.bearing));
        }
        const FLinearColor Road(float(W.wet),float(W.pools),float(W.rain));
        for(auto& Surface:RoadMaterials) if(auto* Mat=Surface.Get())
        {
            Mat->SetVectorParameterValue(TEXT("WetRoad"),Road);
            Mat->SetVectorParameterValue(TEXT("SkySheen"),Palette.Reflected);
            Mat->SetVectorParameterValue(TEXT("Solar"),Palette.Solar);
        }
        const FLinearColor Sea(float(W.sun.daylight),float(W.rain),AirFlow);
        for(auto& Surface:SeaMaterials) if(auto* Mat=Surface.Get())
        {
            Mat->SetVectorParameterValue(TEXT("SeaWeather"),Sea);
            Mat->SetVectorParameterValue(TEXT("SkySheen"),Palette.Reflected);
        }
        const float Sway=FMath::Clamp(WindScale*(.387f+.613f*AirFlow),0.f,1.65f);
        for(auto& Surface:WindMaterials) if(auto* Mat=Surface.Get())
            Mat->SetScalarParameterValue(TEXT("WindStrength"),Sway);
    }
    if(auto* Sky=SkyMaterial.Get())
        Sky->SetVectorParameterValue(TEXT("AirTime"),FLinearColor(float(Climate.drift),Outside ? 1.f : 0.f,0.f));
    if(W.rain>.007 && W.pools>.003)
        for(auto& Surface:RoadMaterials) if(auto* Mat=Surface.Get())
            Mat->SetScalarParameterValue(TEXT("StormClock"),float(Climate.seconds));
    const double Lighting=FMath::Max3(1.-RivWay::Weather::Rise(W.sun.elevation,-1.6,9.2),W.rain*.44+W.storm*.265,
                                       Roof.tunnel ? .84 : W.loft*.726);
    const bool WasOn=Scene.Beams.On;
    Scene.Beams.Aim(Car,Outside && !Game.Run.crash.Active() ? Lighting : 0.,Scatter,W.rain);
    if(WasOn || Scene.Beams.On)
        for(auto& Surface:RoadMaterials) if(auto* Mat=Surface.Get())
        {
            // Retroreflection depends on the distance between the light and
            // the eye. Send the actual emitter, not a camera-centred decal.
            Mat->SetVectorParameterValue(TEXT("ProjectorSource"),RivSky::Channel(Scene.Beams.Source));
            Mat->SetVectorParameterValue(TEXT("ProjectorAxis"),
                RivSky::Channel(Scene.Beams.On ? Scene.Beams.Axis : FVector::ZeroVector));
        }
    Scene.Beams.Traffic(*this,Game,Eye*100.,Outside ? Lighting : 0.,Scatter,Quality);
    const double Lamps=1.-RivWay::Weather::Rise(W.sun.elevation,.1,9.3);
    Scene.Street.Update(*this,Eye*100.,float(Lamps),float(Scatter.street),Quality,Dt,Changed);
    auto& Field=Scene.Particles;
    if(Scene.Airborne && Outside) Scene.Airborne->SetScalarParameterValue(TEXT("SquallClock"),float(Climate.seconds));
    Field.LowBeam(Scene.Beams.Source,Scene.Beams.On ? Scene.Beams.Axis : FVector::ZeroVector);
    if(!Outside) Field.Reset();
    else Field.Paint(RivSky::FLens(Eye,Front),Roof,Zone,W,Dt,Climate.seconds,WindScale,Quality,Upper);
    if(Game.bWeatherSample)
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay front | mode=%d cloud=%.3f storm=%.3f loft=%.3f flash=%.3f fog=%.3f mist=%d grit=%d"),
            Climate.choice.forecast,W.cloud,W.storm,W.loft,W.flash,Palette.Density,Field.Mist,Field.Grit);
        UE_LOG(LogTemp,Display,TEXT("RivWay lighting | blend=%.3f sun=%.2f soft=%.2f fog=%.3f sockets=%d intensity=%.2f beam=%.3f traffic=%d grade=%d"),
            Scatter.skyMix,Scatter.angle,Scatter.penumbra,Scatter.fog,int(Scene.Beams.Anchored),
            Scene.Beams.On ? Scene.Beams.Lamps[0]->Intensity : 0.f,Scene.Beams.On ? Scatter.beam : 0.,
            Scene.Beams.Nearby,Look);
        UE_LOG(LogTemp,Display,TEXT("RivWay weather | hour=%.2f alt=%.2f wind=%.3f rain=%.3f pools=%.3f arid=%.3f roof=%.2f lamp=%d street=%d drops=%d spray=%d sand=%d chaff=%d leaves=%d motes=%d"),
            RivWay::Weather::Hour(Climate.seconds,Climate.choice.period),W.sun.elevation,W.gust,W.rain,W.pools,
            Zone.arid,Roof.Shade(Here),int(Scene.Beams.On),Scene.Street.Nearby,Field.Drops,Field.Rings,Field.Plumes,
            Field.Chaff,Field.Leaves,Field.Motes);
    }
}
