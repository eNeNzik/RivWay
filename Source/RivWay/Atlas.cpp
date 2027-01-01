#include "Dashboard.h"
#include "DriveLobby.h"
#include "FleetView.h"
#include "Engine/Texture2D.h"

namespace RivHUD
{
namespace
{
using Chart=RivWay::IslandGuide;
using Event=RivWay::Event;
constexpr double CentreX=620,CentreY=337;
const Color Turf(.34f,.87f,.64f),Peach(1.f,.66f,.43f),Sand(.95f,.84f,.51f);
}
int EventSymbol(int Id,bool Cop)
{
    if(Id>=RivWay::EventCount) return Pump;
    switch(RivWay::Events[Id].kind)
    {
        case Event::Race: case Event::Duel: return Twin;
        case Event::Trial: case Event::Response: return Flare;
        case Event::Escape: case Event::Intercept: return Boost;
        case Event::Sweep: case Event::Pursuit: return Tech;
        default: return Cop ? Law : House;
    }
}
namespace
{
Color PointColor(int Id,bool Cop)
{
    const int IconId=EventSymbol(Id,Cop);
    if(IconId==House) return Peach;
    if(IconId==Pump) return Sand;
    return Cop ? Color(.27f,.74f,1.f) : Turf;
}
struct PlaceName { double x,y; const TCHAR* name; };
const PlaceName Places[]={
    {84,500,TEXT("Західний мис")},{190,331,TEXT("Срібні гори")},{373,351,TEXT("Зміїний перевал")},
    {422,149,TEXT("Озеро Луна")},{647,250,TEXT("Червоний каньйон")},{568,469,TEXT("Південний схил")},
    {519,639,TEXT("Старий ліс")},{755,690,TEXT("Портова дамба")},{960,552,TEXT("Північне шосе")},
    {1021,168,TEXT("Верхнє місто")},{1298,310,TEXT("Східна затока")},{1240,684,TEXT("Ферми")},
    {1056,831,TEXT("Піщана коса")},{803,773,TEXT("Тиха бухта")},{306,799,TEXT("Західний берег")},
    {851,404,TEXT("Кам’яна долина")},{168,604,TEXT("Променада")},{1435,450,TEXT("Скелі")}};
struct RoadLine
{
    bool main=false;
    TArray<Point> points;
};
const TArray<RoadLine>& MapLines()
{
    static const auto Paths=[] {
        TArray<RoadLine> Out;
        const auto& Roads=RivWay::Roads();
        for(int I=0;I<int(Roads.size());)
        {
            auto& Line=Out.AddDefaulted_GetRef();
            const int Route=Roads[I].route;
            Line.main=Roads[I].main();
            Line.points.Add(Roads[I].a);
            do
            {
                const auto& S=Roads[I++];
                const bool End=I>=int(Roads.size()) || Roads[I].route!=Route;
                if(End || (Line.points.Last()-S.b).length()>59 ||
                   S.dir.dot(Roads[I].dir)<.9993)
                    Line.points.Add(S.b);
                if(End) break;
            } while(I<int(Roads.size()));
        }
        return Out;
    }();
    return Paths;
}
}

void Dash::MissionInfo(int Id,Vec Centre,double Animation)
{
    if(Animation<.01) return;
    const bool PumpStop=Id>=RivWay::EventCount;
    const auto& E=RivWay::Events[PumpStop ? 0 : Id];
    const bool Free=E.kind==Event::Cruise;
    const double W=394,Height=Free ? 94 : 137;
    const bool Above=Centre.Y>124+Height+47;
    const double Y=Centre.Y+(Above ? -Height-46 : 55)+(1-Animation)*(Above ? -24 : 24);
    const double X=RivWay::Limit(Centre.X-W*.5,104.,1176.-W);
    const float A=float(Animation);
    const Color Light=Fade(White,A);
    const Color Tone=Fade(PointColor(Id,P.police),A);
    const double Tip=Above ? Y+Height : Y;
    Shade(X,Y,W,Height,.42*A,18);
    Round(X,Y,W,Height,2.5,Fade(White,A*.59f),.95);
    Badge(TipDown,Centre.X,Tip+(Above ? 6.8 : -6.8),14,Light,Above ? 0 : 180);
    Badge(EventSymbol(Id,P.police),X+33,Y+31,21,Tone);
    const FString Type=PumpStop ? RIV_TEXT("ЗАПРАВКА") : Free ? (P.police ? RIV_TEXT("ШТАБ") : RIV_TEXT("ГАРАЖ")) :
        RivText::Upper(Kinds[int(E.kind)]);
    Text(Type,X+64,Y+21,24,Light,0,W-109,false,.77);
    const auto Title=PumpStop ? FString(RIV_TEXT("Ремонт і нітро")) :
        Free ? LocationName(Id,P.police) : FString::Printf(TEXT("[%s]  %s"),Levels[E.tier],Events[Id]);
    Text(Title,X+64,Y+47,16,Light,0,W-85);
    Line(X+1,Y+64,X+W-1,Y+64,Fade(White,.37f*A));
    if(Free)
    {
        Text(PumpStop ? RIV_TEXT("Проїдьте під навісом") : RIV_TEXT("Вільна їзда"),X+64,Y+79,16,Tone);
        return;
    }
    Gradient(X,Y+65,W,24,Fade(White,.04f*A),Fade(White,.16f*A));
    Text(E.gates ? Distance(E.metres) : RIV_TEXT("Відірвіться від поліції"),X+21,Y+77,16,Light);
    Text(Money(E.reward),X+W-18,Y+77,17,Fade(Gold,A),1);
    const double Last=Y+112;
    const int Best=D.stars[Id];
    Text(Best ? Medals[Best] : E.gold ? RIV_TEXT("Час на золото") : RIV_TEXT("Результат"),X+21,Last,16,Fade(Medal(Best),A));
    Text(Best ? Time(D.bestMs[Id]*.001)+(D.PreviousTime(Id) ? TEXT("*") : TEXT("")) : E.gold ? Time(E.GoldTime()) : FString(TEXT("—")),X+W-18,Last,17,Light,1);
    if(!Best)
    {
        Rect(X+W-23,Y+6,19,53,Fade(Gold,.93f*A));
        Badge(Star,X+W-13.5,Y+28,7,Fade(Ink,A));
    }
}

void Dash::Aerial()
{
    const auto& Photo=G.Photo;
    const float A=float(RivWay::Smooth(Photo.reveal));
    const double Scale=Photo.zoom*(.97+.03*A);
    const Vec Start=Screen(640.-Photo.centre.x*Scale,360.-Photo.centre.y*Scale);
    Fill(Color(.002f,.003f,.004f,A));
    H.DrawTexture(G.Visuals->IslandAtlas(),Start.X,Start.Y,1536.*Scale*K,1024.*Scale*K,
                  0,0,1,1,Fade(White,A));

    // The unobstructed view is also useful for screenshots. Reveal the
    // controls again by bringing the pointer down to the lower edge.
    if(A<1.f || !Photo.active) return;
    const bool Hover=G.Mouse.Y>630. && !G.bPanning;
    const double Hide=Hover ? 0. : RivWay::Smooth((Photo.age-.68)/.31);
    if(Hide>=1.) return;
    const double Y=689.+(56.+T/K)*Hide;
    Gradient(414,Y-24,226,48,Fade(Ink,0),Fade(Ink,.74f));
    Gradient(640,Y-24,226,48,Fade(Ink,.74f),Fade(Ink,0));
    Button(G.PhotoKey().ToString(),RIV_TEXT("Карта подій"),500,Y);
    Button(TEXT("+  –"),RIV_TEXT("Масштаб"),660,Y);
}

void Dash::Map()
{
    auto& View=G.Atlas;
    const double Z=View.zoom;
    const bool FinishRoute=G.bMapFromRoad && G.Navigation().direct && G.Navigation().Active();
    // On opening the duel map keep both sides clear for the route.
    // Moving the cursor brings back the event and session panels.
    const double Wide=FinishRoute && View.atPlayer ? 1. : RivWay::Smooth((.79-Z)/.26);
    const Vec Pivot(CentreX,CentreY+Wide*17);
    const double MinX=-L/K,MinY=-T/K,Width=C.SizeX/K,Height=C.SizeY/K;
    auto Plan=[&](double X,double Y) {return Pivot+Vec((X-View.centre.x)*Z,(Y-View.centre.y)*Z);};
    auto Project=[&](Point P1) {const auto Q=RivWay::Plan(P1); return Plan(Q.x,Q.y);};
    auto Visible=[&](Vec At,double Margin=40.) {
        return At.X>=MinX-Margin && At.Y>=MinY-Margin &&
               At.X<=MinX+Width+Margin && At.Y<=MinY+Height+Margin;
    };
    const Vec Origin=Plan(0,0);
    Fill(Color(.002f,.003f,.004f));
    const Vec OriginPixel=Screen(Origin.X,Origin.Y);
    // The overview shows the full terrain palette. Suppress the background
    // gradually under the navigation panels as the map zooms in.
    const Color SurveyTint=Fade(White,float(.49+.48*Wide));
    H.DrawTexture(G.Visuals->IslandAtlas(),OriginPixel.X,OriginPixel.Y,1536*Z*K,1024*Z*K,0,0,1,1,SurveyTint);
    const double Shift=G.Distortion();
    if(Shift>.045)
    {
        FRandomStream Bands(21*int(G.Clock*30.)+17);
        for(int I=0;I<9;++I)
        {
            const double U=Bands.FRandRange(.04f,.93f);
            const double H1=Bands.FRandRange(.006f,.034f);
            const double Offset=Shift*K*Bands.FRandRange(-54.f,42.f);
            H.DrawTexture(G.Visuals->IslandAtlas(),OriginPixel.X+Offset,OriginPixel.Y+U*1024*Z*K,
                1536*Z*K,H1*1024*Z*K,0,U,1,H1,Color(.74f,1.14f,1.21f,.82f));
        }
    }
    // A moving survey grid and faint, brushed hatching over the sea.
    for(double X=MinX+std::fmod(Origin.X,133.);X<Width+MinX;X+=133)
        for(double Y=MinY+std::fmod(Origin.Y,133.);Y<Height+MinY;Y+=133)
        {
            Line(X-4,Y+4,X+4,Y-4,Fade(White,.105f),1);
            Line(X-4,Y-4,X+4,Y+4,Fade(White,.105f),1);
        }
    for(int I=-68;I<140;++I)
    {
        const double X=I*16+std::fmod(Origin.X+Origin.Y,16.);
        Line(X,MinY,X-Height,MinY+Height,Fade(White,.008f),4);
    }
    TArray<Vec> Path;
    Path.Reserve(600);
    auto Road=[&](const RoadLine& Segment) {
        auto PaintRoad=[&] {
            if(Path.Num()>1)
            {
                const double W=Segment.main ? 2.05 : 1.36;
                Stroke(Path,Fade(Color::Black,.72f),W+2.7);
                Stroke(Path,Fade(White,.067f),W+3.1);
                Stroke(Path,Fade(White,Segment.main ? .82f : .63f),W);
            }
            Path.Reset();
        };
        Vec Prior=Project(Segment.points[0]);
        for(const auto& Pt:Segment.points)
        {
            const Vec Next=Project(Pt);
            if(!Visible(Next) && !Visible(Prior)) { PaintRoad(); Prior=Next; continue; }
            if(!Path.Num()) Path.Add(Prior);
            if((Next-Path.Last()).SizeSquared()>.84) Path.Add(Next);
            Prior=Next;
        }
        PaintRoad();
    };
    for(const auto& Line1:MapLines()) Road(Line1);
    const Vec Focus=Plan(View.displayed.x,View.displayed.y);
    const auto Pins=View.Arrange(P,{Focus.X-Pivot.X,Focus.Y-Pivot.Y});
    const double PX=113-70*(1-RivWay::Smooth((G.PageAge-.11)/.32))-Wide*(430+L/K);
    const double GoalsX=897+Wide*(424+L/K);
    const bool Centred=(Focus-Pivot).Size()<85 && (View.cursor-View.displayed).length()*Z<7;
    const bool SelectedStop=View.pin>=RivWay::EventCount || RivWay::Events[View.pin].kind==Event::Cruise;
    const double InfoHeight=SelectedStop ? 94. : 137.;
    const double InfoX=RivWay::Limit(Focus.X-197,104.,782.);
    const double InfoY=Focus.Y>171+InfoHeight ? Focus.Y-InfoHeight-46 : Focus.Y+55;
    const double Info=Centred && !View.freeAim && !View.atPlayer && !G.bPickSpawn ? RivWay::Smooth((View.age-.28)/.26) : 0.;
    // Keep the relief and roads visible through the glass, but fade labels
    // and disable covered hit areas before drawing the panels over them.
    const auto FinishPin=FinishRoute ? Project(G.Navigation().path.back()) : Vec::ZeroVector;
    auto Visibility=[&](Vec At,double Rx,double Ry)
    {
        double A=RivWay::Smooth((At.Y-102-Ry)/12)*RivWay::Smooth((614-At.Y-Ry)/13);
        auto Cover=[&](double X,double Y,double W,double H1,double Strength=1.)
        {
            const double Edge=FMath::Max(FMath::Abs(At.X-X-W*.5)-W*.5-Rx,FMath::Abs(At.Y-Y-H1*.5)-H1*.5-Ry);
            A*=1.-Strength*(1.-RivWay::Smooth((Edge+3.)/15.));
        };
        Cover(427,565,416,49);
        if(FinishRoute)
        {
            if(View.atPlayer) Cover(CentreX-99,122,198,30);
            if(Visible(FinishPin)) Cover(FinishPin.X-5,FinishPin.Y-26,27,32);
        }
        Cover(PX,359,285,237,.94);
        Cover(GoalsX-46,244,315,D.lists.active>=0 ? 211. : 143.,.94);
        if(Info>.001) Cover(InfoX,InfoY,394,InfoHeight,Info);
        if(Centred) Cover(Focus.X-57,Focus.Y+32,136,24);
        return float(A);
    };
    auto FreeLabel=[&](Vec At,double Rx,double Ry,int Except=-1)
    {
        if(Visibility(At,Rx,Ry)<.9f) return false;
        if(FMath::Abs(At.X-Focus.X)<Rx+30 && FMath::Abs(At.Y-Focus.Y)<Ry+30) return false;
        for(int I=0;I<Pins.count;++I)
        {
            const auto& Mark=Pins.pins[I];
            if(Mark.id==Except) continue;
            const Vec D1=At-Pivot-Vec(Mark.pos.x,Mark.pos.y);
            if(FMath::Abs(D1.X)<Rx+Mark.radius && FMath::Abs(D1.Y)<Ry+Mark.radius) return false;
        }
        return true;
    };
    for(const auto& Area:Places)
    {
        auto At=Plan(Area.x,Area.y);
        if(!Visible(At) || Z<=.63) continue;
        if(!FreeLabel(At,49,9)) At.Y+=24;
        if(FreeLabel(At,49,9))
            Text(RivText::Tr(Area.name),At.X,At.Y,16,Fade(White,float(.72*RivWay::Smooth((Z-.63)/.26))),.5,136,false,.76);
    }
    auto Ribbon=[&]()
    {
        if(Path.Num()<2) return;
        Stroke(Path,Fade(Ink,.64f),4.75);
        Stroke(Path,Fade(Turf,.14f),7.4);
        Stroke(Path,Fade(Turf,.88f),2.25);
    };
    const auto& Route=G.bMapFromRoad && !S.duel.Active() && S.event==View.pin && S.Mission().gates ? S.route : G.PreviewRoute;
    if(!FinishRoute && !View.freeAim && Route.gates && View.pin<RivWay::EventCount && !View.atPlayer && !(G.bMapFromRoad && G.GPS.goal==View.pin))
    {
        const double Total=Route.length*RivWay::Smooth(View.age/.68);
        Path.Reset();
        for(double U=0;U<Total;U+=32)
        {
            const auto Pos=Project(Route.At(U).Centre());
            if(Visible(Pos)) Path.Add(Pos);
            else { Ribbon(); Path.Reset(); }
        }
        const auto End=Project(Route.At(Total).Centre());
        Path.Add(End); Ribbon();
        if(Visible(End) && Visibility(End,10,18)>.5f)
        {
            Glow(End.X,End.Y,23,18,Fade(Mint,.38f));
            Badge(Flag,End.X,End.Y-10,9,White);
        }
    }
    else if(G.bMapFromRoad && G.Navigation().Active() && (!G.Solo || FinishRoute))
    {
        Path.Reset();
        for(const auto& Pt:G.Navigation().path)
        {
            const auto V=Project(Pt);
            if(!Path.Num() || (Path.Last()-V).SizeSquared()>5) Path.Add(V);
        }
        Ribbon();
    }
    double HoverDistance=1.e9;
    int Hover=-1;
    for(int N=0;N<Pins.count;++N)
    {
        const auto& Mark=Pins.pins[N];
        const Vec Pos=Pivot+Vec(Mark.pos.x,Mark.pos.y);
        if(!Visible(Pos) || Visibility(Pos,Mark.size,Mark.size)<.58f) continue;
        const double Hit=Mark.radius+2.5;
        const double Distance2=(Pos-G.Mouse).SizeSquared();
        if(Distance2<Hit*Hit && Distance2<HoverDistance)
        {
            HoverDistance=Distance2;
            Hover=Mark.id;
        }
    }
    for(int N=0;N<Pins.count;++N)
    {
        const auto& Mark=Pins.pins[N];
        const int I=Mark.id;
        const Vec Pos=Pivot+Vec(Mark.pos.x,Mark.pos.y);
        if(!Visible(Pos)) continue;
        const double R=Mark.size;
        const float Alpha=Visibility(Pos,R,R);
        if(Alpha<.08f) continue;
        const bool ServicePoint=I>=RivWay::EventCount;
        const bool Garage=!ServicePoint && RivWay::Events[I].kind==Event::Cruise;
        if(Hover==I) Hot(I,Pos.X-R-7,Pos.Y-R-7,2*R+14,2*R+14);
        const Color Hue=Fade(Hover==I ? White : PointColor(I,P.police),Alpha);
        if((Mark.pos-Mark.anchor).length()>R*.64)
        {
            const Vec Centre=Pivot+Vec(Mark.anchor.x,Mark.anchor.y);
            Line(Centre,Pos,Fade(Hue,Alpha*.72f),1.);
            Dot(Centre.X,Centre.Y,1.75,Hue);
        }
        Glow(Pos.X,Pos.Y,R*2.25,R*2.05,Fade(Ink,.93f*Alpha));
        if(Garage || Hover==I || D.contract==I || (G.bMapFromRoad && I==G.GPS.goal))
        {
            Dot(Pos.X,Pos.Y,R+2,Fade(Ink,.61f*Alpha));
            Arc(Pos.X,Pos.Y,R+3.5,0,360,Fade(D.contract==I ? Gold : White,Alpha*(Hover==I ? 1.f : .38f)),1.25);
        }
        Badge(EventSymbol(I,P.police),Pos.X,Pos.Y,R,Hue);
        if(!ServicePoint && !Garage && Z>.91 && Alpha>.8f)
        {
            const float Reveal=float(RivWay::Smooth((Z-.91)/.16));
            const Vec Label=Pos+Vec(R+13,0);
            if(D.stars[I])
            {
                if(FreeLabel(Pos+Vec(15,0),6,6,I))
                    Badge(Star,Pos.X+15,Pos.Y,6,Fade(Medal(D.stars[I]),Reveal));
            }
            else if(FreeLabel(Label,15,7,I))
            {
                const double X=Label.X-13,Y=Label.Y-6.5;
                const Color Tag=Fade(Gold,.84f*Reveal);
                Rect(X,Y,27,13,Tag);
                Tri(Vec(X,Y),Vec(X,Y+13),Vec(X-4,Y+13),Tag);
                Text(RIV_TEXT("НОВЕ"),X+13.5,Y+6.5,12.3,Fade(Ink,Reveal),.5,25,true,.74);
            }
        }
    }
    if(G.bMapFromRoad)
    {
        for(const auto& B:S.bots)
        {
            if(!B.active || B.role==RivWay::Role::Civilian || !G.bMapFromRoad) continue;
            const Vec Pos=Project(B.Pos());
            if(!Visible(Pos) || (Pos-Focus).Size()<18 || Visibility(Pos,6,6)<.45f) continue;
            const double D1=B.body.heading*180/RivWay::Pi;
            Badge(Arrow,Pos.X,Pos.Y,6.2,B.Cop() ? Blue : Amber,D1+90);
        }
        auto Driver=[&](const RivWay::Car& Car,Color Hue)
        {
            const Vec Pos=Project({Car.x,Car.y});
            if(Visibility(Pos,10,10)<.4f || (Pos-Focus).Size()<18) return;
            const double A=Car.heading*180/RivWay::Pi;
            Glow(Pos.X,Pos.Y,21,21,Fade(Hue,.39f));
            Badge(Arrow,Pos.X,Pos.Y,10.4,Hue,A+90);
        };
        if(!View.atPlayer) Driver(Player.State,White);
        if(Player.Lobby) for(const auto& OnlineDriver:Player.Lobby->Drivers()) Driver(OnlineDriver.Car,Mint);
        if(Player.Lobby) if(const auto* Peer=Player.Lobby->Other()) Driver(*Peer,Mint);
    }
    if(FinishRoute)
    {
        const auto End=FinishPin;
        if(Visible(End))
        {
            Glow(End.X,End.Y,32,28,Fade(Ink,.86f));
            Dot(End.X,End.Y,3.3,Mint);
            Line(End.X,End.Y,End.X,End.Y-18,White,1.7);
            Badge(Flag,End.X+8,End.Y-14,12,White);
        }
        if(View.atPlayer)
            WorldTag(FString(RIV_TEXT("До фінішу"))+TEXT("   ")+Distance(G.Navigation().length),Vec(CentreX,137),198,19);
    }
    // Soft edges over the map preserve roads and terrain under the chrome.
    Gradient(MinX,MinY,316+L/K,Height,Fade(Color::Black,.61f),Fade(Ink,0));
    Gradient(934,MinY,346+L/K,Height,Fade(Ink,0),Fade(Color::Black,.64f));
    ChromeFrame(RIV_TEXT("КАРТА"));
    Objectives(GoalsX,244,269);
    Shade(PX,359,285,237,.28,20);
    Gradient(PX,359,284,48,Fade(White,.133f),Fade(White,0));
    Gradient(PX,359,285,1,Fade(White,.62f),Fade(White,0));
    Gradient(PX,407,285,1,Fade(White,.48f),Fade(White,0));
    Line(PX,359,PX,596,Fade(White,.63f),1.1);
    Gradient(PX,596,285,1,Fade(White,.58f),Fade(White,0));
    Text(RIV_TEXT("Гравці в сесії"),PX+16,383,19,White);
    Badge(Person,PX+42,429,10,White);
    Text(G.SteamId.IsEmpty() ? FString(RivText::Tr(*G.Driver)) : G.Driver,PX+60,429,19,White,0,188);
    if(Player.Lobby && Player.Lobby->Other())
    {
        Badge(Person,PX+42,461,10,Mint);
        Text(Player.Lobby->FriendName(),PX+60,461,18,Mint,0,188);
    }
    if(Focus.Y>115 && Focus.Y<563 && Focus.X>66 && Focus.X<1215)
    {
        const double A=RivWay::Smooth(View.selection);
        const double R=19-5*Wide+A*(4-Wide+1.35*std::sin(G.Clock*4.1));
        Glow(Focus.X,Focus.Y,44,44,Fade(White,.23f));
        Dot(Focus.X,Focus.Y,R-1,Fade(Ink,.47f));
        Arc(Focus.X,Focus.Y,R,0,360,Fade(White,.89f),1.4);
        for(int J=0;J<2;++J) Arc(Focus.X,Focus.Y,R+5,J*180-19,J*180+19,White,4.3);
        Arc(Focus.X,Focus.Y,R+12-5*Wide,G.Clock*121,G.Clock*121+78,Fade(White,.56f),1.2);
        if(!View.freeAim && !View.atPlayer && !G.bPickSpawn) Hot(View.pin,Focus.X-R,Focus.Y-R,R*2,R*2);
        if(!View.freeAim) Badge(View.atPlayer || G.bPickSpawn ? Arrow : EventSymbol(View.pin,P.police),Focus.X,Focus.Y,(14-2*Wide)*(.75+.25*A),
            Fade(View.atPlayer || G.bPickSpawn ? White : PointColor(View.pin,P.police),float(A)),G.bPickSpawn ? 90+G.SpawnLane.Dir().heading()*180/RivWay::Pi : View.atPlayer ? 90+Player.State.heading*180/RivWay::Pi : 0);
        const auto Action=View.atPlayer ? RIV_TEXT("Назад") : G.bMapFromRoad ? (G.GPS.goal==View.pin ? RIV_TEXT("Прибрати мітку") : RIV_TEXT("Маршрут")) : RIV_TEXT("Виїхати тут");
        if(Centred && !View.freeAim)
        {
            if(!View.atPlayer && !G.bPickSpawn) MissionInfo(View.pin,Focus,Info);
            Button(TEXT("Enter"),Action,Focus.X-55,Focus.Y+43);
        }
    }
    Shade(427,565,416,49,.68,8);
    Round(427,565,416,49,2.8,Fade(White,.52f),1);
    const int Icons[]={Grid,P.police ? Tech : Twin,P.police ? Law : Tech,Flare,
        P.police ? Star : Boost,P.police ? Law : House,Pump,Chevron};
    const TCHAR* Types[]={RIV_TEXT("Усі точки"),P.police ? RIV_TEXT("Перехоплення") : RIV_TEXT("Гонки"),
        RIV_TEXT("Гарячі погоні"),P.police ? RIV_TEXT("Реагування") : RIV_TEXT("На час"),
        P.police ? RIV_TEXT("Складні події") : RIV_TEXT("Втечі"),P.police ? RIV_TEXT("Штаби") : RIV_TEXT("Гаражі"),
        RIV_TEXT("Заправки"),RIV_TEXT("Без медалі")};
    for(int I=0;I<Chart::Filters;++I)
    {
        const int Id=Chart::Count+I;
        const double X=470+47*I;
        const bool Active=View.filter==I;
        Hot(Id,X-19,571,38,37);
        Rect(X-17,576,34,27,Fade(White,Active ? .21f : .08f));
        Round(X-17,576,34,27,3,Active || G.Cursor==Id ? White : Fade(White,.18f),1);
        Badge(Icons[I],X,589,11.8,I==5 ? (P.police ? Blue : Peach) : I>=6 ? Sand : P.police ? Blue : Turf);
    }
    Button(TEXT("Esc"),RIV_TEXT("Назад"),125,640);
    if(G.bMapFromRoad) Button(G.KeyLabel(EKeys::Tab),RIV_TEXT("Закрити"),274,640);
    else Button(TEXT("+  –"),RIV_TEXT("Масштаб"),274,640);
    Button(TEXT("Home"),TEXT(""),458,640);
    Text(Types[View.filter],641,640,17,White,.5,198);
    Button(TEXT("End"),TEXT(""),764,640);
    Button(G.PhotoKey().ToString(),RIV_TEXT("Аерофото"),851,640);
    if(!G.bMapFromRoad) Text(RIV_TEXT("Клацніть на карті, щоб вибрати найближчу дорогу"),640,681,16,White,.5);
    if(!View.freeAim || !G.bMapFromRoad) Button(TEXT("Enter"),View.atPlayer ? RIV_TEXT("Назад") : G.bMapFromRoad ? (G.GPS.goal==View.pin ? RIV_TEXT("Прибрати мітку") : RIV_TEXT("Маршрут")) : RIV_TEXT("Виїхати тут"),1161,640,true);
    if(G.PageAge<.21) Fill(Fade(Ink,float(.65*(1-RivWay::Smooth(G.PageAge/.21)))));
}
}
