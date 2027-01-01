#pragma once

#include "CoreMinimal.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateResourceHandle.h"
#include "Widgets/SLeafWidget.h"

// Native-resolution vector layers. No world, font cache or streaming needed
// while the game thread is busy building the island.
namespace RivWayStartup
{
using V = FVector2f;
using C = FColor;

struct FNightDrive
{
    const FSlateRenderTransform& Transform;
    V Scale;
    double Elapsed;
    V Pixel;
    TArray<FSlateVertex> Vertices;
    TArray<SlateIndex> Indices;

    // Use elapsed time only for the one-shot reveal. Every moving layer
    // completes a whole number of turns per loop, including the reflections.
    static constexpr double LoopSeconds=12.;
    const float Loop=float(FMath::Frac(Elapsed/LoopSeconds));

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

    // Custom Slate triangles bypass scene AA. Give silhouettes a one-pixel
    // coverage fringe in physical screen space, including at fractional DPI.
    static C Alpha(C Color,float Coverage)
    {
        Color.A=uint8(FMath::Clamp(Color.A*Coverage+.5f,0.f,255.f));
        return Color;
    }

    void Face(std::initializer_list<V> Points,C Top,C Bottom)
    {
        const int32 N=int32(Points.size());
        const V* P=Points.begin();
        check(N>=3 && N<=16);
        float Min=P[0].Y,Max=Min,Area=0.f;
        V Normals[16];
        for(int32 I=0;I<N;++I)
        {
            const V A=P[I],B=P[(I+1)%N];
            const V D=(B-A)/Pixel;
            Normals[I]=V(D.Y,-D.X)/FMath::Max(.001f,D.Size());
            Area+=(A.X-P[0].X)*(B.Y-P[0].Y)-(A.Y-P[0].Y)*(B.X-P[0].X);
            Min=FMath::Min(Min,A.Y);
            Max=FMath::Max(Max,A.Y);
        }
        const int32 Base=Vertices.Num();
        for(int32 I=0;I<N;++I)
        {
            const float T=(P[I].Y-Min)/FMath::Max(.001f,Max-Min);
            auto Mix=[&](uint8 A,uint8 B) { return uint8(A+(B-A)*T+.5f); };
            const C Color(Mix(Top.R,Bottom.R),Mix(Top.G,Bottom.G),Mix(Top.B,Bottom.B),Mix(Top.A,Bottom.A));
            const V M=(Normals[(I+N-1)%N]+Normals[I])*.5f;
            const V Out=M*((Area<0.f ? -1.14f : 1.14f)/FMath::Max(.25f,M.SizeSquared()));
            Vertex(P[I],Color);
            Vertex(P[I]+Out*Pixel,Alpha(Color,0));
            const int32 A=Base+2*I,B=Base+2*((I+1)%N);
            Indices.Append({SlateIndex(A),SlateIndex(B),SlateIndex(A+1),
                            SlateIndex(A+1),SlateIndex(B),SlateIndex(B+1)});
            if(I>1) Indices.Append({SlateIndex(Base),SlateIndex(A-2),SlateIndex(A)});
        }
    }

    // Taper both sides of a road marking. A narrow stripe gets dimmer at
    // the vanishing point instead of flashing between zero and one pixel.
    void Ribbon(V A,V B,float WidthA,float WidthB,C Start,C End)
    {
        const float Slope=(B.X-A.X)/FMath::Max(.0001f,B.Y-A.Y);
        const float Foot=1.12f*FMath::Sqrt(Pixel.X*Pixel.X+Slope*Slope*Pixel.Y*Pixel.Y);
        const float U=.5f*FMath::Max(0.f,WidthA-Foot), W=.5f*FMath::Max(0.f,WidthB-Foot);
        const C CA=Alpha(Start,FMath::Min(1.f,WidthA/Foot)),CB=Alpha(End,FMath::Min(1.f,WidthB/Foot));
        if(!(CA.A || CB.A)) return;
        if(U>0.f || W>0.f) Strip(A-V(U,0),A+V(U,0),B-V(W,0),B+V(W,0),CA,CB);
        for(float S:{-1.f,1.f})
        {
            const int32 I=Vertices.Num();
            Vertex(A+V(S*U,0),CA); Vertex(A+V(S*(U+Foot),0),Alpha(CA,0));
            Vertex(B+V(S*W,0),CB); Vertex(B+V(S*(W+Foot),0),Alpha(CB,0));
            Indices.Append({SlateIndex(I),SlateIndex(I+1),SlateIndex(I+2),
                            SlateIndex(I+2),SlateIndex(I+1),SlateIndex(I+3)});
        }
    }

