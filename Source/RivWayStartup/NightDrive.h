#pragma once

#include "CoreMinimal.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateResourceHandle.h"
#include "Widgets/SLeafWidget.h"

// One untextured Slate batch. No world, font cache or content streaming needed
// while the game thread is busy building the island.
namespace RivWayStartup
{
using V = FVector2f;
using C = FColor;

struct FNightDrive
{
    const FSlateRenderTransform& Transform;
    V Scale;
    float Time;
    TArray<FSlateVertex> Vertices;
    TArray<SlateIndex> Indices;

    void Vertex(V P,C Color)
    {
        Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform,P*Scale,V::ZeroVector,Color));
    }

    // Start and end cross sections of a strip, in a 1280 x 720 design space.
    void Strip(V A,V B,V D,V E,C Start,C End)
    {
        const int32 I=Vertices.Num();
        Vertex(A,Start); Vertex(B,Start); Vertex(D,End); Vertex(E,End);
        Indices.Append({SlateIndex(I),SlateIndex(I+1),SlateIndex(I+2),
                        SlateIndex(I+2),SlateIndex(I+1),SlateIndex(I+3)});
    }

    void Band(float Y,float Bottom,C TopColor,C BottomColor)
    {
        Strip({0,Y},{1280,Y},{0,Bottom},{1280,Bottom},TopColor,BottomColor);
    }

    void Glow(V Center,V Radius,C Color,bool Solid=false)
    {
        const C Edge(Color.R,Color.G,Color.B,Solid ? Color.A : 0);
        const int32 First=Vertices.Num();
        Vertex(Center,Color);
        for(int32 I=0; I<=48; ++I)
        {
            const float A=I*(2.f*UE_PI/48);
            Vertex(Center+V(FMath::Cos(A),FMath::Sin(A))*Radius,Edge);
            if(I) Indices.Append({SlateIndex(First),SlateIndex(First+I),SlateIndex(First+I+1)});
        }
    }

    void Valley()
    {
        Band(0,438,C(3,8,22),C(33,72,106));
        Glow({440,444},{750,300},C(23,148,203,176));
        Glow({899,457},{573,242},C(255,128,68,190));
        FRandomStream Random(371);
        for(int32 I=0; I<155; ++I)
        {
            const V P(Random.FRand()*1280,Random.FRand()*323);
            const float R=.45f+Random.FRand();
            const C Star(200,228,255,Random.RandRange(28,145));
            Strip(P,P+V(R,0),P+V(0,R),P+V(R,R),Star,Star);
        }
        const float Aspect=Scale.Y/Scale.X;
        const V Moon(904,326);
        Glow(Moon,{121*Aspect,121},C(255,202,152,82));
        Glow(Moon,{47*Aspect,47},C(255,209,163,96));
        Glow(Moon,{24*Aspect,24},C(255,228,190),true);

        // Successive ridgelines open up towards the bend in the highway.
        for(int32 I=0; I<4; ++I)
        {
            const C Ridge[]={C(44,66,90),C(26,45,68),C(14,29,50),C(6,15,29)};
            V Prev=V::ZeroVector;
            for(int32 X=0; X<=1280; X+=4)
            {
                const float D=FMath::Abs(X-748.f)/680.f;
                const float Peak=155+43*FMath::Sin(X*.021f+I*1.7f)+15*FMath::Sin(X*.062f+I);
                const V P(float(X),415+14.f*I-D*(Peak-21*I)+Random.FRandRange(-4,4));
                if(X) Strip(Prev,P,{Prev.X,470},{P.X,470},Ridge[I],C(6,13,26));
                Prev=P;
            }
        }
        Glow({751,428},{400,47},C(255,173,95,140));
        for(int32 I=0; I<380; ++I)
        {
            const float X=Random.FRand()*1280;
            const V P(X,437-11*FMath::Sin(X*.026f)-Random.FRand()*13);
            const C Light=I%3 ? C(255,186,104,145) : C(155,215,254,178);
            Strip(P,P+V(0,1),P+V(1+Random.FRand()*3,0),P+V(3,1),Light,Light);
        }
    }

    static float Bend(float Z)
    {
        return 750-340*Z+156*Z*Z+86*FMath::Sin(Z*6.f);
    }

    static V Road(float Z,float Lane)
    {
        return {Bend(Z)+Lane*(6+636*Z),438+284*Z};
    }

    void Highway()
    {
        Band(438,720,C(25,40,58),C(2,5,14));
        for(int32 Side : {-1,1})
        {
            const C Neon=Side<0 ? C(16,158,255) : C(255,93,15);
            const C Hot=Side<0 ? C(171,244,255) : C(255,229,153);
            for(int32 I=0; I<100; ++I)
            {
                const float Z=I*.01f, Next=Z+.01f;
                auto Line=[&](float Offset,float Width,C Start,C End)
                {
                    Strip(Road(Z,Side*Offset),Road(Z,Side*(Offset+Width)),
                          Road(Next,Side*Offset),Road(Next,Side*(Offset+Width)),Start,End);
                };
                const C Asphalt(4,10,21);
                Line(0,.84f,Asphalt,Asphalt);
                Line(.80f,.008f,C(136,161,185),C(136,161,185));
                for(int32 J=0; J<3; ++J)
                {
                    // Each headlight streak travels through the bend at a different rate.
                    const float Offset=.44f+J*.16f;
                    auto Pulse=[&](float Depth)
                    {
                        const float Wave=FMath::Sin(9*Depth-(3.5f+J*.6f)*Time+J*3+Side);
                        return .08f+.92f*FMath::Pow(.5f+.5f*Wave,5.f);
                    };
                    auto Tint=[](C Base,float Alpha) { Base.A=uint8(255*Alpha); return Base; };
                    const float A=Pulse(Z), B=Pulse(Next);
                    Line(Offset-.076f,.16f,Tint(Neon,.13f*A),Tint(Neon,.13f*B));
                    Line(Offset-.02f,.05f,Tint(Neon,.34f*A),Tint(Neon,.34f*B));
                    Line(Offset,.011f,Tint(Neon,.38f+.62f*A),Tint(Neon,.38f+.62f*B));
                    Line(Offset+.003f,.005f,Tint(Hot,A),Tint(Hot,B));
                }
            }
        }
        for(int32 I=0; I<20; ++I)
        {
            // Equal spacing along the road projects to accelerating motion on screen.
            const float Depth=I+1-FMath::Frac(Time*3.5f);
            const float A=1/(Depth+.32f), B=1/FMath::Max(1.f,Depth);
            const C Paint(191,221,239,136);
            for(float Z=A; Z<B; Z+=.02f)
            {
                const float Next=FMath::Min(Z+.02f,B);
                Strip(Road(Z,-.012f),Road(Z,.012f),Road(Next,-.012f),Road(Next,.012f),Paint,Paint);
            }
        }
        Glow({750,438},{182,18},C(255,203,150,189));
        Glow({750,438},{86,3},C(255,241,209));
    }

    void Wordmark()
    {
        const float Fit=FMath::Min(Scale.X,Scale.Y);
        auto Point=[&](float X,float Y)
        {
            return V(640,222)+V(X-222-.24f*(Y-34),Y-34)*Fit/Scale;
        };
        // Slanted block lettering. Each stroke is a trapezoid between two baselines.
        auto Enamel=[](float Y)
        {
            return C(uint8(254-30*Y/68),uint8(255-18*Y/68),uint8(255-7*Y/68));
        };
        auto Stroke=[&](float Y,float H,float Left,float Right,float EndLeft,float EndRight)
        {
            Strip(Point(Left,Y),Point(Right,Y),Point(EndLeft,Y+H),Point(EndRight,Y+H),
                  Enamel(Y),Enamel(Y+H));
        };
        Stroke(0,68,0,20,0,20);   Stroke(0,16,19,62,19,74);
        Stroke(16,18,54,74,54,74); Stroke(34,13,19,74,19,62);
        Stroke(46,22,32,57,48,74);
        Stroke(0,68,82,103,82,103);
        Stroke(0,68,110,133,136,151); Stroke(0,68,170,193,149,166);
        Stroke(0,68,209,230,223,244); Stroke(0,68,249,262,241,255);
        Stroke(0,68,259,272,266,280); Stroke(0,68,292,313,277,299);
        Stroke(0,68,333,350,302,323); Stroke(0,68,347,364,374,394);
        Stroke(42,13,323,372,320,377);
        Stroke(0,43,377,401,405,418); Stroke(0,43,434,458,412,426);
        Stroke(41,27,405,426,405,426);
        for(int32 I=0; I<7; ++I)
        {
            const float X=1280-(146-I*13)*Fit/Scale.X;
            const float Y=720-62*Fit/Scale.Y;
            const V P(X,Y), W=V(9,0)*Fit/Scale, D=V(-5,18)*Fit/Scale;
            const float Phase=2*UE_PI*(Time*.80f-I/7.f);
            const C Color(197,233,255,uint8(55+200*FMath::Pow(.5f+.5f*FMath::Cos(Phase),4.f)));
            Strip(P,P+W,P+D,P+D+W,Color,Color);
        }
    }
};

class SNightDrive final : public SLeafWidget
{
    const double Started=FPlatformTime::Seconds();
public:
    SLATE_BEGIN_ARGS(SNightDrive) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) {}
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1280,720); }

    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& Geometry,const FSlateRect&,
        FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
    {
        const V Size(Geometry.GetLocalSize());
        if(Size.X<=0 || Size.Y<=0) return Layer;
        FNightDrive Scene{Geometry.GetAccumulatedRenderTransform(),Size/V(1280,720),
                          float(FPlatformTime::Seconds()-Started),{},{}};
        Scene.Vertices.Reserve(20000);
        Scene.Indices.Reserve(30000);
        Scene.Valley();
        Scene.Highway();
        Scene.Wordmark();
        FSlateDrawElement::MakeCustomVerts(Out,Layer,FSlateResourceHandle(),Scene.Vertices,Scene.Indices,nullptr,0,0);
        return Layer;
    }
};
}
