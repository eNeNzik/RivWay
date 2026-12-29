#pragma once
#include "CoreMinimal.h"
#include "BreezeModel.h"
#include "ProceduralMeshComponent.h"

namespace RivFlight
{
// Positions enter in metres. One dynamic buffer contains all the folded
// wings, tails and windblown material. Grow in blocks, reuse between ticks.
struct FBatch
{
    TArray<FVector> Points;
    TArray<FVector2D> UV;
    TArray<FColor> Tint;
    UProceduralMeshComponent* Mesh=nullptr;
    int Used=0,Capacity=0,SmallFrames=0;
    bool Drawing=false;

    void Init(AActor* Owner,UMaterialInterface* Coating)
    {
        if(!Coating) return;
        Mesh=NewObject<UProceduralMeshComponent>(Owner);
        Owner->AddInstanceComponent(Mesh);
        Mesh->SetupAttachment(Owner->GetRootComponent());
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetMaterial(0,Coating);
        Mesh->SetVisibility(false);
        Mesh->RegisterComponent();
    }

    void Face(FVector A,FVector B,FVector C,FVector D,FColor CA,FColor CB,FColor CC,FColor CD,int Type=0)
    {
        if(!Mesh || !CA.A) return;
        if(Used==Points.Num())
        {
            Points.AddUninitialized(256);
            UV.AddUninitialized(256);
            Tint.AddUninitialized(256);
        }
        const int I=Used;
        Used+=4;
        Points[I]=A*100.; Points[I+1]=B*100.; Points[I+2]=C*100.; Points[I+3]=D*100.;
        const double Start=Type*2.;
        UV[I]={Start,0}; UV[I+1]={Start+.9999,0};
        UV[I+2]={Start+.9999,1}; UV[I+3]={Start,1};
        Tint[I]=CA; Tint[I+1]=CB; Tint[I+2]=CC; Tint[I+3]=CD;
    }

    void Face(FVector A,FVector B,FVector C,FVector D,FColor Color,int Type=0)
    {
        Face(A,B,C,D,Color,Color,Color,Color,Type);
    }

    void Upload()
    {
        if(!Mesh) return;
        if(Drawing!=(Used!=0)) { Drawing=Used!=0; Mesh->SetVisibility(Drawing); }
        if(!Used) return;
        // Once the flock has passed, stop uploading its peak allocation for
        // a few seeds. Keep CPU storage for reuse during the next crossing.
        SmallFrames=Used*3<Capacity && Capacity>512 ? SmallFrames+1 : 0;
        if(SmallFrames>=90)
        {
            const int Keep=(Used+511)/256*256;
            Points.SetNumUninitialized(Keep,EAllowShrinking::No);
            Tint.SetNumUninitialized(Keep,EAllowShrinking::No);
            UV.SetNumUninitialized(Keep,EAllowShrinking::No);
            SmallFrames=0;
        }
        for(int I=Used;I<Points.Num();++I)
        {
            Points[I]=Points[0];
            UV[I]=FVector2D::ZeroVector;
            Tint[I]=FColor::Transparent;
        }
        if(Capacity!=Points.Num())
        {
            Capacity=Points.Num();
            TArray<int32> Faces;
            Faces.Reserve(Capacity*3/2);
            for(int I=0;I<Capacity;I+=4) Faces.Append({I,I+1,I+2,I,I+2,I+3});
            Mesh->CreateMeshSection(0,Points,Faces,{},UV,Tint,{},false);
        }
        else Mesh->UpdateMeshSection(0,Points,{},UV,Tint,{});
        Used=0;
    }
};

inline FColor Gradation(FColor Tone,double Energy)
{
    auto Light=[&](uint8 Value){ return uint8(FMath::Clamp(Value*Energy,0.,255.)); };
    return FColor(Light(Tone.R),Light(Tone.G),Light(Tone.B),Tone.A);
}

struct FGlider
{
    RivWay::Breeze::Bird Kind=RivWay::Breeze::Bird::Rook;
    FVector Origin{},Heading{};
    double Offset=0,Scale=1,Age=0,Life=0,Clearance=0,Climb=0,Probe=0;

