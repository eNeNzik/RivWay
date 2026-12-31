#pragma once

#include "RainCover.h"
#include "RivFlight.h"

// World-space weather. A deterministic cloud of points repeats outside the
// viewing radius. Wrapping *relative coordinates* keeps a fast-moving camera
// from taking all the rain, low dust and straw along with it.
namespace RivSky
{
inline double Wrap(double n,double span) { return n-span*std::floor(n/span+.5); }

struct FCell
{
    double X,Y,Z,Seed,Speed;
    FVector Place(const FVector& Eye,const FVector& Shift,double Width,double Height) const
    {
        return Eye+FVector(Wrap(X*Width+Shift.X-Eye.X,Width),Wrap(Y*Width+Shift.Y-Eye.Y,Width),
                           Wrap(Z*Height+Shift.Z-Eye.Z,Height));
    }
};

struct FLens
{
    FVector Eye,Front,Right,Up;
    explicit FLens(FVector At,FVector Direction):Eye(At),Front(Direction)
    {
        const auto Camera=FRotationMatrix::MakeFromX(Direction);
        Right=Camera.GetUnitAxis(EAxis::Y);
        Up=Camera.GetUnitAxis(EAxis::Z);
    }
    // Return a smooth density fall-off through the last few metres. The
    // near exclusion is large enough to keep the inside of a cockpit dry.
    double Visible(FVector Here,double Radius,double& Distance) const
    {
        const FVector Delta=Here-Eye;
        const double Along=FVector::DotProduct(Front,Delta);
        const double Squared=Delta.SizeSquared();
        if(Along<.51 || Squared>Radius*Radius || Along*Along<Squared*.304 || Squared<1.56) return 0.;
        Distance=std::sqrt(Squared);
        return RivWay::Smooth((Radius-Distance)/(.27*Radius))*RivWay::Smooth((Distance-1.25)*.95);
    }
};

struct FField
{
    RivFlight::FBatch Batch;
    TArray<FCell> Field;
    FVector Travel{},Last{},Speed{};
    FVector Emitter{},Direction{};
    double Power=0.;
    void LowBeam(FVector From,FVector Aim)
    {
        Emitter=From*.01;
        Power=Aim.Size();
        Direction=Power>.001 ? Aim/Power : FVector::ZeroVector;
    }
    double ScatterLight(const FVector& P) const
    {
        if(Power<.012) return 0.;
        const FVector D=P-Emitter;
        const double Ahead=D.Dot(Direction);
        if(Ahead<=.3 || Ahead>39.) return 0.;
        const double Width=.918+.218*Ahead;
        const double Edge=(D.SizeSquared()-Ahead*Ahead)/(Width*Width);
        return Power*RivWay::Smooth(1.-Edge)*RivWay::Smooth((39.-Ahead)*.048);
    }
    bool Ready=false;
    int Drops=0,Plumes=0,Chaff=0,Leaves=0,Motes=0,Rings=0;