    // Each layer remains below the 16-bit Slate index limit even on a
    // wide display. Slate copies the batch before the scratch arrays reset.
    void Submit(FSlateWindowElementList& Out,int32 Layer)
    {
        check(Vertices.Num()<65536);
        FSlateDrawElement::MakeCustomVerts(Out,Layer,FSlateResourceHandle(),Vertices,Indices,nullptr,0,0);
        Vertices.Reset();
        Indices.Reset();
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
        const int32 N=Solid ? 96 : Radius.X<6.f ? 10 : 48;
        for(int32 I=0; I<=N; ++I)
        {
            const float A=I*(2.f*UE_PI/N);
            Vertex(Center+V(FMath::Cos(A),FMath::Sin(A))*Radius,Edge);
            if(I) Indices.Append({SlateIndex(First),SlateIndex(First+I),SlateIndex(First+I+1)});
        }
        if(Solid)
        {
            for(int32 I=0; I<=N; ++I)
            {
                const float A=I*(2.f*UE_PI/N);
                Vertex(Center+V(FMath::Cos(A),FMath::Sin(A))*(Radius+Pixel*1.25f),Alpha(Color,0));
                if(I)
                {
                    const int32 K=First+I,J=K+N+1;
                    Indices.Append({SlateIndex(K),SlateIndex(K+1),SlateIndex(J),
                                    SlateIndex(K+1),SlateIndex(J),SlateIndex(J+1)});
                }
            }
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
            const float Spark=.83f+.17f*FMath::Sin(Loop*6.f*UE_PI+I*2.14f);
            Glow(P,V(R*Scale.Y/Scale.X,R)*1.4f,Alpha(Star,Spark));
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
            float Detail=0.f;
            for(int32 X=0; X<=1280; X+=2)
            {
                const float D=FMath::Abs(X-748.f)/680.f;
                const float Peak=155+43*FMath::Sin(X*.021f+I*1.7f)+15*FMath::Sin(X*.062f+I);
                Detail=.73f*Detail+Random.FRandRange(-1.35f,1.35f);
                const V P(float(X),415+14.f*I-D*(Peak-21*I)+Detail);
                if(X)
                {
                    const V Feather(0,1.18f*Pixel.Y+.52f*Pixel.X*FMath::Abs(P.Y-Prev.Y));
                    Strip(Prev-Feather,P-Feather,Prev,P,Alpha(Ridge[I],0),Ridge[I]);
                    Strip(Prev,P,{Prev.X,470},{P.X,470},Ridge[I],C(6,13,26));
                }
                Prev=P;
            }
        }
        Glow({751,428},{400,47},C(255,173,95,140));
        for(int32 I=0; I<380; ++I)
        {
            const float X=Random.FRand()*1280;
            const V P(X,437-11*FMath::Sin(X*.026f)-Random.FRand()*13);
            const C Light=I%3 ? C(255,186,104,145) : C(155,215,254,178);
            Glow(P,{1.2f+Random.FRand()*2.7f,1.25f},Light);
            if(I%6==0) Glow(P,{5.7f,3.7f},Alpha(Light,.31f));
        }
    }

    static float Bend(float Z)
    {
        // Keep each tangent continuous when a car crosses the lower edge.
        return Z>1.f ? 536.f+(Z-1.f)*138.f : 750.f-214.f*Z+56.f*FMath::Sin(Z*2.f*UE_PI);
    }

    static V Road(float Z,float Lane)
    {
        return {Bend(Z)+Lane*(6+636*Z),438+284*Z};
    }

