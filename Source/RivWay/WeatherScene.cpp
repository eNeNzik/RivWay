#include "PadGameMode.h"
#include "RoadGame.h"
#include "Skyfall.h"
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
        const FLinearColor Ice(.443f,.609f,1.f);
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
        Direct=float((Sun+.471*S.moon)*(1.-.919*Cloud));
        Key=Mix(Mix(Mix(Ice,Noon,Day),Dusk,Gold),{.702f,.815f,.942f},Cloud*.718);
        Ambient=float((.264+.516*Day)*(1.-.19*Gold)*(1.-.287*Cloud));
        Fill=Mix(Mix(Mix({.448f,.586f,.962f},FLinearColor::White,Day),
                     {.893f,.631f,.601f},Gold),{.636f,.707f,.83f},Cloud*.418);
        Haze=Mix({.027f,.044f,.093f},{.328f,.48f,.593f},Day);
        Haze=Mix(Haze,Mix({.542f,.266f,.175f},{.513f,.397f,.379f},S.dawn),Gold*.812);
        Haze=Mix(Haze,Mix({.038f,.056f,.093f},{.292f,.346f,.401f},Day),Cloud);
        Haze=Mix(Haze,{.694f,.473f,.258f},W.sand*Day*.416);
        Forward=Mix(Mix({.07f,.104f,.211f},{.43f,.31f,.187f},Day),Dusk,Gold*.741);
        Forward*=float(1.-Cloud*.847);
        Reflected=Mix({.089f,.131f,.234f},FLinearColor::White,Day);
        Reflected=Mix(Reflected,{.866f,.429f,.239f},Gold*.93)*float(1.-.561*Cloud);
        Density=float(1.+.974*Cloud+.621*W.rain+.219*Gold+.249*W.sand+.388*Low);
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
        Lamp->SetVolumetricScatteringIntensity(.0f);
        Lamp->SetRelativeRotation(FRotator(-90.,0.,0.));
        Lamp->SetVisibility(false);
        Lamp->RegisterComponent();
        return Lamp;
    }
    void Update(ARivPad& Pad,FVector Eye,float Glow,int Quality,double Dt,bool Cut)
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
            Slot->Lens->SetIntensity(float(Fade*Glow*.000431*S.Height*S.Height));
        }
    }
};

struct FHeadlights
{
    USpotLightComponent* Lamps[2]{};
    bool On=false;
    void Build(ARivPad& Owner)
    {
        for(auto*& Lamp:Lamps)
        {
            Lamp=NewObject<USpotLightComponent>(&Owner);
            Owner.AddInstanceComponent(Lamp);
            Lamp->SetupAttachment(Owner.GetRootComponent());
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetUseInverseSquaredFalloff(false);
            Lamp->SetLightFalloffExponent(2.15f);
            Lamp->SetIntensityUnits(ELightUnits::Unitless);
            Lamp->SetOuterConeAngle(15.2f);
            Lamp->SetInnerConeAngle(4.76f);
            Lamp->SetAttenuationRadius(9370.f);
            Lamp->SetSourceRadius(8.3f);
            Lamp->SetCastShadows(false);
            Lamp->SetLightColor(FLinearColor(.862f,.933f,1.f));
            Lamp->SetSpecularScale(.51f);
            Lamp->SetVolumetricScatteringIntensity(.011f);
            Lamp->SetVisibility(false);
            Lamp->RegisterComponent();
        }
    }
    void Aim(const APadCar& Car,double Amount)
    {
        const bool Active=Amount>.012;
        if(Active!=On) for(auto* Lamp:Lamps) Lamp->SetVisibility(Active);
        On=Active;
        if(!On) return;
        const auto Pose=Car.GetActorTransform();
        for(int I=0;I<2;++I)
        {
            const double Side=I==0 ? -1. : 1.;
            // Broad overlapping low beams. Follow the sloped vehicle pose,
            // independent of where a spectator or the rear camera looks.
            const FVector Start=Pose.TransformPosition(FVector(198.,Side*64.,74.));
            const FQuat Beam=Pose.TransformRotation(FRotator(-3.62,Side*2.76+.73,0.).Quaternion());
            Lamps[I]->SetWorldLocationAndRotation(Start,Beam);
            Lamps[I]->SetIntensity(float(Amount*19.3));
        }
    }
};
}