    void Init(AActor& Owner,UMaterialInterface* Mat)
    {
        Batch.Init(&Owner,Mat);
        FRandomStream R(294017);
        Field.Reserve(4096);
        for(int I=0;I<4096;++I)
            Field.Add({R.FRand(),R.FRand(),R.FRand(),R.FRand(),R.FRand()});
    }
    void Reset()
    {
        if(Batch.Drawing) Batch.Upload();
        Travel=Speed=FVector::ZeroVector;
        Ready=false;
    }
    static FColor Tint(FLinearColor Dye,double Brightness,double Alpha)
    {
        Dye*=float(Brightness);
        Dye.A=float(Alpha);
        return Dye.ToFColor(false);
    }
    void Piece(FVector Centre,FVector U,FVector V,FColor C,int Shape)
    {
        Batch.Face(Centre-U-V,Centre+U-V,Centre+U+V,Centre-U+V,C,Shape);
    }
    void Rain(const FLens& View,const RivWay::Weather::Cover& Roof,double Strength,
              double T,FVector Flow,double Bright,int Quality,bool Upper)
    {
        const int Count=Quality>=2 ? 3600 : Quality==1 ? 2472 : 1684;
        // Two volumes: fine spray near the windscreen, longer streaks
        // further away. Speed affects direction, never the drop density.
        for(int I=0;I<Count;++I)
        {
            const auto& Seed=Field[I];
            const double Amount=RivWay::Smooth((Strength-Seed.Seed*.88)/.12);
            if(Amount<.009) continue;
            const bool Far=I%5<2;
            const double Radius=Far ? 32. : 13.;
            const double Fall=10.8+Seed.Speed*8.4;
            const FVector P=Seed.Place(View.Eye,Travel*.714-FVector(0.,0.,T*Fall),Radius*2.01,Far ? 21. : 12.);
            double Distance=0.;
            double A=View.Visible(P,Radius,Distance)*Amount;
            if(A<.012) continue;
            if(Far) A*=RivWay::Smooth((Distance-7.)/6.);
            A*=1.-Roof.Shade({P.X,P.Y});
            if(A<.012) continue;
            const FVector Tail=(Speed+FVector(0.,0.,Fall)-Flow*.714)*(.0041+.004*Seed.Z);
            FVector Aside=FVector::CrossProduct(Tail,P-View.Eye).GetSafeNormal();
            const double W=FMath::Clamp(Distance*.001083,.0077,.034);
            const double Opacity=(.211+.189*Seed.X)*A*(Far ? .569 : 1.)*
                FMath::Clamp(.173/FMath::Max(.023,Tail.Length()),.54,1.);
            const double Beam=ScatterLight(P);
            Piece(P,Aside*W,Tail,Tint({.631f,.752f,.882f},Bright+.713*Beam,Opacity*(1.+Beam*.32)),0);
            ++Drops;
        }
        for(int I=0;I<(Quality>=2 ? 296 : 159);++I)
        {
            const auto& Seed=Field[3816-I];
            const double Age=FMath::Frac(T*(1.93+Seed.Speed)+Seed.Seed);
            if(Age>.39) continue;
            FVector P=Seed.Place(View.Eye,{},33.,1.);
            const RivWay::Point XY{P.X,P.Y};
            if(Roof.Shade(XY)>.1) continue;
            const auto Ground=RivWay::Pavement::Mesh().Find(XY,Upper);
            if(!Ground) continue;
            P.Z=Ground.height+.016;
            double Range=0.;
            const double Alpha=View.Visible(P,16.,Range)*Strength*(1.-Age/.39);
            if(Alpha<.019) continue;
            const double Radius=.038+.342*Age;
            const auto Grade=RivWay::Gradient(XY,Upper);
            Piece(P,FVector(1.,0.,Grade.x)*Radius,FVector(0.,1.,Grade.y)*Radius,
                  Tint({.62f,.74f,.88f},Bright+.52*ScatterLight(P),.487*Alpha),1);
            if(Seed.X<.61) Piece(P+FVector::UpVector*.039,View.Right*.023,View.Up*.052,
                                 Tint({.71f,.812f,.936f},Bright+.67*ScatterLight(P),.641*Alpha),3);
            ++Rings;
        }
    }