    void Highway()
    {
        Band(438,720,C(25,40,58),C(2,5,14));
        // Distant reflected lights break up the flat water below the skyline.
        Glow({904,443},{224,87},C(255,160,99,41));
        FRandomStream Random(119);
        for(int32 I=0;I<270;++I)
        {
            const float Z=Random.FRand();
            const float X=Random.FRand()*1280.f;
            const float Y=439.f+Z*Z*259.f;
            const float K=FMath::Max(0.f,1.f-FMath::Abs(X-904.f)/(58.f+180.f*Z));
            const C Tint=K>0 ? C(255,197,129,65) : C(124,184,241,36);
            const float Pulse=.73f+.27f*FMath::Sin(I*3.4f+Loop*4.f*UE_PI);
            Glow({X,Y},{4.f+32.f*Z,1.3f+Z},Alpha(Tint,(.52f+K)*(1.f-Z)*Pulse));
        }
        constexpr int32 Steps=128;
        // Underlay first so the far lane never cuts off the other's glow.
        for(int32 I=0;I<Steps;++I)
        {
            const float Z=float(I)/Steps,Next=float(I+1)/Steps;
            Strip(Road(Z,-.86f),Road(Z,.86f),Road(Next,-.86f),Road(Next,.86f),
                  C(5,12,25),C(5,12,25));
        }
        for(int32 Side : {-1,1})
        {
            const C Neon=Side<0 ? C(16,158,255) : C(255,93,15);
            const C Hot=Side<0 ? C(171,244,255) : C(255,229,153);
            for(int32 I=0; I<Steps; ++I)
            {
                const float Z=float(I)/Steps,Next=float(I+1)/Steps;
                auto Line=[&](float Offset,float Width,C Start,C End)
                {
                    Ribbon(Road(Z,Side*Offset),Road(Next,Side*Offset),
                           (6.f+636.f*Z)*Width,(6.f+636.f*Next)*Width,Start,End);
                };
                Line(.81f,.007f,C(140,175,205,203),C(140,175,205,203));
                for(int32 J=0; J<3; ++J)
                {
                    const float Offset=.48f+J*.13f;
                    auto Pulse=[&](float Depth)
                    {
                        const float Phase=8.f*Depth+Side*(5+J)*Loop*2.f*UE_PI+J*3.f+Side;
                        return .12f+.88f*FMath::Pow(.5f+.5f*FMath::Sin(Phase),5.f);
                    };
                    const float A=Pulse(Z), B=Pulse(Next);
                    Line(Offset,.19f,Alpha(Neon,.13f*A),Alpha(Neon,.13f*B));
                    Line(Offset,.053f,Alpha(Neon,.36f*A),Alpha(Neon,.36f*B));
                    Line(Offset,.012f,Alpha(Neon,.37f+.63f*A),Alpha(Neon,.37f+.63f*B));
                    Line(Offset,.004f,Alpha(Hot,A),Alpha(Hot,B));
                }
            }
        }
        for(int32 I=0; I<22; ++I)
        {
            const float Depth=I+1-FMath::Frac(Loop*17.f);
            const float A=1.f/(Depth+.36f), B=1.f/FMath::Max(1.f,Depth);
            const C Paint(189,217,243,146);
            for(float Z=A; Z<B; Z+=.0125f)
            {
                const float Next=FMath::Min(Z+.0125f,B);
                Ribbon(Road(Z,0),Road(Next,0),Z*11.f,Next*11.f,Paint,Paint);
            }
        }
        Glow({750,438},{182,18},C(255,203,150,189));
        Glow({750,438},{86,3},C(255,241,209));
    }