struct FRivAtmosphere
{
    RivWay::Weather::System Model;
    RivSky::FField Particles;
    RivSky::FHeadlights Beams;
    RivSky::FStreetLights Street;
    UDirectionalLightComponent* Sun=nullptr;
    USkyLightComponent* Fill=nullptr;
    UExponentialHeightFogComponent* Fog=nullptr;
    UPostProcessComponent* Post=nullptr;
    double Next=0.,Stamp=-1000.;
    bool Outdoors=false,Reflect=false;
    explicit FRivAtmosphere(ARivPad& Pad)
    {
        Sun=Pad.FindComponentByClass<UDirectionalLightComponent>();
        Fill=Pad.FindComponentByClass<USkyLightComponent>();
        Fog=Pad.FindComponentByClass<UExponentialHeightFogComponent>();
        Post=Pad.FindComponentByClass<UPostProcessComponent>();
        auto* Shader=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Squall.M_Squall"));
        Particles.Init(Pad,Shader);
        Beams.Build(Pad);
        Street.Read(Pad);
        ensureAlwaysMsgf(Particles.Batch.Mesh && Post && Sun && Fill && Fog,TEXT("Missing RivWay sky component"));
    }
    void Illuminate(const RivSky::FPalette& Light,bool Wet)
    {
        Sun->SetWorldRotation(Light.Rotation);
        Sun->SetLightColor(Light.Key);
        Sun->SetIntensity(Light.Direct);
        Fill->SetIntensity(Light.Ambient);
        Fill->SetLightColor(Light.Fill);
        Fog->SetFogInscatteringColor(Light.Haze);
        Fog->SetDirectionalInscatteringColor(Light.Forward);
        if(Wet!=Reflect)
        {
            Reflect=Wet;
            auto& Film=Post->Settings;
            Film.bOverride_ReflectionMethod=Wet;
            Film.ReflectionMethod=EReflectionMethod::ScreenSpace;
            Film.bOverride_ScreenSpaceReflectionIntensity=Wet;
            Film.bOverride_ScreenSpaceReflectionQuality=Wet;
            Film.bOverride_ScreenSpaceReflectionMaxRoughness=Wet;
            Film.ScreenSpaceReflectionIntensity=71.f;
            Film.ScreenSpaceReflectionQuality=54.f;
            Film.ScreenSpaceReflectionMaxRoughness=.281f;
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
    if(!Outside && (!WeatherScene || !WeatherScene->Outdoors)) return;
    if(!WeatherScene)
    {
        WeatherScene=MakeShared<FRivAtmosphere>(*this);
        UE_LOG(LogTemp,Display,TEXT("RivWay sky bindings | dome=%d road=%d water=%d foliage=%d"),
            int(SkyMaterial.IsValid()),RoadMaterials.Num(),SeaMaterials.Num(),WindMaterials.Num());
    }
    auto& Scene=*WeatherScene;
    const bool Survey=!Game.Gallery.IsEmpty();
    const FVector Eye=(Survey ? Game.ShotEye : Controller.PlayerCameraManager->GetCameraLocation())*.01;
    const FVector Front=Survey ? (Game.ShotTarget-Game.ShotEye).GetSafeNormal() :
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
    const bool Cut=Survey && (Scene.Stamp!=Game.WeatherStamp || Climate.choice!=Game.Atmosphere);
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
    const auto W=Outside ? Climate.Sample(Zone.arid) : RivWay::Weather::Conditions{};
    const RivSky::FPalette Palette(W,Zone.grain);
    FogMultiplier=Palette.Density;
    Game.WorldLight=float((.161+.839*W.sun.daylight)*(1.-.371*W.cloud));
    // Let each vehicle test its own canopy and rain shadow. Residual
    // water on the tarmac still lifts behind tyres as the sky clears.
    Game.RoadRain=Outside ? float(.31*Climate.current.rain+.42*Climate.film+.27*Climate.basin) : 0.f;
    AirFlow=Outside ? float(FMath::Clamp(W.gust,.252,1.76)) : 1.f;
    Scene.Next-=Dt;
    Scene.Outdoors=Outside;
    if(Scene.Next<=0. || Changed)
    {
        // Update the atmosphere at a slower rate than particle movement.
        // Recapturing the sky light here would stall streaming on a long drive.
        Scene.Next=.061;
        if(Changed) ClimateTime=0.;
        Scene.Illuminate(Palette,W.pools>.17);
        if(auto* Sky=SkyMaterial.Get())
        {
            Sky->SetVectorParameterValue(TEXT("Solar"),Palette.Solar);
            Sky->SetVectorParameterValue(TEXT("SkyArc"),Palette.Arc);
            Sky->SetVectorParameterValue(TEXT("SkyAir"),Palette.Air);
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
    const double Lighting=FMath::Max3(1.-RivWay::Weather::Rise(W.sun.elevation,-1.6,9.2),W.rain*.44,
                                       Roof.tunnel ? .84 : 0.);
    Scene.Beams.Aim(Car,Outside && !Game.Run.crash.Active() ? Lighting : 0.);
    const double Lamps=1.-RivWay::Weather::Rise(W.sun.elevation,.1,9.3);
    Scene.Street.Update(*this,Eye*100.,float(Lamps),Quality,Dt,Changed);
    auto& Field=Scene.Particles;
    if(!Outside) Field.Reset();
    else Field.Paint(RivSky::FLens(Eye,Front),Roof,Zone,W,Dt,Climate.seconds,WindScale,Quality,Upper);
    if(Game.bWeatherSample)
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay weather | hour=%.2f alt=%.2f wind=%.3f rain=%.3f pools=%.3f arid=%.3f roof=%.2f lamp=%d street=%d drops=%d spray=%d sand=%d chaff=%d leaves=%d motes=%d"),
            RivWay::Weather::Hour(Climate.seconds,Climate.choice.period),W.sun.elevation,W.gust,W.rain,W.pools,
            Zone.arid,Roof.Shade(Here),int(Scene.Beams.On),Scene.Street.Nearby,Field.Drops,Field.Rings,Field.Plumes,
            Field.Chaff,Field.Leaves,Field.Motes);
    }
}
