#pragma once
#include "Graphics.h"

namespace RivWay::Graphics
{
// The four geometry ranges still fit the existing cloud profile. Custom
// and GPU preferences stay local to this device in GameUserSettings.ini.
enum Profile : int { Custom=Count, ProfileCount };
enum Option : int { Distance, Shadows, Filter, Water, SceneScale, AA, Reflex, FrameGeneration, OptionCount };
enum FilterAA : int { TAA, TSR, DLSS };
inline constexpr int ScreenPercent[]={100,90,80,75,67,60,50};
inline constexpr int FilterSamples[]={4,8,16};
inline constexpr int ScaleCount=int(sizeof(ScreenPercent)/sizeof(*ScreenPercent));
// Append to the persisted scale IDs. Fixed 100..50 percent retain their IDs.
inline constexpr int AdaptiveScale=ScaleCount;
// Local scene sharpness. Never run a sharpening pass on the HUD.
inline constexpr int DefaultSharpness=3;
constexpr int ClampSharpness(int value) { return value<0 ? 0 : value>10 ? 10 : value; }
constexpr float Sharpness(int step) { return .08f*ClampSharpness(step); }

// History uses the final output dimensions. It never changes the number
// of scene or UI pixels. A double-width history costs four times as many
// texels. Prefer a 1:1 history on lower presets or small adapters.
constexpr int HistoryPercent(int quality,bool optimize,unsigned int memoryMiB)
{
    return optimize && (quality<High || (memoryMiB>0 && memoryMiB<6144)) ? 100 : 200;
}

// In the optional 60 FPS mode keep the history at output resolution
// above 1080p ultrawide. At 1440p a 2x history alone is 14.7 M samples.
constexpr int AdaptiveFloor(int width,int height)
{
    return width>0 && height>0 && static_cast<long long>(width)*height>2560*1080 ? 60 : 75;
}

constexpr int Wrap(int value,int step,int count) { return (value+step%count+count)%count; }
constexpr int InRange(int value,int count,int fallback)
{
    return value>=0 && value<count ? value : fallback;
}
// A barely visible road user shouldn't render the complete cabin, brakes
// and tyre lettering through the full valley. Keep the driver's model and
// the world draw distance separate from the other cars' screen-size LODs.
// The 2x chain retains the complete body until it occupies ~13% of the view.
constexpr int TrafficDetail(int quality,bool optimize)
{
    return optimize && quality>=High ? int(Medium) : quality;
}


// Early game-user settings may contain a DPI-virtualized desktop (2048 x
// 1152 on a 1440p display at 125%) or that same window minus its chrome.
// Preserve deliberate smaller windows and exclusive-fullscreen choices.
constexpr bool ScaledDesktop(int w,int h,int width,int height,int dpi)
{
    if(dpi<=96 || dpi>768 || width<=0 || height<=0) return false;
    const int logicalW=(width*96+dpi/2)/dpi, logicalH=(height*96+dpi/2)/dpi;
    return w>=logicalW-1 && w<=logicalW+1 && h>=logicalH-96 && h<=logicalH+1;
}

struct Support
{
    bool reflex=false,boost=false,dlss=false,frames=false;
    float quality=0.f;
    bool adaptive=false;
};
struct Options
{
    int distance=Initial,shadows=High,filter=2,water=1,scale=0,aa=TSR,reflex=1,frames=0;

    static constexpr Options Preset(int level)
    {
        const int quality=InRange(level,Count,Initial);
        return {quality,quality,quality>=High ? 2 : quality,quality==Low ? 0 : quality==Ultra ? 2 : 1,
                0,TSR,1,0};
    }
    constexpr int ScaleChoices(const Support& device) const
    {
        return ScaleCount+int(device.adaptive && aa==TSR);
    }
    constexpr bool Adaptive(const Support& device) const
    {
        return device.adaptive && aa==TSR && scale==AdaptiveScale;
    }
    constexpr void Validate(const Support& device)
    {
        distance=InRange(distance,Count,Initial);
        shadows=InRange(shadows,Count,High);
        filter=InRange(filter,3,2);
        water=InRange(water,3,1);
        aa=InRange(aa,device.dlss ? 3 : 2,TSR);
        scale=InRange(scale,ScaleChoices(device),0);
        reflex=device.reflex ? InRange(reflex,device.boost ? 3 : 2,1) : 0;
        frames=device.frames && device.reflex && frames==1 ? 1 : 0;
        if(frames && !reflex) reflex=1;
    }
    constexpr bool Enabled(int row,const Support& device) const
    {
        if(row==SceneScale && aa==DLSS) return false;
        if(row==Reflex) return device.reflex;
        if(row==FrameGeneration) return device.frames && device.reflex;
        return row>=0 && row<OptionCount;
    }
    constexpr float Percent(const Support& device) const
    {
        if(aa==DLSS && device.dlss) return device.quality;
        return float(ScreenPercent[InRange(scale,ScaleCount,0)]);
    }
    constexpr bool Adjust(int row,int step,const Support& device)
    {
        if(!Enabled(row,device) || !step) return false;
        switch(row)
        {
            case Distance: distance=Wrap(distance,step,Count); break;
            case Shadows: shadows=Wrap(shadows,step,Count); break;
            case Filter: filter=Wrap(filter,step,3); break;
            case Water: water=Wrap(water,step,3); break;
            case SceneScale: scale=Wrap(scale,-step,ScaleChoices(device)); break;
            case AA: aa=Wrap(aa,step,device.dlss ? 3 : 2); break;
            case Reflex:
                reflex=Wrap(reflex,step,device.boost ? 3 : 2);
                if(!reflex) frames=0;
                break;
            case FrameGeneration: frames=1-frames; break;
            default: return false;
        }
        Validate(device);
        return true;
    }
};

struct Setup
{
    bool custom=false,edited=false;
    Support gpu;
    Options manual;
    constexpr int Mode(int standard) const { return custom ? int(Custom) : standard; }
    constexpr Options Active(int standard) const
    {
        auto o=custom && edited ? manual : Options::Preset(standard);
        o.Validate(gpu);
        return o;
    }
    constexpr void SelectProfile(int& standard,int next)
    {
        if(next==Custom)
        {
            if(!edited) manual=Active(standard);
            edited=custom=true;
        }
        else if(Valid(next))
        {
            standard=next;
            custom=false;
        }
    }
    constexpr bool Change(int standard,int row,int step)
    {
        auto desired=Active(standard);
        if(!desired.Adjust(row,step,gpu)) return false;
        manual=desired;
        custom=edited=true;
        return true;
    }
};
}
