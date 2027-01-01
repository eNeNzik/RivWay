#pragma once

#include "RainCover.h"
#include "TyreSurface.h"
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
    FVector Travel{},RainShift{},SandShift{},Last{},Speed{};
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
    int Drops=0,Plumes=0,Chaff=0,Leaves=0,Motes=0,Rings=0,Mist=0,Grit=0;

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
        Travel=RainShift=SandShift=Speed=FVector::ZeroVector;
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
              double T,FVector Flow,double Bright,int Quality,bool Upper,double Storm,double Fill)
    {
        const int Count=Quality>=2 ? 4016 : Quality==1 ? 2712 : 1752;
        const double Size=.54+.46*Strength;
        const double Shear=.814*(1.+1.7*Storm);
        const double SpeedRatio=RivWay::Weather::Rise(Speed.Size(),28.,99.);
        // Two volumes: fine spray near the windscreen, longer streaks
        // further away. Speed affects direction, never the drop density.
        for(int I=0;I<Count;++I)
        {
            const auto& Seed=Field[I];
            const double Amount=RivWay::Smooth((Strength-Seed.Seed*.88)/.12);
            if(Amount<.009) continue;
            const bool Far=I%5<2;
            const double Radius=Far ? 32. : 13.;
            // Drop velocity is constant over the seed's flight. Multiplying
            // the absolute time by the *current* wind gives random jumps.
            const double Fall=7.4+Seed.Speed*5.32;
            const FVector P=Seed.Place(View.Eye,RainShift-FVector(0.,0.,T*Fall),Radius*2.01,Far ? 21. : 12.);
            double Distance=0.;
            double A=View.Visible(P,Radius,Distance)*Amount;
            if(A<.012) continue;
            if(Far) A*=RivWay::Smooth((Distance-7.)/6.);
            A*=1.-Roof.Shade({P.X,P.Y});
            if(A<.012) continue;
            const double Shutter=(.0059+.0072*Seed.Z)*Size*(1.-.51*SpeedRatio);
            const auto Relative=Speed+FVector(0.,0.,Fall)-Flow*Shear;
            const FVector Tail=(Relative*Shutter).GetClampedToMaxSize(.47);
            FVector Aside=FVector::CrossProduct(Tail,P-View.Eye).GetSafeNormal();
            const double W=FMath::Clamp(Distance*.00123,.0052,.039)*(.69+.52*Seed.Speed);
            const double Beam=ScatterLight(P);
            const double Opacity=(.221+.227*Seed.X)*A*(Far ? .693 : 1.)*
                FMath::Clamp(.223/FMath::Max(.023,Tail.Length()),.57,1.)*(1.+Beam*.28);
            Piece(P,Aside*W,Tail,Tint({.681f,.788f,.922f},Bright+.73*Beam,Opacity),0);
            ++Drops;
        }
        for(int I=0;I<(Quality>=2 ? 421 : 186);++I)
        {
            const auto& Seed=Field[3816-I];
            const double Rate=1.93+Seed.Speed;
            const double Age=FMath::Frac(T*Rate+Seed.Seed)/Rate;
            if(Age>=.172) continue;
            FVector P=Seed.Place(View.Eye,{},33.,1.);
            const RivWay::Point XY{P.X,P.Y};
            if(Roof.Shade(XY)>.1) continue;
            const auto Ground=RivWay::Pavement::Mesh().Find(XY,Upper);
            if(!Ground) continue;
            P.Z=Ground.height+.006;
            double Range=0.;
            const double Alpha=View.Visible(P,16.,Range)*Strength;
            if(Alpha<.019) continue;
            const auto Grade=Ground.surface->grade;
            using RivWay::WheelFX::Cover;
            const bool Loose=Ground.surface->kind==RivWay::Pavement::Kind::Gravel;
            const auto Mark=RivWay::WheelFX::Drop({XY,Ground.height,Loose ? Cover::Gravel : Cover::Asphalt,
                Grade.length()},Fill,Strength,Age,Seed.Z);
            const double Light=Bright+.57*ScatterLight(P);
            bool Hit=false;
            if(Mark.ring*Alpha>.018)
            {
                Piece(P,FVector(1.,0.,Grade.x)*Mark.radius,FVector(0.,1.,Grade.y)*Mark.radius,
                      Tint({.62f,.74f,.88f},Light,.55*Alpha*Mark.ring),1);
                Hit=true;
            }
            if(Mark.crown*Alpha>.018)
            {
                const auto Dye=Loose ? FLinearColor(.57f,.514f,.429f) : FLinearColor(.704f,.806f,.92f);
                const auto Ink=Tint(Dye,Light,.78*Alpha*Mark.crown);
                const auto Side=View.Right*Mark.width;
                const FVector Rise=FVector::UpVector*Mark.height+
                    (Flow*.082+View.Right*(Seed.X-.5))*Mark.height;
                Piece(P+Rise,FVector(Side.X,Side.Y,Side.X*Grade.x+Side.Y*Grade.y),Rise,Ink,8);
                Hit=true;
            }
            if(Quality>=2 && Mark.bead>.002 && Range<10.)
            {
                // Displace in world space, not towards the viewer. The
                // floor follows the local slope even on a banked corner.
                const double Angle=6.28318530718*Seed.X;
                const FVector Kick=FVector(std::cos(Angle),std::sin(Angle),0.)*Mark.drift+Flow*(Age*Age*.21);
                const auto Spot=P+Kick+FVector::UpVector*(Mark.bead+Kick.X*Grade.x+Kick.Y*Grade.y);
                const double Fade=RivWay::Smooth((10.-Range)*.4)*RivWay::Smooth(Mark.bead/.011);
                const double R=.0027+.0021*Seed.Y;
                Piece(Spot,View.Right*R,View.Up*(R*1.32),Tint({.8f,.879f,.96f},Light,.69*Alpha*Fade),0);
                Hit=true;
            }
            Rings+=int(Hit);
        }
        if(Strength<.3) return;
        // Spray hanging above the asphalt, broken into local veils in
        // the headlight cones. The actual deck determines the lower edge.
        for(int I=0;I<(Quality>=2 ? 119 : 58);++I)
        {
            const auto& Seed=Field[3743+I];
            FVector P=Seed.Place(View.Eye,Travel*(.36+.33*Seed.Speed),69.,1.);
            const RivWay::Point XY{P.X,P.Y};
            if((P-View.Eye).Dot(View.Front)<3. || Roof.Shade(XY)>.01) continue;
            const auto Ground=RivWay::Pavement::Mesh().Find(XY,Upper);
            if(!Ground) continue;
            const double Height=.22+.57*Seed.Z+.165*Storm;
            P.Z=Ground.height+Height*.75;
            double D=0.;
            const double Seen=View.Visible(P,34.,D);
            const double Fog=Seen*RivWay::Weather::Rise(D,4.,11.);
            if(Fog<.001) continue;
            const double Lit=ScatterLight(P);
            const double Thickness=(.107+.099*Seed.Speed+.098*Storm)*
                Fog*RivWay::Weather::Rise(Strength,.3,.95)*(.82+.17*std::cos(T*1.25+Seed.X*45.));
            Piece(P,View.Right*(2.+1.5*Seed.Y),FVector::UpVector*Height,
                  Tint({.57f,.69f,.81f},.73*Bright+.745*Lit,Thickness),9);
            ++Mist;
        }
    }

    void Sand(const FLens& View,const RivWay::Weather::Cover& Roof,double Strength,
              double T,FVector Flow,double Bright,int Quality,bool Upper,double Loft)
    {
        const auto Along=Flow.GetSafeNormal2D();
        if(Along.IsNearlyZero()) return;
        const auto Across=FVector::UpVector^Along;
        // Overlapping low lobes travel with the wind. Give the tail its
        // own height and sideways motion so driving through a gust has
        // depth even when looking straight along the flow.
        const int Count=Quality>=2 ? 348 : 177;
        for(int I=0;I<Count;++I)
        {
            const auto& Seed=Field[I];
            FVector P=Seed.Place(View.Eye,SandShift*(1.613+.851*Seed.Speed),65.,1.);
            if((P-View.Eye).Dot(View.Front)<-.9) continue;
            const RivWay::Point XY{P.X,P.Y};
            const auto Deck=RivWay::Pavement::Mesh().Find(XY,Upper);
            if(!Deck || Roof.Shade(XY)>.1) continue;
            const double Phase=T*(1.67+.841*Seed.X)+Seed.Seed*33.;
            P.Z=Deck.height+.23;
            double D=0.;
            const double Alpha=View.Visible(P,32.,D)*Strength;
            if(Alpha<.008) continue;
            const double Length=1.912+2.83*Seed.X+Loft*1.432;
            const double Width=.42+.56*Seed.Y;
            const double Lift=.142+.247*Seed.Z+.071*std::cos(Phase)+Loft*(.271+.26*Seed.Y);
            const double Wind=.687+.268*std::sin(.72*Phase)+.41*Loft;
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
                const auto Colour=Tint({.872f,.563f,.302f},Bright+.45*ScatterLight(Centre),
                                       Alpha*Wind*Density*Fade);
                Piece(Centre,U,V,Colour,2);
            };
            Lobe(.31*Length,.18*Curl,.64*Lift,.72*Length,.84*Width,.87*Lift,.395);
            Lobe(-.32*Length,-.35*Curl,.84*Lift,.68*Length,Width,1.11*Lift,.31);
            if(Quality>=2)
                Lobe(-.63*Length,.59*Curl,1.66*Lift,.42*Length,.74*Width,1.42*Lift,.162);
            if(Loft>.07)
                Lobe(-.8*Length,-.43*Curl,2.37*Lift,.77*Length,1.29*Width,2.03*Lift,Loft*.216);
            if(Batch.Used>Before) ++Plumes;
        }
        // Individual grains hop just over the roadside film. Keep a
        // separate, slower layer of airborne fines above an advancing gust.
        for(int I=0;I<(Quality>=2 ? 618 : 275);++I)
        {
            const auto& Seed=Field[438+I];
            const bool High=I%7==0;
            if(High && Loft<.015) continue;
            const double Width=High ? 91. : 28.;
            const double Drift=High ? .573+.358*Seed.X : 1.64+.74*Seed.Seed;
            FVector P=Seed.Place(View.Eye,SandShift*Drift,Width,1.);
            const RivWay::Point XY{P.X,P.Y};
            if((P-View.Eye).Dot(View.Front)<.71 || Roof.Shade(XY)>.01) continue;
            const auto Ground=RivWay::Pavement::Mesh().Find(XY,Upper);
            if(!Ground) continue;
            const double Hop=FMath::Frac(T*(2.8+2.2*Seed.Speed)+Seed.Z*17.);
            const double Lift=High ? 1.26+Seed.Y*2.3 :
                .029+Hop*(1.-Hop)*(.38+Loft*1.17)*(.74+Seed.Speed);
            P.Z=Ground.height+Lift;
            double D=0.;
            const double A=View.Visible(P,Width*.49,D)*Strength;
            if(A<.01) continue;
            const double Lit=Bright+.57*ScatterLight(P);
            if(High)
            {
                Piece(P,View.Right*(4.+Seed.X*6.),FVector::UpVector*(1.+Seed.Z*2.56),
                      Tint({.795f,.476f,.238f},Lit,A*Loft*(.15+.22*Seed.Seed)),9);
                ++Mist;
            }
            else
            {
                const auto Motion=Flow*(1.+Loft*1.23)*Drift-Speed+FVector::UpVector*(2.48*(.5-Hop));
                const FVector X=(Motion^(P-View.Eye)).GetSafeNormal()*(.004+.006*Seed.Y);
                const FVector Y=(Motion*.0048).GetClampedToMaxSize(.143);
                Piece(P,X,Y,Tint({.91f,.601f,.276f},Lit,A*(.39+.46*Seed.X)),10);
                ++Grit;
            }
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
        RainShift+=Flow*(Dt*.814*(1.+1.7*W.storm));
        SandShift+=Flow*(Dt*(1.+1.23*W.loft));
        Drops=Plumes=Chaff=Leaves=Motes=Rings=Mist=Grit=0;
        if(!Roof.tunnel)
        {
            const double Day=W.sun.daylight;
            const double Bright=(.107+.891*Day)*(1.-.44*W.cloud);
            if(W.rain>.005) Rain(View,Roof,W.rain,Time,Flow,.335+.823*Bright+.37*W.flash,Quality,Upper,W.storm,W.pools);
            if(W.sand*Strength>.009) Sand(View,Roof,W.sand*Strength,Time,Flow,Bright,Quality,Upper,W.loft);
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