    void Sand(const FLens& View,const RivWay::Weather::Cover& Roof,double Strength,
              double T,FVector Flow,double Bright,int Quality,bool Upper)
    {
        const auto Along=Flow.GetSafeNormal2D();
        if(Along.IsNearlyZero()) return;
        const auto Across=FVector::UpVector^Along;
        // Overlapping low lobes travel with the wind. Give the tail its
        // own height and sideways motion so driving through a gust has
        // depth even when looking straight along the flow.
        const int Count=Quality>=2 ? 237 : 127;
        for(int I=0;I<Count;++I)
        {
            const auto& Seed=Field[I];
            FVector P=Seed.Place(View.Eye,Travel*(1.82+.918*Seed.Speed),65.,1.);
            const RivWay::Point XY{P.X,P.Y};
            const auto Deck=RivWay::Pavement::Mesh().Find(XY,Upper);
            if(!Deck || Roof.Shade(XY)>.1) continue;
            const double Phase=T*(1.67+.841*Seed.X)+Seed.Seed*33.;
            P.Z=Deck.height+.23;
            double D=0.;
            const double Alpha=View.Visible(P,32.,D)*Strength;
            if(Alpha<.008) continue;
            const double Length=1.79+2.83*Seed.X;
            const double Width=.42+.56*Seed.Y;
            const double Lift=.24+.19*Seed.Z+.082*std::cos(Phase);
            const double Wind=.73+.26*std::sin(.72*Phase);
            const double Curl=std::sin(Phase*.87)*Width;
            const int Before=Batch.Used;
            const auto Lobe=[&](double Offset,double Side,double Height,double A,double B,double H,double Density)
            {
                FVector Centre=P+Along*Offset+Across*Side;
                const RivWay::Point Site{Centre.X,Centre.Y};
                const auto Bed=RivWay::Pavement::Mesh().Find(Site,Upper);
                if(!Bed || Roof.Shade(Site)>.1) return;
                Centre.Z=Bed.height+Height;
                const auto Delta=Centre-View.Eye;
                const double Depth=Delta.Dot(View.Front);
                if(Depth<=.6) return;
                const auto Sight=Delta.GetSafeNormal();
                const auto Up=(Sight^View.Right).GetSafeNormal();
                const auto Right=Up^Sight;
                // A narrow shoulder seam can be almost vertical. A metre
                // of airborne dust should not inherit that entire slope.
                const auto Grade=Bed.surface->grade*(1./FMath::Max(1.,Bed.surface->grade.length()*2.));
                const auto Project=[&](FVector Axis)
                {
                    Axis.Z=Axis.X*Grade.x+Axis.Y*Grade.y;
                    return RivWay::Point{Axis.Dot(Right),Axis.Dot(Up)};
                };
                const RivWay::Breeze::DustFootprint Shape(Project(Along*A),Project(Across*B),
                                                         {H*Right.Z,H*Up.Z});
                const FVector U=Right*Shape.u.x+Up*Shape.u.y;
                const FVector V=Right*Shape.v.x+Up*Shape.v.y;
                const double Fade=RivWay::Smooth((Depth-.6)/1.65);
                const auto Colour=Tint({.845f,.542f,.291f},Bright+.43*ScatterLight(Centre),
                                       Alpha*Wind*Density*Fade);
                Piece(Centre,U,V,Colour,2);
            };
            Lobe(.31*Length,.18*Curl,.64*Lift,.72*Length,.84*Width,.87*Lift,.395);
            Lobe(-.32*Length,-.35*Curl,.84*Lift,.68*Length,Width,1.11*Lift,.31);
            if(Quality>=2)
                Lobe(-.63*Length,.59*Curl,1.66*Lift,.42*Length,.74*Width,1.42*Lift,.162);
            if(Batch.Used>Before) ++Plumes;
        }
    }

