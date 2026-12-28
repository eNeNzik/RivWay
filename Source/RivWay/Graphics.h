#pragma once

namespace RivWay::Graphics
{
enum Quality : int { Low, Medium, High, Ultra, Count };

constexpr bool Valid(int level) { return level>=Low && level<Count; }
constexpr int Initial=High;
constexpr bool GroundCover(int level) { return level==High || level==Ultra; }

struct Detail
{
    int factor;
    bool source;

    // Cull limits use centimetres. A zero limit tells UE to use visibility
    // and occlusion alone. Conventional LOD ranges are in world distance.
    constexpr int Visible(int cm) const { return source ? 0 : factor*cm; }
    constexpr float ScreenScale() const { return source ? 0.f : 1.f/factor; }
    constexpr bool InRange(double metres,double base) const { return source || metres<base*factor; }
};

constexpr Detail Select(int value)
{
    switch(value)
    {
        case Medium: return {2,false};
        case High: return {4,false};
        case Ultra: return {1,true};
        default: return {1,false};
    }
}
}