    void Pose(FBatch& Batch,const FVector& Centre,const FVector& Direction,const FVector& Eye,double Time,double Alpha) const
    {
        using namespace RivWay::Breeze;
        const bool Gull=Kind==Bird::Gull,Hawk=Kind==Bird::Hawk,Swift=Kind==Bird::Swift;
        const auto Form=Shape(Kind);
        const double Body=Form.length*Scale,Span=Form.span*.5*Scale;
        const FVector Forward=Direction.GetSafeNormal();
        const double Bank=.23*std::cos(Time*1.15+Offset);
        const FVector Level=(FVector::UpVector^Forward).GetSafeNormal();
        const FVector Right=Level*std::cos(Bank)+(Forward^Level)*std::sin(Bank);
        const FVector Up=Forward^Right;
        const double Stroke=Time*TWO_PI*Form.beat+Offset;
        const double Wave=std::sin(1.91*Time+.37*Offset);
        const double Active=RivWay::Smooth((Wave+1.-Form.glide*2.)*2.37);
        const double Root=.09+Active*.61*std::sin(Stroke);
        const double Wrist=Root-.156-Active*.41*std::cos(Stroke-.18);
        const uint8 Opacity=uint8(255.*RivWay::Limit(Alpha,0.,1.));
        const auto Colour=[&](int R,int G,int B){ return FColor(uint8(R),uint8(G),uint8(B),Opacity); };
        const FColor Mantle=Gull ? Colour(158,169,179) : Hawk ? Colour(122,84,57) :
                            Swift ? Colour(79,73,69) : Colour(39,42,47);
        const FColor Breast=Gull ? Colour(241,236,217) : Hawk ? Colour(173,129,81) : Gradation(Mantle,1.34);
        const FColor Tips=Gull ? Colour(42,48,55) : Gradation(Mantle,.65);
        const FColor Bill=Gull ? Colour(222,165,62) : Hawk ? Colour(146,112,65) : Tips;
        const FVector Sight=(Eye-Centre).GetSafeNormal();
        const bool Near=FVector::DistSquared(Eye,Centre)<Form.span*Form.span*1400.;
        const FColor Under=Hawk ? Colour(197,151,103) : Gull ? Colour(218,224,224) : Breast;
        const FColor Cap=Hawk ? Colour(109,66,38) : Gull ? Breast : Gradation(Mantle,.85);
        const double Flare=.56+.44*std::cos(Stroke)*Active;
        // Rectrices. A swift has a deep V, while a gliding hawk spreads a
        // rounded fan. Each feather reaches its own length and folds in bank.
        const int TailCount=Swift ? 8 : Near ? 12 : 6;
        auto Tail=[&](double U,double T)
        {
            const double Rim=U*U;
            const double Length=Swift ? .204+Rim*.262 : (Hawk ? .393 : .335)-Rim*(Hawk ? .093 : .037);
            const double Open=(Hawk ? .226 : Swift ? .144 : .162)*(.78+.22*Flare);
            return Centre+(Right*(U*(.034+(Open-.034)*T))-Forward*(.192+Length*T)+
                   Up*(.027+(.057*Rim-Bank*U*.13-.036*Active*std::cos(Stroke))*T))*Body;
        };
        for(int J=0;J<TailCount;++J)
        {
            const double U=2.*J/TailCount-1.,V=U+2./TailCount;
            const double M=(U+V)*.5;
            const FColor Base=Gradation(Hawk ? Cap : Gull ? Under : Mantle,.97+.074*(J%2));
            const FColor Band=Hawk ? Gradation(Tips,.91) : Gull ? Mantle : Tips;
            Batch.Face(Tail(U,0),Tail(V,0),Tail(V,.85),Tail(U,.85),Base,Base,Band,Band);
            Batch.Face(Tail(U,.85),Tail(V,.85),Tail(V-.18*(V-M),1.),Tail(U+.18*(M-U),1.),
                       Band,Band,Base,Base);
        }

        // Curved leading edge, shoulder, elbow and flexible wrist. Integrate
        // the inner and outer angles over the span to keep the two wings
        // continuous as the wrist reverses during the recovery stroke.
        const double Arm=Span-Body*.049;
        const double SinRoot=std::sin(Root),CosRoot=std::cos(Root);
        const double SinHand=std::sin(Wrist),CosHand=std::cos(Wrist);
        const double InnerSight=Sight|Right;
        auto Wing=[&](double Side)
        {
            const FVector Out=Right*Side;
            const FVector Joint=Centre+(Up*.045+Out*.049)*Body;
            const auto Arc=[&](double T)
            {
                const double Outer=.5*(T-.434+std::sqrt((T-.434)*(T-.434)+.013))-.00736;
                const double Inner=T-Outer;
                return Joint+Arm*(Out*(Inner*CosRoot+Outer*CosHand)+Up*(Inner*SinRoot+Outer*SinHand));
            };
            constexpr double Start=.719;
            const auto Section=[&](double T,double Q)
            {
                const double Curve=std::sin(T*4.31);
                const double Front=Swift ? .111+.429*T-.93*T*T :
                    Gull ? .12+.067*Curve-.137*T*T :
                    .122+.057*std::sin(3.56*T)+.026*std::sin(12.*T)*T;
                const double Edge=Swift ? -.106-.093*T-.136*T*T :
                    Gull ? -.125-.099*Curve-.118*T*T :
                    -.157-(Hawk ? .102 : .074)*Curve-.067*T*T;
                // Flatten the terminal chord so that coverts and primaries
                // share one straight join despite using different subdivisions.
                const double Camber=.147*(Front-Edge)*Q*(1.-Q)*RivWay::Smooth((Start-T)*7.);
                const double Twist=Active*std::cos(Stroke-.72*T)*T*(Q-.13)*.072;
                return Arc(T)+(Forward*(Front+(Edge-Front)*Q)+Up*(Camber+Twist))*Body;
            };
            // Pale underside, darker trailing edge and a row of coverts.
            const FColor Deck=(Sight|Up)<0. ? Under : Mantle;
            const int Bands=Near ? 12 : 7;
            for(int I=0;I<Bands;++I)
            {
                const double T=Start*I/Bands,S=I+1==Bands ? Start : Start*(I+1)/Bands;
                const FColor Front=Gradation(Deck,.73+.129*std::sin(3.56*T));
                const FColor Top=Gradation(Deck,1.047-.114*T);
                const FColor Edge=Gradation(Mantle,.782+.092*(I%2));
                const auto Panel=[&](double A,double B,FColor One,FColor Two)
                {
                    Batch.Face(Section(T,A),Section(S,A),Section(S,B),Section(T,B),One,One,Two,Two);
                };
                Panel(0.,.24,Front,Top);
                Panel(.24,.69,Top,Gradation(Deck,.914+.047*(I%2)));
                if(Near)
                {
                    if(Hawk)
                    {
                        Panel(.69,.775,Deck,Gradation(Edge,1.07));
                        Panel(.775,.926,Gradation(Deck,.92),Edge);
                    }
                    else Panel(.69,.926,Deck,Edge);
                    const auto L=Section(T,.926),R=Section(S,.926);
                    const auto A=Section(T,1.),B=Section(S,1.);
                    const auto Mid=(A+B)*.5-Forward*(.012*Body);
                    Batch.Face(L,R,B,A,Edge);
                    Batch.Face(A,B,Mid,Mid,Edge);
                }
                else Panel(.69,1.,Deck,Edge);
            }

            // Reuse the exact span knots on both sides of the wrist.
            // Even coplanar T-junctions can leak a pixel of sky after
            // world-space quantization and temporal camera jitter.
            const auto Join=[&](double Lo,double Hi,FVector EndA,FVector EndB,
                                FColor BaseA,FColor RimA,FColor RimB,FColor BaseB)
            {
                FVector Prev=Section(Start,Lo);
                auto Match=[&](double U)
                {
                    if(U<=Lo || U>=Hi) return;
                    const auto Next=Section(Start,U);
                    Batch.Face(Prev,EndA,Next,Next,BaseA,RimA,BaseA,BaseA);
                    Prev=Next;
                };
                Match(.24);
                Match(.69);
                if(Near && Hawk) Match(.775);
                if(Near) Match(.926);
                Batch.Face(Prev,EndA,EndB,Section(Start,Hi),BaseA,RimA,RimB,BaseB);
            };

            // Swifts and gulls have a joined, swept hand. Closing it with
            // a continuous curved section keeps an edge-on tip from
            // disintegrating into a row of separate thin triangles.
            if(Swift || Gull)
            {
                const FVector A=Section(Start,0.)-Arc(Start);
                const FVector B=Section(Start,1.)-Arc(Start);
                const FVector Tip=Body*(Forward*(Swift ? -.504 : -.201)+Up*(Swift ? -.021 : .065));
                const int Ends=Near ? 8 : 4;
                const auto Hand=[&](double T,double Q)
                {
                    const double Bow=T*(1.-T);
                    const auto Along=FMath::Lerp(A,B,Q);
                    const double Sweep=Swift ? .229-.16*Q : .182-.224*Q;
                    const auto Arch=Forward*(Sweep*Bow)+Up*(Bow*(Active*.076*std::cos(Stroke-.6*T)-.033));
                    return Arc(Start+(1.-Start)*T)+FMath::Lerp(Along,Tip,T)+Body*Arch;
                };
                for(int J=0;J<Ends;++J)
                {
                    const double T=double(J)/Ends,S=double(J+1)/Ends;
                    const auto A0=Hand(T,0.),A1=Hand(S,0.);
                    const auto M0=Hand(T,.69),M1=Hand(S,.69);
                    const auto B0=Hand(T,1.),B1=Hand(S,1.);
                    const FColor Inner=Gull && T>=.46 ? Tips : Gradation(Deck,.97-.29*T);
                    const FColor Outer=Gull && S>=.46 ? Tips : Gradation(Deck,.97-.29*S);
                    if(J==0)
                    {
                        Join(0.,.69,A1,M1,Inner,Outer,Gradation(Outer,.91),Gradation(Inner,.91));
                        Join(.69,1.,M1,B1,Inner,Outer,Tips,Tips);
                    }
                    else
                    {
                        Batch.Face(A0,A1,M1,M0,Inner,Outer,Gradation(Outer,.91),Gradation(Inner,.91));
                        Batch.Face(M0,M1,B1,B0,Inner,Outer,Tips,Tips);
                    }
                    if(Near)
                    {
                        const FVector Lip=Up*Body*.016;
                        Batch.Face(A0,A1,A1-Lip*(1.-S),A0-Lip*(1.-T),Inner,Outer,Tips,Tips);
                    }
                }
                return;
            }

            // The primaries overlap until the last bend. Fingers separate
            // near the tip, leaving broad wings intact even in silhouette.
            const int Count=Hawk ? 9 : 7;
            const auto Outer=[&](double T)
            {
                const double Bow=std::sin(.134+2.942*T);
                const double Reach=.835+.157*Bow-.032*T;
                const double Rake=(Hawk ? .111 : .087)-(Hawk ? .489 : .426)*T;
                return Arc(Reach)+(Forward*Rake+Up*((Hawk ? .038 : .014)*Bow+
                          Active*.044*std::cos(Stroke-.73*T)))*Body;
            };
            for(int K=0;K<Count;++K)
            {
                const double T=double(K)/Count,U=double(K+1)/Count;
                const auto A=Section(Start,T),B=Section(Start,U);
                const auto C=Outer(T),D=Outer(U);
                const double Split=.67+.071*Flare;
                const auto P=FMath::Lerp(A,C,Split),Q=FMath::Lerp(B,D,Split);
                const auto Bend=Up*(.009*Body*std::sin(Stroke*.41+K)*Active);
                const auto Tip=(C+D)*.5+Bend+Out*(Body*.037);
                const FColor Base=Gradation(Deck,.993-.127*T+.041*(K%2));
                const FColor End=Gradation(Tips,.897+.128*(K%2));
                const FColor Rim=Gradation(Mantle,.791+.049*(K%2));
                Join(T,U,P,Q,Base,Rim,Rim,Base);
                constexpr double Taper=.16;
                const auto L=FMath::Lerp(P,C,.799)+Bend+(D-C)*Taper;
                const auto R=FMath::Lerp(Q,D,.799)+Bend-(D-C)*Taper;
                Batch.Face(P,L,R,Q,Rim,End,End,Rim);
                Batch.Face(L,Tip,Tip,R,End);
            }
        };
        const double NearSide=InnerSight>0. ? 1. : -1.;
        Wing(-NearSide);

        // Loft the breast, neck, head and bill. Draw the visible half of
        // each section so the unlit, two-sided material cannot show the
        // back of the bird through its chest.
        struct Station { double X,R,Z; };
        const Station Ribs[]={{-.323,.004,.032},{-.246,.057,.023},{-.133,.095,.006},
                              {-.004,.115,0},{.113,.109,.004},{.186,.08,.029},
                              {.236,.073,.063},{.283,.083,.07},{.328,.071,.07},
                              {.363,.039,.063},{.427,.019,.063},{Hawk ? .45 : .478,.003,Hawk ? .025 : .052}};
        const int N=Near ? 12 : 6;
        FVector Prev[12]{};
        FColor Coat[12]{};
        const FColor Throat=Gull ? Breast : Gradation(Under,1.06);
        for(int I=0;I<int(std::size(Ribs));++I)
        {
            const auto& Rib=Ribs[I];
            FVector Loop[12];
            FColor Tint[12];
            for(int J=0;J<N;++J)
            {
                const double A=J*TWO_PI/N;
                const double Z=std::sin(A),W=std::cos(A);
                Loop[J]=Centre+(Forward*Rib.X+Up*Rib.Z+
                    (Right*W+Up*(Z*1.09))*Rib.R*(Swift ? .74 : .94))*Body;
                const FColor Base=I>=9 ? Bill : I>=6 ? (Z<-.35 ? Throat : Cap) :
                                  Z<.06 ? Breast : Mantle;
                Tint[J]=Gradation(Base,.9+.102*FMath::Abs(Z)+.041*W);
            }
            if(I>0)
            {
                for(int J=0;J<N;++J)
                {
                    const int K=(J+1)%N;
                    if((((Loop[K]-Loop[J])^(Loop[J]-Prev[J]))|Sight)<=0.) continue;
                    Batch.Face(Prev[J],Loop[J],Loop[K],Prev[K],Coat[J],Tint[J],Tint[K],Coat[K]);
                }
            }
            for(int J=0;J<N;++J) { Prev[J]=Loop[J]; Coat[J]=Tint[J]; }
        }
        if(Near && FMath::Abs(InnerSight)>.12)
        {
            const FVector EyeSpot=Centre+Body*(Forward*.302+Up*.085+Right*(NearSide*(Swift ? .058 : .074)));
            const auto X=Forward*(Body*.013),Y=Up*(Body*.011);
            Batch.Face(EyeSpot-X,EyeSpot+Y,EyeSpot+X,EyeSpot-Y,Colour(19,17,14));
        }
        Wing(NearSide);
    }
};
}