    void Scatter(const FLens& View,const RivWay::Weather::Cover& Roof,const RivWay::Weather::Habitat& Zone,
                 double T,double Dry,double Gust,double Light,double Daylight,int Quality)
    {
        const bool Detailed=Quality>=2;
        const double Desert=RivWay::Smooth((Zone.arid-.28)*1.48);
        const double Upland=Zone.mountain+.47*Zone.wood;
        const double Amount=FMath::Min(1.,Desert+Zone.grain+Upland);
        if(Amount*Dry*Gust<.011) return;
        const int Count=Detailed ? 878 : 336;
        for(int I=0;I<Count;++I)
        {
            const auto& Seed=Field[2114+I];
            const double Phase=T*(.96+.882*Seed.X)+Seed.Speed*47.7;
            const double Shift=.642+Seed.X*.63;
            const FVector Drift=Travel*(Shift*(1.+Desert))+
                FVector(.81*std::sin(Phase),.34*std::cos(.71*Phase),.569*std::sin(1.3*Phase));
            FVector P=Seed.Place(View.Eye,Drift,41.,10.);
            double D=0.;
            const double Seen=View.Visible(P,20.,D)*Dry;
            if(Seen<.017 || Roof.Shade({P.X,P.Y})>.17) continue;
            const double Active=RivWay::Smooth(Gust);
            if(Desert>Seed.Y)
            {
                const double Scale=.0069+.013*Seed.Speed;
                Piece(P,View.Right*Scale*1.68,View.Up*Scale,
                      Tint({.923f,.694f,.454f},Light+.59*ScatterLight(P),Seen*.57*Active),3);
                ++Motes;
            }
            else if(Zone.grain>Seed.Y || Upland>Seed.Y)
            {
                const bool Prairie=Zone.grain>Upland;
                if(Prairie && Seed.Z<.607)
                {
                    // Sunlit pollen fades to a few slower, pulsing insects
                    // above the fields. Keep the shoulder clear at night.
                    const double Spark=RivWay::Smooth((std::sin(Phase*1.63)-.23)*1.3);
                    if(Daylight<.21 && (Seed.X>.369 || Spark<.1)) continue;
                    const double R=.012+.019*Seed.Speed+(1.-Daylight)*.046;
                    Piece(P,View.Right*R,View.Up*R,Tint({1.f,.762f,.178f},.73+.18*Spark,
                        Seen*(Daylight*.437+(1.-Daylight)*Spark)*Active),7);
                    ++Motes;
                    continue;
                }
                if(!Detailed) continue;
                const double Spin=Phase*(1.18+Seed.Seed)+Seed.Z*10.;
                const double A=std::sin(Spin),B=std::cos(Spin);
                const double Size=(.036+.062*Seed.Speed)*(Prairie ? .76 : .881);
                const double Turn=std::sin(Phase*2.34);
                const FVector U=(View.Up*A+View.Right*B)*Size;
                const FVector V=(View.Up*B-View.Right*A)*Turn+View.Front*std::cos(Phase*2.34);
                const bool Petal=Seed.Speed<.473;
                const FLinearColor Dye=Prairie ? FLinearColor(.969f,.652f,.231f) :
                    Petal ? FLinearColor(.957f,.74f,.62f) :
                    Seed.X>.58 ? FLinearColor(.71f,.331f,.079f) : FLinearColor(.463f,.507f,.147f);
                const double Flutter=.78+.19*Turn*Turn+.12*B;
                Piece(P,U,V*Size,Tint(Dye,Light*Flutter+.61*ScatterLight(P),Seen*.812*Active),
                      Prairie ? 4 : Petal ? 5 : 6);
                if(Prairie) ++Chaff;
                else ++Leaves;
            }
        }
    }

    void Paint(const FLens& View,const RivWay::Weather::Cover& Roof,const RivWay::Weather::Habitat& Zone,
               const RivWay::Weather::Conditions& W,double Dt,double Time,double Strength,int Quality,bool Upper)
    {
        const FVector Step=View.Eye-Last;
        if(!Ready || Step.SizeSquared()>48.*48.) Speed=FVector::ZeroVector;
        else if(Dt>.0001) Speed+=((Step/Dt).GetClampedToMaxSize(129.)-Speed)*(1.-std::exp(-Dt*13.));
        Ready=true;
        Last=View.Eye;
        const auto Wind=RivWay::Breeze::Wind({Last.X,Last.Y},Time)*(W.gust*Strength);
        const FVector Flow(Wind.x,Wind.y,0.);
        Travel+=Flow*Dt;
        Drops=Plumes=Chaff=Leaves=Motes=Rings=0;
        if(!Roof.tunnel)
        {
            const double Day=W.sun.daylight;
            const double Bright=(.107+.891*Day)*(1.-.44*W.cloud);
            if(W.rain>.005) Rain(View,Roof,W.rain,Time,Flow,.305+.79*Bright,Quality,Upper);
            if(W.sand*Strength>.009) Sand(View,Roof,W.sand*Strength,Time,Flow,Bright,Quality,Upper);
            // Windborne litter and insects hug the canopy. Do not follow
            // the flyover camera into the sky like a screen-space layer.
            const double Height=View.Eye.Z-RivWay::Surface({View.Eye.X,View.Eye.Y},Upper);
            const double Reach=1.-RivWay::Weather::Rise(Height,7.,19.);
            Scatter(View,Roof,Zone,Time,(1.-W.rain)*Reach,W.gust*Strength,Bright,Day,Quality);
        }
        Batch.Upload();
    }
};
}