    void Coupe(float Z,int32 Side,int32 Variant,bool Police)
    {
        const bool Front=Side<0;
        const float Lane=Side*.266f;
        const V At=Road(Z,Lane);
        // The bend moves the whole car. Scale both axes equally in screen
        // pixels so the roof, wheels and lights stay aligned on every curve.
        const V Aspect=Pixel/FMath::Max(Pixel.X,Pixel.Y);
        const V Unit=Aspect*((6.f+636.f*Z)*.00338f);
        if(At.Y-Unit.Y*58>720.f) return;
        const float Roof=Variant%2 ? -52.f : -48.f;
        auto P=[&](float X,float Y){return At+V(X,Y)*Unit;};
        auto Panel=[&](std::initializer_list<V> Outline,C Color){ Face(Outline,Color,Color); };
        const C Lamps=Front ? C(180,237,255) : C(255,49,30);
        const C GlowColor=Front ? C(60,180,255) : C(255,36,13);
        const float BodyVisibility=FMath::Clamp((Z-.052f)/.038f,0.f,1.f);
        if(BodyVisibility<1.f)
        {
            // Blend distant lights into the full car instead of popping in.
            const float Strength=(1.f-BodyVisibility)*FMath::Clamp((Z-.01f)*20.f,0.f,1.f);
            for(float S:{-1.f,1.f})
                Glow(P(33*S,-20),V(20,12)*Unit+Pixel,Alpha(Lamps,Strength));
            if(BodyVisibility<=0.f) return;
        }
        const int32 FirstBodyVertex=Vertices.Num();
        const C Body[]={C(30,92,159),C(187,56,21),C(82,129,152),C(140,146,162)};
        const C Rim[]={C(121,212,255),C(255,174,81),C(177,235,248),C(241,236,225)};
        const C Paint=Police ? C(18,29,48) : Body[Variant],Highlight=Police ? C(197,221,239) : Rim[Variant];
        const C Tyre(2,5,11),Cut(4,9,18);
        // Reflections and the two headlight pools hug the lane, even when
        // the vehicle body has already moved below the frame.
        for(float S:{-1.f,1.f})
        {
            const float Span=Z*(Front ? .245f : .155f);
            for(int32 J=0;J<8;++J)
            {
                const float A=J/8.f,B=(J+1)/8.f;
                // Keep each beam on the headlamp axis, even in the S-bend.
                const V Source=At+V(S*31.f*Unit.X,0);
                const V Near=Source+V(0,284.f*Span*A),Far=Source+V(0,284.f*Span*B);
                const float Width=Unit.X*(Front ? 26.f : 13.f);
                const float Energy=Front ? .34f : .42f;
                Ribbon(Near,Far,Width*(.7f+A),Width*(.7f+B),
                       Alpha(GlowColor,Energy*(1.f-A)*(1.f-A)),Alpha(GlowColor,Energy*(1.f-B)*(1.f-B)));
            }
            Glow(P(S*31,3),V(26,7)*Unit,Alpha(Lamps,.46f));
        }
        Glow(P(0,-2),V(64,12)*Unit,C(0,2,9,250));
        for(float S:{-1.f,1.f})
        {
            Panel({P(S*48,-21),P(S*34,-21),P(S*35,0),P(S*47,0)},Tyre);
            Panel({P(S*49,-20),P(S*47,-20),P(S*46,-1),P(S*48,-2)},C(36,42,50));
            Panel({P(S*33,-31),P(S*44,-35),P(S*48,-34),P(S*46,-31),P(S*35,-29)},Paint);
        }
        // Long glass canopy with an inset windscreen and reflected sky.
        Face({P(-39,-28),P(-27,Roof+4),P(-20,Roof),P(20,Roof),P(27,Roof+4),P(39,-28)},Highlight,Paint);
        Face({P(-34,-30),P(-25,Roof+6),P(-20,Roof+3),P(20,Roof+3),P(25,Roof+6),P(34,-30)},
             C(32,69,99),C(3,12,26));
        Panel({P(-24,Roof+6),P(-16,Roof+4),P(13,Roof+4),P(-26,-34),P(-31,-33)},C(108,185,240,64));
        Face({P(-49,-21),P(-44,-28),P(-32,-32),P(32,-32),P(44,-28),P(49,-21),
              P(47,-8),P(39,-5),P(-39,-5),P(-47,-8)},Paint,C(7,12,23));
        Face({P(-43,-27),P(-32,-32),P(32,-32),P(43,-27),P(28,-21),P(-28,-21)},Highlight,Paint);
        Panel({P(-31,-30),P(31,-30),P(21,-23),P(-20,-23)},Front ? Paint : Cut);
        Panel({P(-46,-11),P(46,-11),P(43,-6),P(-43,-6)},Tyre);
        Panel({P(-27,-8),P(27,-8),P(32,-5),P(-32,-5)},C(28,48,68));
        Panel({P(-46,-8),P(-21,-6),P(21,-6),P(46,-8),P(40,-4),P(-40,-4)},Cut);
        if(Front)
        {
            Panel({P(-19,-16),P(19,-16),P(24,-8),P(-24,-8)},Tyre);
            Panel({P(-11,-14),P(11,-14),P(9,-13),P(-9,-13)},C(48,68,91));
            Panel({P(-4,-19),P(4,-19),P(0,-17)},Highlight);
        }
        else
        {
            Panel({P(-41,-28),P(41,-28),P(38,-25),P(-38,-25)},Cut);
            Panel({P(-43,-23),P(43,-23),P(35,-16),P(-35,-16)},Tyre);
            Panel({P(-22,-21),P(22,-21),P(22,-20),P(-22,-20)},C(254,38,18));
            Panel({P(-7,-15),P(7,-15),P(7,-11),P(-7,-11)},C(150,172,184));
        }
        for(float S:{-1.f,1.f})
        {
            const float H=Front ? -22.f : -23.f;
            Panel({P(46*S,H-2),P(18*S,H+2),P(22*S,H+7),P(42*S,H+5)},Cut);
            Panel({P(46*S,H),P(19*S,H+2),P(22*S,H+4),P(42*S,H+3)},Lamps);
            Panel({P(46*S,H),P(42*S,H+1),P(40*S,H+6),P(43*S,H+5)},Lamps);
            if(Front)
            {
                Panel({P(41*S,-15),P(29*S,-13),P(31*S,-9),P(40*S,-10)},Cut);
                Glow(P(35*S,H+2),V(7,2.5f)*Unit,C(255,255,255),true);
            }
            else
            {
                Panel({P(38*S,-9),P(26*S,-9),P(28*S,-6),P(36*S,-6)},C(92,107,133));
                Panel({P(36*S,-9),P(28*S,-9),P(29*S,-7),P(35*S,-7)},Tyre);
            }
            Glow(P(34*S,H+2),V(24,12)*Unit,Alpha(GlowColor,.63f));
            Glow(P(35*S,H+2),V(39,1.8f)*Unit,Alpha(Lamps,.74f));
        }
        if(Police)
        {
            Panel({P(-18,Roof),P(-16,Roof-4),P(16,Roof-4),P(18,Roof)},Cut);
            for(float S:{-1.f,1.f})
            {
                const C Light=S<0 ? C(255,38,48) : C(35,135,255);
                const float Flash=.18f+.82f*FMath::Pow(.5f+.5f*S*FMath::Sin(Loop*48.f*UE_PI+Side),2.f);
                Panel({P(S,Roof-4),P(15*S,Roof-4),P(16*S,Roof-1),P(S,Roof-1)},Alpha(Light,Flash));
                Glow(P(9*S,Roof-2),V(24,9)*Unit,Alpha(Light,Flash));
                Glow(P(9*S,Roof-3),V(9,2)*Unit,Alpha(C(255,255,255),Flash));
                Glow(P(23*S,2),V(30,8)*Unit,Alpha(Light,.55f*Flash));
            }
        }
        if(BodyVisibility<1.f)
            for(int32 I=FirstBodyVertex;I<Vertices.Num();++I)
                Vertices[I].Color=Alpha(Vertices[I].Color,BodyVisibility);
    }

