#include "Dashboard.h"
#include "DriveLobby.h"
#include "SharedRoad.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace RivHUD
{
namespace
{
using Notice=RivWay::Notice;
constexpr auto Notices=RivText::Labels(
    TEXT(""),TEXT("СТАРТ"),TEXT("Контрольну точку пройдено"),TEXT(""),TEXT("Середня швидкість"),
    TEXT("Авто відремонтовано   /   запас відновлено"),TEXT("Небезпечний обгін"),TEXT("Занос"),TEXT("Швидкість"),
    TEXT("Поліція почала переслідування"),TEXT("Поліція викликала підкріплення"),TEXT("Патруль відстав"),
    TEXT("Ви втекли від поліції"),TEXT("Поліція наводить ЕМІ"),TEXT("Удар ЕМІ"),TEXT("Влучання"),
    TEXT("Ударна хвиля"),TEXT("Турбо"),TEXT("Щит активовано"),TEXT("Сигнал заблоковано"),
    TEXT("Міну встановлено"),TEXT("Шипи на дорозі"),TEXT("Немає зарядів"),TEXT("Немає цілі попереду"),
    TEXT("Авто пошкоджено"),TEXT("Вас затримано"),TEXT("Порушника затримано"),TEXT("Зіткнення   +2 с"),
    TEXT("Повернення на трасу"),TEXT("Утікач зник"),TEXT("Електроніка недоступна"),TEXT("Атаку відбито"),
    TEXT("Пристрій перезаряджається"),TEXT("Розпочато переслідування"),
    TEXT("Таран"),TEXT("Удар у бік"),TEXT("Таран із нітро"),TEXT("Бічний удар із нітро"));
static_assert(Notices.Num()==int(Notice::NitroSide)+1);
}

void Dash::Needle(Vec Centre,double Angle,double R)
{
    const auto Pt=[&](double Fraction) { return Centre+Polar(R*Fraction,Angle); };
    const Vec HotEnd=Pt(.78);
    Glow(HotEnd.X,HotEnd.Y,R*.30,R*.30,Color(1,.46f,.075f,.19f));
    Line(Pt(-.05),Pt(1.005),Fade(Amber,.18f),R*.078);
    Line(Pt(-.03),Pt(.65),Color(1,.15f,.034f),1.75);
    Line(Pt(.24),Pt(1.),Color(1,.61f,.22f),1.76);
    Line(Pt(.65),Pt(1.),White,1.07);
}
void Dash::Meters()
{
    const auto& View=G.Dials;
    const int SpeedNow=FMath::RoundToInt(std::abs(Player.State.speed)*(P.settings.miles ? 2.23693629 : 3.6));
    const double Rev=RivWay::Limit(View.rpm*.0001,0,1);
    constexpr double X=1088,Y=594;
    const Vec Mid(X,Y);
    const Color ChromeWhite=Fade(White,.71f),Light=Fade(White,.48f);
    Glow(X,Y+8,167,120,Fade(Color::Black,.46f));
    Dot(X,Y,83,Fade(Color::Black,.13f));
    // A translucent annulus follows the needle. The centre stays open so the
    // tail of the car remains visible while the camera pivots during a drift.
    Arc(X,Y,73,135,405,Fade(Color::Black,.19f),19.6);
    Arc(X,Y,73,135,135+270*Rev,Fade(White,.19f),19.);
    Arc(X,Y,83,135,405,ChromeWhite,1.1);
    Arc(X,Y,63,135,405,ChromeWhite,1.1);
    Arc(X,Y,62,352,405,Color(1,.045f,.135f),2.45);
    for(int I=0;I<=50;++I)
    {
        const double Angle=135+I*5.4;
        const bool Main=I%5==0;
        const Color Hue=I>42 ? Fade(Red,.88f) : Main ? ChromeWhite : Light;
        Line(Mid+Polar(Main ? 78 : 80.5,Angle),Mid+Polar(83,Angle),Hue,Main ? 1.3 : .84);
        if(Main)
        {
            const Vec A=Mid+Polar(72.25,Angle);
            Text(FString::FromInt(I/5),A.X,A.Y,14,White,.5,22,true,1.03);
        }
    }
    for(double Angle:{135.,405.}) Line(Mid+Polar(63,Angle),Mid+Polar(83,Angle),ChromeWhite,1.1);
    Text(TEXT("RPM × 1000"),X,566,10.5,Light,.5);
    Needle(Mid,135+270*Rev,86);
    const FString Gear=View.gear<0 ? TEXT("R") : SpeedNow<1 ? TEXT("N") : FString::FromInt(View.gear);
    Badge(Cog,X-11,626,8.7,White);
    const double Kick=RivWay::Smooth(View.shift/.18);
    Text(Gear,X+5,626,19+Kick*4,White,.5);
    Line(X-21,637,X+21,637,ChromeWhite,1.1);
    Text(FString::FromInt(SpeedNow),X,655,36,White,.5,86,false,.805);
    Text(P.settings.miles ? TEXT("mph") : RIV_TEXT("км/год"),X,678,12.5,White,.5);
    const double Life=View.energy;
    const Color Health=Life>.25 ? Fade(White,.9f) : Fade(Red,float(.73+.24*std::sin(G.Clock*6)));
    Arc(X,Y,113,321,399,Light);
    Arc(X,Y,119,321,399,Light);
    Arc(X,Y,116,399-78*Life,399,Health,4.4);
    for(int I=0;I<=4;++I)
        Line(Mid+Polar(120,321+I*19.5),Mid+Polar(123,321+I*19.5),Light,.92);
    Badge(Service,1187,599,8,Health);
    Text(FString::FromInt(int(std::ceil(S.health))),1220,600,13.5,Health,.5,27);
    constexpr double BX=940,BY=630;
    const Vec N2O(BX,BY);
    const double Fuel=View.boost;
    Dot(BX,BY,40,Fade(Color::Black,.23f));
    if(S.boosting) Glow(BX,BY,71,65,Fade(Blue,.22f));
    Arc(BX,BY,40,135,405,ChromeWhite,1.34);
    Arc(BX,BY,35.8,135,135+270*Fuel,Fade(S.boosting ? Blue : White,.58f),4.8);
    for(int I=0;I<=8;++I)
        Line(N2O+Polar(I%4==0 ? 32.5 : 36.5,135+33.75*I),N2O+Polar(40,135+33.75*I),ChromeWhite,1.);
    Needle(N2O,135+270*Fuel,38);
    Text(TEXT("N"),BX-7.4,664,16,White,.5);
    Text(TEXT("2"),BX,668,10,White,.5);
    Text(TEXT("O"),BX+7.4,664,16,White,.5);
    Text(TEXT("0"),BX-32,662,11,White,.5);
    Text(TEXT("1"),BX+32,662,11,White,.5);
    Text(TEXT("½"),BX,BY-48,11,ChromeWhite,.5);
    Text(RivText::Format(TEXT("%.1f с"),S.nitro),BX,645,13.5,White,.5,41);
    if(View.driftHold>1.0 || S.boosting)
    {
        const auto Hue=S.boosting ? Color(.3f,.78f,1) : White;
        Text(S.boosting ? RIV_TEXT("НІТРО") : RIV_TEXT("ДРИФТ"),958,563,14,Hue,.5,70);
    }
    constexpr double DialY=490;
    Gradient(972,DialY-16,116,32,Fade(Ink,0),Fade(Color::Black,.28f));
    Gradient(1088,DialY-16,116,32,Fade(Color::Black,.28f),Fade(Ink,0));
    const TCHAR* Abbr[]={RIV_TEXT("ХВИЛЯ"),RIV_TEXT("ТУРБО"),RIV_TEXT("ЕМІ"),RIV_TEXT("ГЛУШ."),RIV_TEXT("МІНА"),RIV_TEXT("ЩИТ"),RIV_TEXT("ШИПИ")};
    for(int I=0;I<2;++I)
    {
        const double Sign=I ? 1. : -1.,U=X+Sign*72;
        const auto Id=int(P.Current().slots[I]);
        const bool Busy=S.cooldown[I]>0;
        const auto Ready=S.ammo[I]<=0 ? Fade(White,.4f) : Busy ? Fade(White,.57f) : White;
        const double Start=I ? -114 : 66;
        Arc(U,DialY,13.4,Start,Start+228,Ready,1.35);
        Text(FString::FromInt(S.ammo[I]),U,DialY,17,Ready,.5,14);
        Text(I==0 ? TEXT("Q") : TEXT("X"),U+Sign*20,DialY,12.5,ChromeWhite,.5);
        const auto Value=Busy ? FString::Printf(TEXT("%.1f"),S.cooldown[I]) : FString(Abbr[Id]);
        Text(Value,X+Sign*34,DialY,15.5,Ready,.5,51);
    }
    Line(X,DialY-6,X,DialY+6,Light);
}

void Dash::Radar()
{
    constexpr double CX=165,CY=583,R=84;
    const Vec Middle(CX,CY);
    const auto& Car=Player.State;
    const Point Centre{Car.x,Car.y},Forward{std::cos(Car.heading),std::sin(Car.heading)},Right=Forward.normal();
    const double Scale=(R-9)/(242+std::abs(Car.speed)*2.6);
    auto Transform=[&](Point A)
    {
        const auto Delta=A-Centre;
        return Vec(Delta.dot(Right),-Delta.dot(Forward))*Scale;
    };
    // Merge connected segments before drawing. Each bend then has a single
    // join instead of a series of overlapping, sparkling line ends.
    TArray<Vec> Path;
    Path.Reserve(128);
    constexpr double Clip=R-10;
    auto Trail=[&](Vec A,Vec B,auto&& Flush)
    {
        const auto V=B-A;
        const double Length=V.SizeSquared();
        if(Length<.00001) return;
        const double M=Vec::DotProduct(A,V);
        const double Disc=M*M-Length*(A.SizeSquared()-Clip*Clip);
        if(Disc<0) return;
        const double Root=std::sqrt(Disc);
        const double In=FMath::Max(0.,(-M-Root)/Length);
        const double Out=FMath::Min(1.,(-M+Root)/Length);
        if(Out<=In) return;
        const Vec Start=Middle+A+V*In;
        if(Path.Num() && (Path.Last()-Start).SizeSquared()>.01) Flush();
        if(!Path.Num()) Path.Add(Start);
        const Vec Next=Middle+A+V*Out;
        if((Path.Last()-Next).SizeSquared()>.012) Path.Add(Next);
        if(Out<1) Flush();
    };
    Dot(CX,CY,R+1,Fade(Ink,.31f));
    bool Main=false;
    auto DrawStreet=[&] {
        if(Path.Num()>1)
        {
            // Keep the dial transparent. Darken only the road corridor so
            // bright lane paint cannot wash out its silhouette.
            Stroke(Path,Fade(Ink,.54f),Main ? 10.5 : 8.6,3.3);
            Stroke(Path,Fade(Ink,.61f),Main ? 6.6 : 5.4);
            Stroke(Path,Fade(White,Main ? .68f : .56f),Main ? 4.1 : 2.9);
        }
        Path.Reset();
    };
    for(const auto& Segment:RivWay::Roads())
    {
        const auto Delta=Segment.a-Centre;
        const double Reach=Clip/Scale+Segment.length;
        if(Delta.dot(Delta)>Reach*Reach) continue;
        if(Main!=Segment.main()) { DrawStreet(); Main=Segment.main(); }
        Trail(Transform(Segment.a),Transform(Segment.b),DrawStreet);
    }
    DrawStreet();
    if(G.Alert>.001)
    {
        // Pink-red light inside the rim. All stops join in one translucent
        // mesh. The road, GPS route and car stay readable through the pulse.
        const double Pulse=.5-.5*std::cos(2*RivWay::Pi*G.Clock/1.17);
        const double Level=RivWay::Smooth(G.Alert)*(.26+.49*Pulse);
        Halo(CX,CY,R-10,Color(1.f,.034f,.098f,float(Level)));
    }
    // Draw service lanes below the route, just like the through roads.
    Main=false;
    for(const auto& Site:RivWay::Roadside(P.police))
        if(Site.OnLevel(Car))
            if(Site.bay && (Site.Centre()-Centre).length()<610)
            {
                Path.Reset();
                Vec Last=Transform(Site.lane.Ahead(-108).Centre());
                for(double Along=-100;Along<=108;Along+=8)
                {
                    const auto Next=Transform(Site.lane.Ahead(Along).At((Site.bay->edge+6)*RivWay::Smooth((108-std::abs(Along))/75)));
                    Trail(Last,Next,DrawStreet);
                    Last=Next;
                }
                DrawStreet();
            }
    auto DrawGPS=[&] {
        if(Path.Num()>1)
        {
            Stroke(Path,Fade(Ink,.86f),6.7,1.);
            Stroke(Path,Fade(Mint,.39f),8.4,3.7);
            Stroke(Path,Color(.22f,1,.39f),3.15);
        }
        Path.Reset();
    };
    if(S.Mission().gates && S.cleared<S.Mission().gates && S.Kind()!=RivWay::Event::Duel)
    {
        Vec Last=Transform(S.route.At(S.progress).Centre());
        const double End=FMath::Min(S.progress+745,S.route.length);
        for(double U=S.progress;U<End;U+=10)
        {
            const auto Next=Transform(S.route.At(FMath::Min(U+10,End)).Centre());
            Trail(Last,Next,DrawGPS);
            Last=Next;
        }
        DrawGPS();
    }
    else if(G.GPS.Active() && !G.Solo)
    {
        Vec Last(0,0);
        for(const auto Pt:G.GPS.path)
        {
            const auto Next=Transform(Pt);
            if(Last.SizeSquared()<(R+24)*(R+24) || Next.SizeSquared()<(R+24)*(R+24)) Trail(Last,Next,DrawGPS);
            else if(Path.Num()) DrawGPS();
            Last=Next;
        }
        DrawGPS();
    }
    auto Pin=[&](Point A,int Symbol,Color Tint,bool AtEdge=false)
    {
        auto Offset=Transform(A);
        if(Offset.Size()>R-7)
        {
            if(!AtEdge) return;
            Offset=Offset.GetSafeNormal()*(R-8);
        }
        const Vec Pos=Middle+Offset;
        Glow(Pos.X,Pos.Y,13,13,Fade(Ink,.8f));
        Badge(Symbol,Pos.X,Pos.Y,Symbol==Flag ? 9 : 8,Tint);
    };
    for(const auto& Site:RivWay::Roadside(P.police))
        if(Site.OnLevel(Car))
        {
            Pin(Site.Centre(),Site.garage>=0 ? (P.police ? Law : House) : Pump,
                Site.garage>=0 ? (P.police ? Blue : White) : S.ServiceWait()>0 ? Muted : Color(1,.85f,.5f));
        }
    if(!S.Mission().gates)
    {
        for(int I=0;I<RivWay::EventCount;++I)
        {
            const auto& E=RivWay::Events[I];
            if((E.start-Centre).length()>780) continue;
            if(E.Available(P.police) && E.kind!=RivWay::Event::Cruise)
                Pin(RivWay::IslandGuide::At(I).Centre(),EventSymbol(I),Mint);
        }
        if(G.GPS.Active() && !G.Solo) Pin(G.GPS.path.back(),Place,Mint);
    }
    else if(S.cleared<S.Mission().gates)
    {
        const int N=S.cleared+1;
        const auto Gate=S.route.At(S.route.Gate(N)).Centre();
        if(N==S.Mission().gates) Pin(Gate,Flag,White,true);
        else
        {
            const Vec Spot=Transform(Gate);
            if(Spot.Size()<R-9)
            {
                Glow(CX+Spot.X,CY+Spot.Y,9,9,Fade(Mint,.52f));
                Dot(CX+Spot.X,CY+Spot.Y,3.5,Mint);
            }
        }
    }
    for(const auto& B:S.bots)
    {
        if(!B.active || B.finished || (B.body.mainRoad!=Car.mainRoad && RivWay::DeckRise(Centre)>4)) continue;
        const auto Offset=Transform(B.Pos());
        if(Offset.Size()>R-6) continue;
        const Vec At=Middle+Offset;
        if(B.role==RivWay::Role::Civilian) { Dot(At.X,At.Y,1.55,Fade(White,.56f)); continue; }
        const double Angle=(B.body.heading-Car.heading)*180/RivWay::Pi;
        const auto Hue=B.Cop() ? (B.Responding() && std::sin(G.Clock*16)>0 ? Red : Blue) : Amber;
        Badge(Arrow,At.X,At.Y,6.7,Fade(Color::Black,.7f),Angle);
        Badge(Arrow,At.X,At.Y,5.4,Hue,Angle);
    }
    if(Player.Lobby)
        if(const auto* Friend=Player.Lobby->Other()) Pin({Friend->x,Friend->y},Person,Mint,true);
    Glow(CX,CY,15,14,Fade(Ink,.57f));
    Badge(Arrow,CX,CY,11,Fade(Color::Black,.85f));
    Badge(Arrow,CX,CY,8.8,White);
    const double N=-Car.heading*180/RivWay::Pi-180;
    for(int I=0;I<4;++I)
    {
        const double A=N+I*90;
        Arc(CX,CY,R,A+6,A+84,Fade(White,.83f),1.24);
        for(int Sign:{-1,1}) Line(Middle+Polar(R,A+Sign*6),Middle+Polar(R+4,A+Sign*6),Fade(White,.69f),1.2);
        for(int J=1;J<=5;++J)
            Line(Middle+Polar(R+1,A+J*15),Middle+Polar(R+(J==3 ? 4.5 : 2.3),A+J*15),Fade(White,.5f));
        if(I) Dot(CX+Polar(R+1,A).X,CY+Polar(R+1,A).Y,1.25,White);
    }
    const Vec North=Middle+Polar(R+2,N);
    Text(TEXT("N"),North.X,North.Y,13,White,.5);
}

void Dash::WorldTag(const FString& Label,Vec Centre,double Width,double Size,float Opacity)
{
    Shade(Centre.X-Width*.5,Centre.Y-Size*.75,Width,Size*1.5,.34*Opacity,12);
    Text(Label,Centre.X,Centre.Y,Size,Fade(White,Opacity),.5,Width-6);
}
void Dash::Markers()
{
    auto* Controller=Player.GetWorld()->GetFirstPlayerController();
    const auto& Car=Player.State;
    const Point Here{Car.x,Car.y};
    auto Project=[&](Point P1,bool Over,double Height,Vec& Out)
    {
        Vec ScreenPoint;
        const FVector World(P1.x*100,P1.y*100,(RivWay::Surface(P1,Over)+Height)*100);
        if(!Controller || !Controller->ProjectWorldLocationToScreen(World,ScreenPoint,true)) return false;
        Out=(ScreenPoint-Vec(L,T))/K;
        return Out.X>=-120 && Out.X<=1400 && Out.Y>-200 && Out.Y<760;
    };
    if(Player.Lobby)
    {
        if(const auto* Friend=Player.Lobby->Other())
        {
            const Point At{Friend->x,Friend->y};
            Vec Spot;
            const double Range=(At-Here).length();
            if(Range<260 && Project(At,Friend->mainRoad,2.65,Spot))
            {
                const auto Name=Player.Lobby->FriendName();
                WorldTag(Name,Spot-Vec(0,19),RivWay::Limit(20+8*Name.Len(),50,178),17);
                Badge(TipDown,Spot.X,Spot.Y-2,7,White);
            }
            WorldTag(Player.Lobby->FriendName()+TEXT("   /   ")+Distance(Range),Vec(186,96),248,17);
        }
        if(Player.Lobby->Waiting() || (G.Solo && S.phase==RivWay::Phase::Results))
        {
            Message(Player.Lobby->Other() ? RIV_TEXT("Чекаємо на господаря   /   L   соло") :
                RIV_TEXT("Приєднання…   /   L   вийти"),640,180,480,1,1);
        }
    }
    // Traffic runs on the host. Its upgrades can differ from the visitor's.
    const auto RoadSetup=G.Solo && Player.Lobby && Player.Lobby->Other()
        ? Player.Lobby->Style().Look() : P.Current();
    for(int I=RivWay::CivilCount;I<RivWay::BotCount;++I)
    {
        const auto& B=S.bots[I];
        if(!B.active || B.finished || B.role==RivWay::Role::Civilian) continue;
        const double D1=(B.Pos()-Here).length();
        if(D1>155 || (B.body.mainRoad!=Car.mainRoad && RivWay::DeckRise(Here)>4)) continue;
        Vec Spot;
        if(!Project(B.Pos(),B.body.mainRoad,2.15,Spot) || Spot.Y<115) continue;
        const Color Tint=B.Cop() ? Blue : S.Suspect(I) ? Red : Amber;
        const double R=RivWay::Limit(80-D1*.75,14,74);
        const double Health=RivWay::BuildPerformance(B.model,RoadSetup).armour;
        const float Visible=float(RivWay::Smooth((155-D1)/56.));
        const double Life=RivWay::Limit(B.health/Health,0,1);
        Glow(Spot.X,Spot.Y,R*.85,10,Fade(Color::Black,.46f*Visible));
        Line(Spot.X-R*.5,Spot.Y,Spot.X+R*.5,Spot.Y,Fade(Color::Black,.63f*Visible),4.6);
        Line(Spot.X-R*.5,Spot.Y,Spot.X-R*.5+R*Life,Spot.Y,Fade(Life<.28 ? Red : White,Visible),2.5);
        Badge(Chevron,Spot.X,Spot.Y-10.5,8.5,Fade(Tint,Visible),180);
    }
    for(const auto& Trap:S.traps)
    {
        if(Trap.remaining<=0 || (Trap.pos-Here).length()>80) continue;
        Vec A;
        if(Project(Trap.pos,Trap.main,.28,A)) Badge(Trap.spikes ? Spikes : Mine,A.X,A.Y,14,Red);
    }
    const bool Alert=S.arrest>.02 || S.lockOn>.02 || S.escape>.02 || S.disabled>.02 ||
        (S.notice==Notice::Start && S.noticeTime>0);
    const bool Points=S.DriftMetres()>.1 || (S.lastAward && S.awardTime>0) || S.multiplier>1;
    auto IconAt=[&](RivWay::Lane Road,int Kind,Color Tint,const RivWay::ServiceBay* Bay=nullptr)
    {
        const auto Dist=((Bay ? Bay->Pump() : Road.Centre())-Here).length();
        if(Dist>185 || (Car.mainRoad!=Road.Road().main() && RivWay::DeckRise(Here)>4)) return;
        Vec A;
        if(Project(Bay ? Bay->Pump() : Road.At(4.5),Road.Road().main(),Bay ? 8.5 : 3.7,A))
        {
            if(FMath::Abs(A.X-640)<204 && ((Alert && A.Y>178 && A.Y<280) ||
                (Points && A.Y>105 && A.Y<218))) return;
            Dot(A.X,A.Y,15,Fade(Ink,.45f)); Badge(Kind,A.X,A.Y,12,Tint);
            if(Dist<90) WorldTag(Distance(Dist),A+Vec(0,29),51,15);
        }
    };
    for(const auto& Stop:RivWay::Roadside(P.police))
        if((Stop.Centre()-Here).length()<230 && Stop.OnLevel(Car))
            IconAt(Stop.lane,Stop.garage<0 ? Pump : P.police ? Law : House,
                   Stop.garage<0 ? S.ServiceWait()>0 ? Muted : Mint : P.police ? Blue : White,Stop.bay);
    if(!S.Mission().gates)
    {
        for(int I=0;I<RivWay::EventCount;++I)
        {
            const auto& E=RivWay::Events[I];
            if((E.start-Here).length()>540) continue;
            if(E.Available(P.police) && E.kind!=RivWay::Event::Cruise)
                IconAt(RivWay::StartLine(I),EventSymbol(I),Accent);
        }
        return;
    }
    if(S.cleared>=S.Mission().gates) return;
    const int Next=S.cleared+1;
    const double Dist=S.route.Gate(Next);
    const auto Gate=S.route.At(Dist);

    const bool Last=Next==S.Mission().gates;
    const double Gap=(Gate.Centre()-Here).length();
    // The waypoint and finish are the same narrow, white shaft. Anchor its
    // base to the correct road deck, even on bridges or a steep slope.
    Vec Base;
    if(Gap<1050 && Project(Gate.Centre(),Gate.Road().main(),.10,Base))
    {
        const double A=RivWay::Smooth((1050-Gap)/240)*RivWay::Smooth((Gap-8)/19);
        const double Width=RivWay::Limit(230./FMath::Max(1.,Gap),1.75,5.);
        const double Height=RivWay::Limit(10700./FMath::Max(1.,Gap),79.,224.);
        const Vec Cap(Base.X,FMath::Max(184.,FMath::Min(Base.Y-62.,FMath::Max(281.,Base.Y-Height))));
        const double Pulse=.77+.23*std::cos(G.Clock*5);
        if(Base.Y>Cap.Y+5)
        {
            for(int I=4;I>=0;--I)
                Line(Base,Cap,Fade(White,float(A*(I==0 ? .77 : .076*Pulse))),Width*(1+I*.94));
            Glow(Base.X,Base.Y,42,6,Fade(White,float(.4*A)));
            Glow(Cap.X,Cap.Y,40,23,Fade(White,float(.72*Pulse*A)));
            Glow(Cap.X,Cap.Y,142,4,Fade(Color(.46f,.8f,1.f),float(.62*A)));
            Glow(Cap.X,Cap.Y,13,9,Fade(White,float(A)));
            Vec Label=Cap;
            const double Exclude=Last ? 315 : 221;
            if(((Alert && Cap.Y>222 && Cap.Y<(Last ? 338 : 308)) ||
                (Points && Cap.Y<(Last ? 279 : 252))) && FMath::Abs(Cap.X-640)<Exclude)
            {
                Label.X=640+(Cap.X<565 ? -Exclude : Exclude);
                Line(Cap,Label,Fade(White,float(.45*A)),1.);
            }
            if(Last)
            {
                Gradient(Label.X-248,Label.Y-68,248,62,Fade(Color::Black,0),Fade(Color::Black,float(.43*A)));
                Gradient(Label.X,Label.Y-68,248,62,Fade(Color::Black,float(.43*A)),Fade(Color::Black,0));
                Text(RIV_TEXT("ФІНІШ"),Label.X,Label.Y-36,37,Fade(White,float(A)),.5);
                Badge(Flag,Label.X-118,Label.Y-35,24,Fade(White,float(A)));
            }
            else
            {
                WorldTag(Distance(Gap),Label-Vec(0,30),80,18,float(A));
                Badge(TipDown,Label.X,Label.Y-10,8,Fade(White,float(A)));
            }
        }
    }
    if(Gap>25 && S.progress>=Dist-1.5)
    {
        WorldTag(RIV_TEXT("Точку пропущено   /   R"),Vec(640,Alert ? 304 : 215),224,18);
    }
}
void Dash::Navigator()
{
    auto Cue=[&](Point Aim)
    {
        const auto& Car=Player.State;
        const Point Delta=Aim-Point{Car.x,Car.y};
        if(Delta.length()<2) return;
        const double Dir=std::remainder(Delta.heading()-Car.heading,2*RivWay::Pi)*180/RivWay::Pi;
        const float Alpha=float(RivWay::Smooth((std::abs(Dir)-9.)/11.));
        if(Alpha<=.001f) return;
        const auto At=Vec(165,583)+Polar(103,Dir-90);
        Glow(At.X,At.Y,29,27,Fade(Color::Black,.51f*Alpha));
        Badge(WayTurn,At.X,At.Y,17,Fade(Mint,Alpha),Dir);
        if(std::abs(Dir)>103)
            WorldTag(RIV_TEXT("РОЗВОРОТ"),Vec(165,367),117,17,float(RivWay::Smooth((std::abs(Dir)-103.)/15.)));
    };
    if(S.Mission().gates)
    {
        Shade(101,395,119,75,.17,29);
        if(S.Kind()==RivWay::Event::Duel) Text(RIV_TEXT("ВІЛЬНИЙ МАРШРУТ"),157,421,16,White,.5);
        else
        {
            Text(RIV_TEXT("КОНТРОЛЬНІ ТОЧКИ"),157,403,15,White,.5);
            Text(FString::Printf(TEXT("%d / %d"),S.cleared,S.Mission().gates),157,426,23+G.Dials.gateFlash*6,White,.5);
        }
        Line(97,443,216,443,Chrome);
        Badge(Place,117,460,9,Mint);
        const Point Driver{Player.State.x,Player.State.y};
        const auto Gap=S.Kind()==RivWay::Event::Duel ? (S.route.At(S.route.length).Centre()-Driver).length() :
            S.route.length-S.progress;
        Text(Distance(Gap),132,460,18,Mint);
        if(S.cleared<S.Mission().gates)
        {
            Cue(S.route.At(S.Kind()==RivWay::Event::Duel ? S.route.length :
                FMath::Min(S.progress+126,S.route.length)).Centre());
        }
    }
    else if(S.phase==RivWay::Phase::Drive)
    {
        if(G.GPS.Active() && !G.Solo)
            Cue(G.GPS.Ahead(RivWay::Limit(44.+1.55*std::abs(Player.State.speed),44.,178.)));
        const int Id=S.NearbyEvent(Player.State,80);
        const int Garage=RivWay::NearbyGarage(Player.State,42,P.police);
        if(Garage>=0 && !G.Solo)
        {
            Shade(46,398,240,62,.28,21);
            Text(LocationName(Garage,P.police),58,417,17,White,0,226);
            Button(TEXT("E"),P.police ? RIV_TEXT("У штаб") : RIV_TEXT("У гараж"),58,443);
        }
        else if(!S.pursuit && Id>0 && !G.Solo)
        {
            Shade(46,404,240,61,.28,21);
            Text(Events[Id],58,422,17,White,0,228);
            Button(TEXT("E"),RIV_TEXT("Почати подію"),59,448);
        }
        else if(G.GPS.Active() && !G.Solo)
        {
            Shade(56,408,207,53,.27,19);
            Text(G.GPS.goal>=RivWay::EventCount ? RIV_TEXT("ЗАПРАВКА") : Events[G.GPS.goal],159,421,16,White,.5,199);
            Text(Distance(G.GPS.length),159,447,19,Mint,.5);
        }
        else { Shade(100,437,127,28,.24,16); Button(TEXT("M"),RIV_TEXT("Карта подій"),108,451); }
        if(!G.Solo && S.suspects)
        {
            Button(TEXT("H"),RIV_TEXT("Завершити погоню"),558,553);
            Text(RivText::Format(TEXT("ПОРУШНИКІВ     %d     /     ЗАТРИМАНО     %d"),S.Suspects(),S.busts),640,119,18,White,.5);
        }
        else if(!G.Solo && !S.pursuit && S.NearbyRival(Player.State,105)>=0)
            Button(TEXT("H"),P.police ? RIV_TEXT("Увімкнути сирену") : RIV_TEXT("Викликати на дуель"),561,553);
    }
    TimeBoard();
}
void Dash::TimeBoard()
{
    if(S.phase!=RivWay::Phase::Running)
    {
        if(!G.Solo && (S.clock<8 || S.taskTime>0 || S.suspects)) Objectives(927,48,280);
        return;
    }
    const double SlideX=72*(1-RivWay::Smooth(G.PageAge/.26));
    const double Right=1205+SlideX;
    Glow(Right-51,79,186,110,Fade(Color::Black,.44f));
    if(S.Racing())
    {
        Text(RIV_TEXT("ПОЗ."),Right-85,58,19,White,1);
        const auto PlaceNow=S.Position();
        const auto Tint=Medal(4-PlaceNow);
        Badge(Flag,Right-99,83,12,Tint);
        Text(FString::Printf(TEXT("%d/%d"),PlaceNow,S.grid+1),Right,78,60,White,1,83,false,.86);
    }
    else if(S.RacePolice())
    {
        Text(RIV_TEXT("ЗАТРИМАНО"),Right-89,61,18,White,1);
        Badge(Law,Right-102,87,14,Blue);
        Text(FString::Printf(TEXT("%d/%d"),S.busts,S.grid),Right,78,55,White,1,83);
    }
    else Text(S.Kind()==RivWay::Event::Escape ? RIV_TEXT("ВІДІРВІТЬСЯ") : RIV_TEXT("НА ЧАС"),Right,69,26,White,1);
    Badge(Clock,Right-10,140,11,White);
    Text(Time(S.elapsed+S.penalty),Right-32,140,25,White,1);
    if(S.Mission().gold) Text(FString(RIV_TEXT("Золото   "))+Time(S.Mission().gold),Right,173,18,Gold,1);
    if(S.penalty>0) Text(RivText::Format(TEXT("+%d с"),int(S.penalty)),Right,196,17,Red,1);
    // The live objective stays compact during a pursuit, leaving a clear view
    // of the next gate. The detailed list is always available on the map.
    Shade(Right-237,265,248,41,.24,22);
    Badge(EventSymbol(S.event),Right-12,285,11.5,White);
    Text(Events[S.event],Right-34,285,17,White,1,200);
    if(S.taskTime>0 && !G.Solo)
    {
        const float A=float(RivWay::Smooth(S.taskTime/.42));
        const FString Title=S.listPrize ? (P.police ? FString(RIV_TEXT("НАКАЗ ВИКОНАНО    + ")) : FString(TEXT("SPEEDLIST    + ")))+
            Money(S.listPrize) : FString(RIV_TEXT("ЦІЛЬ ВИКОНАНО"));
        Glow(Right-142,324,185,34,Fade(Color::Black,.62f*A));
        Text(Title,Right,324+(1-A)*8,18,Fade(S.listPrize ? Gold : Mint,A),1,314);
    }
}
void Dash::Score()
{
    const double Y=37-20*(1-RivWay::Smooth(G.PageAge/.27));
    Graphic(ScorePlate,640,Y+32.5,260,67,Fade(Color::Black,.27f));
    Gradient(545,Y+64,95,1.15,Fade(White,0),Fade(White,.53f));
    Gradient(640,Y+64,95,1.15,Fade(White,.53f),Fade(White,0));
    Line(541,Y,739,Y,Fade(White,.32f),.93);
    if(G.Alert>.01)
    {
        const auto Cycle=.5+.5*std::sin(G.Clock*11);
        for(int I=0;I<2;++I)
        {
            const double X=I ? 719 : 561;
            const auto Signal=I ? Blue : Red;
            const float A=float(G.Alert*(I ? Cycle : 1-Cycle));
            Glow(X,Y+21,46,19,Fade(Signal,A*.74f));
            Glow(X,Y+21,36,3,Fade(Signal,A*.94f));
            Glow(X,Y+21,18,2,Fade(White,A*.70f));
        }
    }
    if(!P.police)
    {
        Badge(Heat,578,Y+51,10,Amber);
        Text(FString::FromInt(S.heat),595,Y+51,19,Amber);
    }
    else Badge(Law,584,Y+50,12,Blue);
    const double Kick=RivWay::Smooth(G.Dials.scoreFlash/.46);
    Text(Money(FMath::RoundToInt(G.Dials.points)),721,Y+51,20+3*Kick,Gold,1,108);
    const auto State=P.police ? S.suspects || S.RacePolice() ? RIV_TEXT("ПОГОНЯ") : RIV_TEXT("ПАТРУЛЬ") :
        S.pursuit ? RIV_TEXT("ПЕРЕСЛІДУВАННЯ") : RIV_TEXT("ОЧКИ ЗАЇЗДУ");
    Text(State,640,Y+21,14,White,.5,133);
}
void Dash::Reward()
{
    const auto& Dials=G.Dials;
    const bool Sliding=S.DriftMetres()>.1;
    const bool Live=Sliding || (S.lastAward && S.awardTime>0);
    if(!Live && S.multiplier<=1) return;
    const double Pop=RivWay::Smooth(Dials.scoreFlash/.46);
    const float A=Sliding ? 1.f : float(RivWay::Smooth(S.awardTime/.51));
    const float U=FMath::Max(S.multiplier>1 ? .51f : .0f,A);
    const double Y=173+(1-U)*5;
    Glow(640,Y,65+129*A,48,Fade(Color::Black,.50f*U));
    const double Phase=Sliding ? std::fmod(S.DriftMetres()/80.,1.) : S.awardTime>0 ? S.awardTime/1.65 : .21;
    Arc(640,Y,24+Pop*3,-90,270,Fade(White,.23f*U),2.6);
    Arc(640,Y,24+Pop*3,-90,-90+360*Phase,Fade(White,.79f*U),2.4);
    Text(FString::Printf(TEXT("×%d"),S.multiplier),640,Y,29+4*Pop,Fade(White,U),.5,44);
    if(A<.002f) return;
    const bool DriftBonus=Sliding || (S.bonus==Notice::Drift && Dials.driftHold>0);
    const auto BonusName=Sliding ? RIV_TEXT("Дрифт") : Notices[int(S.bonus)];
    Text(BonusName,604-7*Pop,Y-(DriftBonus ? 10 : 0),19,Fade(White,A),1,157);
    if(DriftBonus) Text(Distance(Dials.skid),604,Y+11,17,Fade(White,A),1,146);
    const int Price=Sliding ? int(S.DriftMetres())*S.multiplier : S.lastAward;
    Text(FString::FromInt(Price),677+Pop*8,Y,26+Pop*3,Fade(Gold,A),0,127);
}
void Dash::Warnings()
{
    if(S.arrest<=.02 && S.lockOn<=.02 && S.escape<=.02 && S.disabled<=.02) return;
    const bool Good=S.escape>.02 || P.police;
    const Color Signal=Good ? Mint : Red;
    const FString Label=S.arrest>.02 ? RIV_TEXT("ЗАТРИМАННЯ") : S.disabled>.02 ? RIV_TEXT("ЕЛЕКТРОНІКУ ВИМКНЕНО") :
        S.lockOn>.02 ? RIV_TEXT("НАВЕДЕННЯ ЕМІ") : RIV_TEXT("ВТЕЧА");
    const double Ratio=S.arrest>.02 ? S.arrest/(P.police ? 1.6 : 3.) : S.disabled>.02 ? S.disabled/1.75 :
        S.lockOn>.02 ? S.lockOn : S.escape/5.5;
    const double Width=162+47*RivWay::Smooth(Ratio*4);
    Gradient(640-Width,219,Width,45,Fade(Color::Black,0),Fade(Color::Black,.45f));
    Gradient(640,219,Width,45,Fade(Color::Black,.45f),Fade(Color::Black,0));
    Text(Label,640,240,23,Signal,.5,364);
    Bar(536,262,208,Ratio,Signal,2.7);
    if(S.lockOn>.02 && !Good)
    {
        const double Gap=21+74*(1-S.lockOn);
        const double Y=501+7*std::sin(G.Clock*2);
        const auto Hue=S.lockOn>.79 ? Red : White;
        Round(630,Y-10,20,20,1.5,Hue,1.6);
        Soft(636,Y-4,8,8,.9,Hue,Hue);
        for(int Sign:{-1,1})
        {
            Line(640+Sign*15,Y,640+Sign*Gap,Y,Fade(Hue,.85f),1.3);
            Line(640+Sign*Gap,Y-10,640+Sign*Gap,Y+10,Hue,3.5);
        }
    }
}
void Dash::NoticeText()
{
    if(G.Solo && S.health<=0 && !S.crash.Active() && S.phase!=RivWay::Phase::Results)
    {
        Message(RIV_TEXT("Авто розбито   /   R або Y   повернутися до друга"),640,611,562,1,1);
        return;
    }
    if(S.noticeTime<=0 || S.notice==Notice::None || (S.notice==Notice::EmpWarning && S.lockOn>0)) return;
    const double In=RivWay::Smooth(G.Dials.noticeAge/.146);
    const float A=float(In*RivWay::Smooth(S.noticeTime/.285));
    FString Label=Notices[int(S.notice)];
    if(S.notice==Notice::Start && S.phase==RivWay::Phase::Running)
    {
        if(S.lockOn<=.04 && S.escape<=.04 && S.arrest<=.04 && S.disabled<=.04 && S.DriftMetres()<.1)
        {
            Message(RivText::Upper(Kinds[int(S.Kind())])+TEXT("   /   ")+Label,640,242,470,In,A);
        }
        return;
    }
    if(S.notice==Notice::Zone) Label+=RivText::Format(TEXT("    %d км/год"),S.value);
    else if(S.notice==Notice::Penalty) Label=RivText::Format(TEXT("Зіткнення   +%d с"),S.value);
    Message(Label,640,611,498,In,A);
    if(S.notice==Notice::Gate) Badge(Check,640,642,9,Fade(Mint,A));
}
void Dash::EventBriefing()
{
    const auto& Event=S.Mission();
    const int Kind=int(S.Kind());
    const double Age=3.8-S.countdown;
    const double Entry=RivWay::Smooth(Age/.32);
    const double End=RivWay::Smooth(S.countdown/.29);
    const float A=float(Entry*End);
    const Color Tone=Fade(White,A);
    const double Y=92-26*(1-Entry);
    const TCHAR* Mission[]={RIV_TEXT("Їдьте островом"),RIV_TEXT("Фінішуйте першим"),RIV_TEXT("Обійдіть суперників і поліцію"),
        RIV_TEXT("Покажіть найшвидший час"),RIV_TEXT("Одірвіться від поліції якнайшвидше"),RIV_TEXT("Дістаньтеся фінішу першим будь-якою дорогою"),
        RIV_TEXT("Зупиніть утікача до фінішу"),RIV_TEXT("Прибудьте вчасно. Зіткнення додають штрафний час"),
        RIV_TEXT("Затримайте якомога більше гонщиків")};
    Shade(109,Y,1062,108,.29*A,26);
    Soft(110,Y,1060,51,1.5,Fade(White,.01f*A),Fade(White,.09f*A));
    Line(114,Y,1166,Y,Fade(White,.38f*A),1.14);
    Line(114,Y+52,1166,Y+52,Fade(White,.32f*A),1.21);
    Badge(EventSymbol(S.event),143,Y+27,15,Fade(Mint,A));
    Text(Levels[Event.tier],171,Y+16,15,Tone,0,231);
    Text(Events[S.event],171,Y+36,17,Tone,0,242);
    Text(RivText::Upper(Kinds[Kind]),640,Y+27,29,Tone,.5,418);
    Text(Mission[Kind],640,Y+79,18,Tone,.5,535);
    for(int I=0;I<3;++I)
    {
        if(S.Kind()==RivWay::Event::Duel && I>0) break;
        const float FadeIn=float(RivWay::Smooth((Age-I*.082)/.26))*A;
        const double X=1116+63*(1-FadeIn),V=Y+23+I*52;
        const Color Hue=Fade(Medal(3-I),FadeIn);
        if(I==2) Shade(X-138,V-21,182,43,.28*FadeIn,11);
        const int Percentage=I==0 ? 100 : I==1 ? 70 : 50;
        const FString Threshold=Event.gold ? Time(Event.gold*(I==0 ? 1. : I==1 ? 1.28 : 1.65)) :
            S.Kind()==RivWay::Event::Sweep ? FString::Printf(TEXT("%d / %d"),3-I,S.grid) :
            RivText::Format(TEXT("%d місце"),I+1);
        Text(Threshold,X,V-9,17,Fade(White,FadeIn),1);
        Text(Money(Event.reward*Percentage/100),X,V+10,16,Hue,1);
        Badge(AwardMedal,X+25,V,19,Hue);
    }
    const int Digit=FMath::CeilToInt(S.countdown);
    const double Fraction=Digit-S.countdown;
    if(Digit<=3)
    {
        Glow(640,578,84,77,Fade(Color::Black,.53f*A));
        Arc(640,578,34,-90,270,Fade(White,.21f*A),1.5);
        Arc(640,578,34,-90,-90+360*Fraction,Tone,2.);
        Text(FString::FromInt(Digit),640,578,46+8*RivWay::Smooth(1-Fraction),Tone,.5,88);
    }
    if(S.Mission().gates) Text(Distance(S.route.length),640,643,18,Tone,.5);
    const double Crop=30*Entry*End;
    Rect(-L/K,-T/K,C.SizeX/K,T/K+Crop,Color::Black);
    Rect(-L/K,720-Crop,C.SizeX/K,T/K+Crop,Color::Black);
}
void Dash::Road()
{
    if(S.phase==RivWay::Phase::Intro) { EventBriefing(); return; }
    if(S.hitFlash>0) Fill(Fade(Red,float(FMath::Min(.22,S.hitFlash*.52))));
    if(S.pulse>0) Arc(640,429,(.84-S.pulse)*589,0,360,Fade(Blue,float(S.pulse)),7);
    if(S.shield>0) Arc(640,414,158,0,360,Fade(Mint,.45f),3);
    if(S.boosting)
    {
        const double Base=(G.Clock*1200);
        for(int I=0;I<23;++I)
        {
            const double A=I*137.51;
            const double Start=375+std::fmod(Base+I*51,320.);
            Line(Vec(640,327)+Polar(Start,A),Vec(640,327)+Polar(Start+79,A),Fade(Blue,.29f),1.7);
        }
    }
    Markers();
    Radar();
    Meters();
    Navigator();
    Shade(73,42,112,30,.22,13);
    Button(TEXT("Esc"),RIV_TEXT("Меню"),77,58);
    Score();
    Reward();
    Warnings();
    NoticeText();
    if(S.jammer>0 || S.shield>0 || S.turbo>0)
    {
        const auto Name=S.jammer>0 ? RIV_TEXT("ГЛУШНИК") : S.shield>0 ? RIV_TEXT("ЩИТ") : RIV_TEXT("ТУРБО");
        Text(RivText::Format(TEXT("%s     %.1f с"),Name,S.jammer>0 ? S.jammer : S.shield>0 ? S.shield : S.turbo),
             1189,416,17,Mint,1);
    }
}
}
