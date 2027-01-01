#include "RoadGame.h"
#include "PadGameMode.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMisc.h"

// Drive the actual PlayerController event queue. The test never opens the
// user's save or joins Steam, including when a broken binding is detected.
void FRivGame::CheckInput(APadCar& Car,APlayerController* PC)
{
    using P=ERivPage;
    auto Check=[&](bool Good,const TCHAR* What)
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay input %s %s | page=%d row=%d speed=%.2f"),
            What,Good ? TEXT("PASS") : TEXT("FAIL"),int(Page),Row,Car.State.speed*3.6);
        bCheckOK&=Good;
    };
    const auto Device=FInputDeviceId::CreateFromInternalId(0);
    auto Button=[&](FKey Key,bool Down)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,Device,Key,Down ? IE_Pressed : IE_Released,
            Down ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
    };
    auto Trigger=[&](FKey Key,float Value)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,Device,Key,Value,1.f/60,1,FPlatformTime::Cycles64()));
    };
    const int Step=ReplayFrame++-4;
    if(Step<0) return;
    static const RivWay::Weather::Choice Initial=Atmosphere;
    static const FKey Sequence[]={EKeys::Gamepad_DPad_Down,EKeys::Gamepad_FaceButton_Bottom,
        // Wrap through the two online settings before the radio controls.
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Up,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Bottom,
        EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_DPad_Down,EKeys::Gamepad_DPad_Left,
        EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Down,EKeys::Gamepad_FaceButton_Bottom,
        EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Up,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Bottom,
        EKeys::Gamepad_FaceButton_Right,
        // Continue up through the settings to the graphics page.
        EKeys::Gamepad_DPad_Up,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Up,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_FaceButton_Bottom,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Left,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Left,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Left,EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_Special_Left,EKeys::Gamepad_FaceButton_Top,EKeys::Gamepad_FaceButton_Left,
        EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_RightShoulder,
        EKeys::Gamepad_RightShoulder,EKeys::Gamepad_RightShoulder,EKeys::Q,EKeys::Q,EKeys::Q,
        EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Up,
        EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,EKeys::SpaceBar,
        EKeys::Gamepad_Special_Left,EKeys::Gamepad_FaceButton_Bottom};
    constexpr int End=4*int(UE_ARRAY_COUNT(Sequence));
    if(Step<End)
    {
        if(Step%4==0 || Step%4==2) Button(Sequence[Step/4],Step%4==0);
        if(Step%4==2) switch(Step/4)
        {
            case 0: Check(Home==1 && bPad,TEXT("pad-selection")); break;
            case 1: Check(Page==P::Settings,TEXT("settings")); break;
            case 2: Check(Row==CheckRow,TEXT("pad-validation-row")); break;
            case 3: Check(Row==LobbyRow,TEXT("pad-capacity-row")); break;
            case 4: Check(Row==MusicRow,TEXT("pad-music-row")); break;
            case 5: Check(bRadioPage && Row==0 && Music==RivWay::Radio::Settings{},TEXT("pad-music-open")); break;
            case 6: Check(!Music.enabled,TEXT("pad-music-off")); break;
            case 7: Check(Music.enabled,TEXT("pad-music-on")); break;
            case 8: Check(Row==1,TEXT("pad-music-gain")); break;
            case 9: Check(Music.level==5 && Run.profile.settings.effects==6,TEXT("pad-separate-gains")); break;
            case 10: Check(Music.level==6,TEXT("pad-music-volume-back")); break;
            case 11: Check(Row==2,TEXT("pad-first-track")); break;
            case 12: Check(Music.tracks==(RivWay::Radio::All^1),TEXT("pad-skip-roam")); break;
            case 13: Check(Music.tracks==RivWay::Radio::All,TEXT("pad-enable-roam")); break;
            case 16: Check(Row==RadioRows-1,TEXT("pad-last-track")); break;
            case 17: Check(Music.tracks==(RivWay::Radio::All^(1<<(RivWay::Radio::Count-1))),
                           TEXT("pad-skip-pursuit")); break;
            case 18: Check(Music==RivWay::Radio::Settings{},TEXT("pad-enable-pursuit")); break;
            case 19: Check(Page==P::Settings && !bRadioPage && Row==MusicRow,TEXT("pad-music-back")); break;
            case 20: Check(Row==10,TEXT("shake-row")); break;
            case 21: Check(Row==9,TEXT("bindings-row")); break;
            case 22: Check(Row==8,TEXT("tint-row")); break;
            case 23: Check(Row==7,TEXT("optimization-row")); break;
            case 24: Check(Row==6,TEXT("graphics-row")); break;
            case 25: Check(bGraphicsPage && Row==0,TEXT("pad-graphics")); break;
            case 26: Check(Row==FrontRow,TEXT("pad-weather-row")); break;
            case 27: Check(Atmosphere.forecast==(Initial.forecast+1)%RivWay::Weather::ForecastCount &&
                          Atmosphere.period==Initial.period,TEXT("pad-weather-change")); break;
            case 28: Check(Atmosphere==Initial,TEXT("pad-weather-back")); break;
            case 29: Check(Row==SunRow,TEXT("pad-sun-row")); break;
            case 30: Check(Atmosphere.period==(Initial.period+1)%RivWay::Weather::PeriodCount &&
                           Atmosphere.forecast==Initial.forecast,TEXT("pad-time-change")); break;
            case 31: Check(Atmosphere==Initial,TEXT("pad-time-back")); break;
            case 32: Check(Page==P::Settings && !bGraphicsPage && Row==6,TEXT("pad-graphics-back")); break;
            case 33: Check(Row==5,TEXT("volume-row")); break;
            case 34: Check(Run.profile.settings.effects==5,TEXT("volume-down")); break;
            case 35: case 39: Check(Page==P::Garage,TEXT("back")); break;
            case 36: Check(Page==P::Map,TEXT("map")); break;
            case 37: Check(Atlas.filter==1 && !bInvite,TEXT("next-filter")); break;
            case 38: Check(Atlas.filter==0 && !bLeave,TEXT("all-filter")); break;
            case 40: case 44: Check(Page==P::Friends,TEXT("online-tab")); break;
            case 41: case 43: Check(Page==P::Map,TEXT("map-tab")); break;
            case 42: case 45: Check(Page==P::Garage,TEXT("garage-tab")); break;
            case 47: Check(Home==6,TEXT("seven-rows-wrap")); break;
            case 49: Check(Home==4,TEXT("skip-parked-rows")); break;
            case 50: Check(Page==P::Performance,TEXT("garage-upgrades")); break;
            case 51: Check(Page==P::Garage,TEXT("garage-back")); break;
            case 52: Check(InGarage(),TEXT("space-stays-parked")); break;
            case 53:
                Check(Page==P::Map,TEXT("choose-departure"));
                SelectDestination(LastGarage);
                break;
            case 54: Check(OnRoad(),TEXT("free-drive")); break;
        }
        return;
    }
    const int T=Step-End;
    if(T<121) Trigger(EKeys::Gamepad_RightTriggerAxis,T<60 ? .55f : T<120 ? 1.f : 0.f);
    if(T>=121 && T<=139) Trigger(EKeys::Gamepad_LeftTriggerAxis,T<139 ? .55f : 0.f);
    if(T==60)
    {
        ProbeSpeed=Car.State.speed;
        Check(ProbeSpeed>.4 && ProbeSpeed<4.4,TEXT("half-throttle"));
    }
    if(T==121)
    {
        Check(Car.State.speed>ProbeSpeed*2.35,TEXT("full-throttle"));
        ProbeSpeed=Car.State.speed;
    }
    if(T==140) Check(Car.State.speed<ProbeSpeed-.35 && Car.State.speed>0,TEXT("brake"));
    if(T==141 || T==143) Button(EKeys::Gamepad_Special_Right,T==141);
    if(T==144) Check(Page==P::Pause,TEXT("pause"));
    if(T==145 || T==147) Button(EKeys::Escape,T==145);
    if(T==148) Check(OnRoad() && !bPad,TEXT("keyboard-return"));
    if(T>=150 && T<198)
    {
        static const FKey RoadKeys[]={EKeys::RightMouseButton,EKeys::R,EKeys::Tab,EKeys::RightMouseButton,
            EKeys::Tab,EKeys::F1,EKeys::Escape,EKeys::C,EKeys::C,EKeys::C,EKeys::C,EKeys::F5};
        const int I=(T-150)/4;
        const int Part=(T-150)%4;
        if(Part==0 || Part==2) Button(RoadKeys[I],Part==0);
        if(Part==2)
        {
            if(I<2) Check(OnRoad() && Car.State.speed>0,TEXT("no-right-click-pause-or-reset"));
            if(I==2 || I==3) Check(Page==P::Map && bWorldPaused,TEXT("solo-map"));
            if(I==4) Check(OnRoad(),TEXT("tab-close"));
            if(I==5) Check(Page==P::Help,TEXT("help"));
            if(I>=7 && I<=10) Check(CameraMode==(I-6)%4,TEXT("camera-cycle"));
            if(I==11) Check(Page==P::Developer,TEXT("development-tools"));
        }
    }
    if(T>=199 && T<247)
    {
        static const FKey Extras[]={EKeys::F5,EKeys::F1,EKeys::Enter,EKeys::Z,EKeys::Escape,
            EKeys::Tab,EKeys::End,EKeys::SpaceBar,EKeys::Enter,EKeys::Tab,EKeys::G,EKeys::E};
        const int I=(T-199)/4,Part=(T-199)%4;
        if(Part==0 || Part==2) Button(Extras[I],Part==0);
        if(Part==2)
        {
            if(I==2) Check(bListening && Page==P::Help,TEXT("help-listening"));
            if(I==3) Check(Bound(EKeys::W)==EKeys::Z && Bound(EKeys::Up)==EKeys::Up,TEXT("dual-bind"));
            if(I==7) Check(Page==P::Map && !GPS.Active(),TEXT("space-ignored"));
            if(I==8) Check(Page==P::Map && GPS.Active(),TEXT("enter-pin"));
            if(I==10) Check(OnRoad(),TEXT("g-does-not-enter"));
            if(I==11) Check(InGarage() && !GPS.Active(),TEXT("e-garage"));
        }
    }
    if(T==248 || T==250) Button(EKeys::Tab,T==248);
    if(T==252 || T==254) Button(EKeys::D,T==252);
    if(T==254) Check(Page==P::Map && Atlas.freeAim,TEXT("map-keyboard-cursor"));
    if(T==256 || T==258) Button(EKeys::Left,T==256);
    if(T==258) Check(Page==P::Map && Atlas.freeAim,TEXT("map-arrow-cursor"));
    if(T==260 || T==262) Button(EKeys::V,T==260);
    if(T==264 || T==266) Button(EKeys::Equals,T==264);
    if(T==268 || T==270) Button(EKeys::Enter,T==268);
    if(T==273 || T==278) Button(EKeys::D,T==273);
    if(T==281)
    {
        Check(Page==P::Map && Photo.active && Photo.reveal==1. && Photo.zoom>.8 &&
              Photo.centre.x>770 && Atlas.freeAim && Atlas.settle==0. && !bPickSpawn,TEXT("aerial-inspect"));
    }
    if(T==282 || T==284) Button(EKeys::Escape,T==282);
    if(T==295) Check(Page==P::Map && !Photo.active && Photo.reveal==0. && Atlas.freeAim,
                     TEXT("aerial-restore-cursor"));
    if(T==296 || T==298 || T==310 || T==312)
        Button(EKeys::Gamepad_RightThumbstick,T==296 || T==310);
    if(T==308) Check(Page==P::Map && Photo.active && bPad && Photo.desired==Photo.Fit,
                     TEXT("aerial-pad"));
    if(T==324)
    {
        Check(Page==P::Map && !Photo.active && Photo.reveal==0. && Atlas.freeAim,
              TEXT("aerial-pad-return"));
        Check(!Storage && !Solo && !bInvite && !bLeave,TEXT("isolated"));
        UE_LOG(LogTemp,Display,TEXT("RivWay input test %s"),bCheckOK ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExit(false);
    }
}