    void Traffic()
    {
        // Both lanes complete one pass per loop. Perspective accelerates the
        // incoming lane and slows the outgoing one. Sort by projected depth
        // so wrapping a distant car never swaps the foreground draw order.
        struct FPass { float Z; int32 Side,Variant; bool Police; };
        FPass Cars[8];
        for(int32 I=0;I<8;++I)
        {
            const bool Front=I<4;
            const float Phase=(Front ? .71f+Loop : .83f-Loop)+(I%4)*.25f;
            const float T=Phase-FMath::FloorToFloat(Phase);
            Cars[I]={.008f+1.99f*FMath::Pow(T,2.9f),Front ? -1 : 1,(I+(Front ? 0 : 1))%4,I==0 || I==4};
        }
        for(int32 I=1;I<8;++I)
        {
            const FPass Current=Cars[I];
            int32 J=I;
            while(J>0 && Cars[J-1].Z>Current.Z) { Cars[J]=Cars[J-1]; --J; }
            Cars[J]=Current;
        }
        for(const auto& Car:Cars) Coupe(Car.Z,Car.Side,Car.Variant,Car.Police);
        Glow({750,438},{127,13},C(255,217,164,130));
    }

    void Wordmark()
    {
        const float Fit=FMath::Min(Scale.X,Scale.Y);
        const V Aspect=V(1,1)*Fit/Scale;
        const float Cycle=Loop*4.f*UE_PI;
        const float Slide=13.f*FMath::Sin(Cycle),Lift=3.6f*FMath::Cos(Cycle);
        const float Zoom=1.f+.018f*FMath::Sin(Cycle-.6f);
        const V Center=V(640,222)+V(Slide,Lift)*Aspect;
        const float Sweep=FMath::Frac(Loop*3.f)*870.f-130.f;
        Glow(Center+V(-123,0)*Aspect,V(252,74)*Aspect,C(29,157,238,38));
        int32 Letter=0;
        float Arrive=1.f,Shine=0.f;
        auto Glyph=[&](int32 Index,float X)
        {
            Letter=Index;
            const float Entry=FMath::Clamp((float(Elapsed)-.044f*Index)/.59f,0.f,1.f);
            Arrive=1.f-FMath::Pow(1.f-Entry,3.f);
            Shine=FMath::Exp(-FMath::Square((X-Sweep)/65.f));
        };
        auto Point=[&](float X,float Y)
        {
            const float Entry=1.f-Arrive;
            const V Local(X-227.f-.24f*(Y-34.f),Y-34.f);
            // Later letters enter from the right so they cannot overtake
            // the leading strokes during the staggered reveal.
            const V Motion(83.f*Entry,14.f*Entry+1.6f*FMath::Sin(Cycle*2.f-Letter*.65f));
            return Center+(Local*Zoom+Motion)*Aspect;
        };
        auto Enamel=[&](float Y)
        {
            const float D=Y/68.f;
            return C(uint8(244.f-49.f*D+Shine*(11.f+47.f*D)),
                     uint8(252.f-22.f*D+Shine*(3.f+21.f*D)),255,uint8(255.f*FMath::Min(1.f,Arrive*1.45f)));
        };
        auto Stroke=[&](float Y,float H,float Left,float Right,float EndLeft,float EndRight)
        {
            if(Arrive<=0.f) return;
            Face({Point(Left,Y),Point(Right,Y),Point(EndRight,Y+H),Point(EndLeft,Y+H)},
                 Enamel(Y),Enamel(Y+H));
        };
        Glyph(0,34);
        Stroke(0,68,0,20,0,20); Stroke(0,16,19,62,19,74);
        Stroke(16,18,54,74,54,74); Stroke(34,13,19,74,19,62);
        Stroke(46,22,32,57,48,74);
        Glyph(1,92);
        Stroke(0,68,82,103,82,103);
        Glyph(2,151);
        Stroke(0,68,110,133,136,151); Stroke(0,68,170,193,149,166);
        Glyph(3,258);
        Stroke(0,68,209,230,223,244); Stroke(0,68,249,262,241,255);
        Stroke(0,68,259,272,266,280); Stroke(0,68,292,313,277,299);
        Glyph(4,347);
        Stroke(0,68,333,350,302,323); Stroke(0,68,347,364,374,394);
        Stroke(42,13,323,372,320,377);
        Glyph(5,418);
        Stroke(0,43,377,401,405,418); Stroke(0,43,434,458,412,426);
        Stroke(41,27,405,426,405,426);
        if(Sweep>0.f && Sweep<457.f)
        {
            const float Glint=FMath::Min(1.f,FMath::Min(Sweep,457.f-Sweep)/55.f);
            const V Light=Point(Sweep,1);
            Glow(Light,V(112,1.8f)*Aspect,Alpha(C(183,239,255,194),Glint*Arrive));
            Glow(Light,V(17,9)*Aspect,Alpha(C(227,250,255,138),Glint*Arrive));
        }
        for(int32 I=0; I<7; ++I)
        {
            const float Wave=FMath::Pow(.5f+.5f*FMath::Cos(2.f*UE_PI*(Loop*10.f-I/7.f)),4.f);
            const V P=V(1280,720)-V(146.f-I*13.f,62.f+2.f*Wave)*Aspect;
            const V W=V(9,0)*Aspect,D=V(-5,18)*Aspect;
            const C Color(197,233,255,uint8(55+200*Wave));
            Face({P,P+W,P+D+W,P+D},Color,Color);
        }
    }
};

class SNightDrive final : public SLeafWidget
{
    // The preload module can be constructed well before its first paint.
    // Start the reveal when Slate can present it, with no minimum load time.
    mutable double Started=-1.;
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
        const double Now=FPlatformTime::Seconds();
        if(Started<0.) Started=Now;
        const auto& Transform=Geometry.GetAccumulatedRenderTransform();
        const V Scale=Size/V(1280,720);
        const V Pixels(Transform.TransformVector(V(Scale.X,0)).Size(),Transform.TransformVector(V(0,Scale.Y)).Size());
        if(Pixels.X<=0 || Pixels.Y<=0) return Layer;
        FNightDrive Scene{Transform,Scale,Now-Started,V(1,1)/Pixels,{},{}};
        Scene.Vertices.Reserve(55000);
        Scene.Indices.Reserve(82500);
        Scene.Valley();
        Scene.Submit(Out,Layer);
        Scene.Highway();
        Scene.Submit(Out,Layer+1);
        Scene.Traffic();
        Scene.Submit(Out,Layer+2);
        Scene.Wordmark();
        Scene.Submit(Out,Layer+3);
        return Layer+3;
    }
};
}
