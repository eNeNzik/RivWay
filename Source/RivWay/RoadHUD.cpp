#include "Dashboard.h"
#include "DriveLobby.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace RivHUD
{
namespace
{
using Notice=RivWay::Notice;
const TCHAR* Notices[]={
    TEXT(""),TEXT("СТАРТ"),TEXT("Контрольну точку пройдено"),TEXT(""),TEXT("Середня швидкість"),
    TEXT("Авто відремонтовано   /   запас відновлено"),TEXT("Небезпечний обгін"),TEXT("Занос"),TEXT("Швидкість"),
    TEXT("Поліція почала переслідування"),TEXT("Поліція викликала підкріплення"),TEXT("Патруль відстав"),
    TEXT("Ви втекли від поліції"),TEXT("Поліція наводить ЕМІ"),TEXT("Удар ЕМІ"),TEXT("Влучання"),
    TEXT("Ударна хвиля"),TEXT("Турбо"),TEXT("Щит активовано"),TEXT("Сигнал заблоковано"),
    TEXT("Міну встановлено"),TEXT("Шипи на дорозі"),TEXT("Немає зарядів"),TEXT("Немає цілі попереду"),
    TEXT("Авто пошкоджено"),TEXT("Вас затримано"),TEXT("Порушника затримано"),TEXT("Зіткнення   +2 с"),
    TEXT("Повернення на трасу"),TEXT("Утікач зник"),TEXT("Електроніка недоступна"),TEXT("Атаку відбито"),
    TEXT("Пристрій перезаряджається"),TEXT("Розпочато переслідування")};
static_assert(UE_ARRAY_COUNT(Notices)==int(Notice::Siren)+1);
const TCHAR* Names[]={TEXT("ВИХОР"),TEXT("ШТОРМ"),TEXT("БУРАН"),TEXT("ІСКРА"),TEXT("САПСАН")};
}

void Dash::Meters()
{
    const int SpeedNow=FMath::RoundToInt(std::abs(Player.State.speed)*3.6);
    const auto Perf=P.Specs();
    const double Speed01=SpeedNow/Perf.top;
    const int Gear=FMath::Clamp(1+int(FMath::Max(0.,Speed01-.114)*7.),1,7);
    const double Engine=SpeedNow<2 ? .096 : RivWay::Limit(
        Gear==1 ? .096+Speed01*3.12 : .50+(Speed01-.114-(Gear-1)/7.)*2.96,.105,.995);
    const Vec Mid(1091,586);
    const Color Tone=S.boosting ? Blue : Accent;
    Dot(Mid.X,Mid.Y,92,Fade(Ink,.65f));
    Arc(Mid.X,Mid.Y,85,142,398,Fade(White,.45f),1.6);
    Arc(Mid.X,Mid.Y,67,142,398,Chrome);
    Arc(Mid.X,Mid.Y,76,142,142+256*Engine,Fade(White,.18f),16);
    Arc(Mid.X,Mid.Y,66,351,398,Red,3);
    for(int I=0;I<=50;++I)
    {
        const double Angle=142+I*5.12;
        const bool Main=I%5==0;
        Line(Mid+Polar(Main ? 78 : 81,Angle),Mid+Polar(85,Angle),I>42 ? Red : Main ? White : Chrome,Main ? 1.7 : 1);
        if(Main)
        {
            const Vec A=Mid+Polar(69,Angle);
            Text(FString::FromInt(I/5),A.X,A.Y,14,White,.5,0,true);
        }
    }
    const double Angle=142+Engine*256;
    Line(Mid-Polar(6,Angle),Mid+Polar(72,Angle),Fade(Tone,.18f),5);
    Line(Mid-Polar(6,Angle),Mid+Polar(77,Angle),Tone,2.6);
    Dot(Mid.X,Mid.Y,4.5,White);
    Text(TEXT("об/х × 1000"),Mid.X,555,11,Muted,.5);
    Text(Player.State.speed<-.25 ? TEXT("R") : SpeedNow ? FString::FromInt(Gear) : TEXT("N"),Mid.X,608,21,White,.5);
    Line(1064,620,1118,620,Chrome);
    Text(FString::Printf(TEXT("%03d"),SpeedNow),Mid.X,645,43,White,.5,89,true,.76);
    Text(TEXT("км/год"),Mid.X,673,13,Muted,.5);
    const double Life=S.health/Perf.armour;
    Arc(Mid.X,Mid.Y,107,332,404,Fade(White,.18f),5);
    Arc(Mid.X,Mid.Y,107,404-72*Life,404,Life>.28 ? White : Red,4);
    Badge(Armor,1213,583,10,Life>.28 ? White : Red);
    Text(FString::Printf(TEXT("%d"),int(std::ceil(S.health))),1213,603,14,White,.5);
    const Vec BoostPos(943,622);
    const double Fuel=S.nitro/Perf.nitro;
    Dot(BoostPos.X,BoostPos.Y,44,Fade(Ink,.65f));
    Arc(BoostPos.X,BoostPos.Y,40,132,410,Chrome,2);
    Arc(BoostPos.X,BoostPos.Y,37,132,132+Fuel*278,Blue,4);
    Line(BoostPos,BoostPos+Polar(32,132+Fuel*278),Tone,2);
    Dot(BoostPos.X,BoostPos.Y,3,White);
    Text(TEXT("N₂O"),BoostPos.X,651,15,White,.5);
    Text(FString::Printf(TEXT("%.1f с"),S.nitro),BoostPos.X,603,14,White,.5);
    for(int I=0;I<2;++I)
    {
        const double X=983+120*I;
        const double Y=464;
        const auto Id=int(P.Current().slots[I]);
        const Color Ready=S.ammo[I]==0 ? Muted : S.cooldown[I]>0 ? Chrome : White;
        Rect(X-19,Y-17,115,36,Fade(Ink,.56f));
        Arc(X,Y,13,0,360,Ready,1.5);
        Text(FString::FromInt(S.ammo[I]),X,Y,16,Ready,.5);
        Badge(Wave+Id,X+29,Y,10,Ready);
        Text(I==0 ? TEXT("Q") : TEXT("X"),X+83,Y,15,Accent,.5);
        if(S.cooldown[I]>0)
            Text(FString::Printf(TEXT("%.1f"),S.cooldown[I]),X+57,Y,15,Ready,.5);
        else Text(FString(Gadgets[Id]).Left(4).ToUpper(),X+57,Y,13,Ready,.5,33);
    }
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
    Dot(CX,CY,R+1,Fade(Color::Black,.26f));
    bool Main=false;
    auto DrawStreet=[&] {
        if(Path.Num()>1)
        {
            Stroke(Path,Fade(Color::Black,.39f),Main ? 6.2 : 4.7);
            Stroke(Path,Fade(White,Main ? .52f : .39f),Main ? 4.2 : 2.8);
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
    auto DrawGPS=[&] {
        if(Path.Num()>1)
        {
            Stroke(Path,Fade(Color::Black,.48f),5.2);
            Stroke(Path,Fade(Mint,.24f),7);
            Stroke(Path,Color(.18f,1,.33f),2.7);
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
            if(Last.SizeSquared()<(R+24)*(R+24)) Trail(Last,Next,DrawGPS);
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
    for(const auto& Site:RivWay::Roadside())
        if(Site.OnLevel(Car))
            Pin(Site.Centre(),Site.garage>=0 ? House : Pump,
                Site.garage>=0 ? White : S.ServiceWait()>0 ? Muted : Color(1,.85f,.5f));
    if(!S.Mission().gates)
    {
        for(int I=0;I<RivWay::EventCount;++I)
        {
            const auto& E=RivWay::Events[I];
            if((E.start-Centre).length()>780) continue;
            if(E.Available(P.police) && E.kind!=RivWay::Event::Cruise)
                Pin(RivWay::IslandGuide::At(I).Centre(),EventSymbol(I),Mint);
        }
        if(G.GPS.Active() && !G.Solo) Pin(G.GPS.path.back(),Place,Mint,true);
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
                Rect(Spot.X-90,Spot.Y-27,180,22,Glass);
                Text(Player.Lobby->FriendName(),Spot.X,Spot.Y-16,16,Mint,.5,166);
                Tri(Spot+Vec(-6,-3),Spot+Vec(6,-3),Spot+Vec(0,4),Mint);
            }
            Text(Player.Lobby->FriendName()+TEXT("   /   ")+Distance(Range),75,96,17,Mint,0,264);
        }
        if(Player.Lobby->Waiting() || (G.Solo && S.phase==RivWay::Phase::Results))
        {
            Rect(430,161,420,37,Glass);
            Text(Player.Lobby->Other() ? TEXT("Чекаємо на господаря   /   L   соло") :
                TEXT("Приєднання…   /   L   вийти"),640,180,18,White,.5);
        }
    }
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
        const double Health=B.role==RivWay::Role::Enforcer ? 125 : B.Cop() ? 85 : 75;
        Rect(Spot.X-R*.5-1,Spot.Y-1,R+2,5,Ink);
        Bar(Spot.X-R*.5,Spot.Y,R,B.health/Health,Tint,3);
        for(int J=0;J<2;++J)
        {
            const double V=Spot.Y-6-J*4;
            Line(Spot.X-5,V-3,Spot.X,V,Tint,2);
            Line(Spot.X,V,Spot.X+5,V-3,Tint,2);
        }
        if(D1<38)
        {
            const TCHAR* Role=B.role==RivWay::Role::Enforcer ? TEXT("БЛОКУВАЛЬНИК") :
                B.role==RivWay::Role::Interceptor ? TEXT("ПЕРЕХОПЛЮВАЧ") : TEXT("ПАТРУЛЬ");
            Text(B.Cop() ? Role : Names[I-RivWay::CivilCount],Spot.X,Spot.Y-24,14,White,.5,117);
        }
    }
    for(const auto& Trap:S.traps)
    {
        if(Trap.remaining<=0 || (Trap.pos-Here).length()>80) continue;
        Vec A;
        if(Project(Trap.pos,Trap.main,.28,A)) Badge(Trap.spikes ? Spikes : Mine,A.X,A.Y,14,Red);
    }
    auto IconAt=[&](RivWay::Lane Road,int Kind,Color Tint)
    {
        const auto Dist=(Road.Centre()-Here).length();
        if(Dist>185 || (Car.mainRoad!=Road.Road().main() && RivWay::DeckRise(Here)>4)) return;
        Vec A;
        if(Project(Road.At(4.5),Road.Road().main(),3.7,A))
        {
            Dot(A.X,A.Y,13,Fade(Ink,.86f)); Badge(Kind,A.X,A.Y,9,Tint);
            if(Dist<90) Text(Distance(Dist),A.X,A.Y+25,14,White,.5);
        }
    };
    for(const auto& Stop:RivWay::Roadside())
        if((Stop.Centre()-Here).length()<230 && Stop.OnLevel(Car))
            IconAt(Stop.lane,Stop.garage<0 ? Pump : House,
                   Stop.garage<0 ? S.ServiceWait()>0 ? Muted : Mint : White);
    if(!S.Mission().gates)
    {
        for(int I=0;I<RivWay::EventCount;++I)
        {
            const auto& E=RivWay::Events[I];
            if((E.start-Here).length()>540) continue;
            const auto Line1=E.Line();

            if(E.Available(P.police) && E.kind!=RivWay::Event::Cruise) IconAt(Line1,Flag,Accent);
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
            if(Last)
            {
                Gradient(Cap.X-167,Cap.Y-61,167,58,Fade(Ink,0),Fade(Ink,float(.46*A)));
                Gradient(Cap.X,Cap.Y-61,167,58,Fade(Ink,float(.46*A)),Fade(Ink,0));
                Text(TEXT("ФІНІШ"),Cap.X,Cap.Y-32,34,Fade(White,float(A)),.5);
                Badge(Flag,Cap.X-88,Cap.Y-32,16,Fade(White,float(A)));
            }
            else
            {
                Text(Distance(Gap),Cap.X,Cap.Y-21,18,Fade(White,float(A)),.5);
                Tri(Cap+Vec(-6,-11),Cap+Vec(6,-11),Cap+Vec(0,-5),Fade(White,float(A)));
            }
        }
    }
    if(Gap>25 && S.progress>=Dist-1.5)
    {
        Rect(495,199,290,31,Glass);
        Text(TEXT("Точку пропущено   /   R"),640,215,18,Amber,.5);
    }
}
void Dash::Navigator()
{
    if(S.Mission().gates)
    {
        if(S.Kind()==RivWay::Event::Duel) Text(TEXT("ВІЛЬНИЙ МАРШРУТ"),157,421,16,White,.5);
        else
        {
            Text(TEXT("КОНТРОЛЬНІ ТОЧКИ"),157,403,15,White,.5);
            Text(FString::Printf(TEXT("%d / %d"),S.cleared,S.Mission().gates),157,426,23,White,.5);
        }
        Line(97,443,216,443,Chrome);
        Badge(Place,117,460,9,Mint);
        Text(Distance(S.route.length-S.progress),132,460,18,Mint);
        if(S.cleared<S.Mission().gates)
        {
            const auto& Car=Player.State;
            const auto D1=S.route.At(FMath::Min(S.progress+126,S.route.length)).Centre()-Point{Car.x,Car.y};
            const double Dir=std::remainder(D1.heading()-Car.heading,2*RivWay::Pi)*180/RivWay::Pi;
            if(std::abs(Dir)>12)
            {
                const Vec Mid(640,144);
                const double A=Dir-90;
                Line(Mid-Polar(14,A),Mid+Polar(11,A),Mint,4);
                Tri(Mid+Polar(20,A),Mid+Polar(11,A-61),Mid+Polar(11,A+61),Mint);
                if(std::abs(Dir)>103) Text(TEXT("РОЗВОРОТ"),640,182,19,Mint,.5);
            }
        }
    }
    else if(S.phase==RivWay::Phase::Drive)
    {
        const int Id=S.NearbyEvent(Player.State,80);
        const int Garage=RivWay::NearbyGarage(Player.State);
        if(Garage>=0 && !G.Solo)
        {
            Rect(42,398,258,66,Glass);
            Text(Events[Garage],58,417,17,White,0,226);
            Button(TEXT("E"),P.police ? TEXT("У штаб") : TEXT("У гараж"),58,443);
        }
        else if(!S.pursuit && Id>0 && !G.Solo)
        {
            Rect(42,404,258,61,Glass);
            Text(Events[Id],58,422,17,White,0,228);
            Button(TEXT("E"),TEXT("Почати подію"),59,448);
        }
        else if(G.GPS.Active() && !G.Solo)
        {
            Shade(56,408,207,53,.27,19);
            Text(G.GPS.goal>=RivWay::EventCount ? TEXT("ЗАПРАВКА") : Events[G.GPS.goal],159,421,16,White,.5,199);
            Text(Distance(G.GPS.length),159,447,19,Mint,.5);
        }
        else Text(TEXT("M    Карта подій"),158,451,17,White,.5);
        if(!G.Solo && S.suspects)
        {
            Button(TEXT("H"),TEXT("Завершити погоню"),558,553);
            Text(FString::Printf(TEXT("ПОРУШНИКІВ     %d     /     ЗАТРИМАНО     %d"),S.Suspects(),S.busts),640,119,18,White,.5);
        }
        else if(!G.Solo && !S.pursuit && S.NearbyRival(Player.State,105)>=0)
            Button(TEXT("H"),P.police ? TEXT("Увімкнути сирену") : TEXT("Викликати на дуель"),561,553);
    }
    if(S.phase==RivWay::Phase::Running)
    {
        Gradient(972,26,257,127,Fade(Ink,0),Fade(Ink,.52f));
        if(S.Racing())
        {
            Text(TEXT("ПОЗ."),1102,61,18,White,1);
            Badge(Flag,1090,85,11,Gold);
            Text(FString::Printf(TEXT("%d/%d"),S.Position(),S.grid+1),1205,74,52,White,1,98,true,.79);
        }
        else if(S.RacePolice()) Text(FString::Printf(TEXT("ЗАТРИМАНО   %d / %d"),S.busts,S.grid),1207,69,23,White,1);
        else Text(S.Kind()==RivWay::Event::Escape ? TEXT("ВІДІРВІТЬСЯ") : TEXT("НА ЧАС"),1205,69,24,White,1);
        Badge(Clock,1191,123,11,White);
        Text(Time(S.elapsed+S.penalty),1172,123,24,White,1);
        if(S.Mission().gold) Text(FString(TEXT("Золото   "))+Time(S.Mission().gold),1205,161,17,Gold,1);
        if(S.penalty>0) Text(FString::Printf(TEXT("+%d с"),int(S.penalty)),1205,185,16,Red,1);
        Text(Events[S.event],1207,248,18,White,1,258);
        Text(Kinds[int(S.Kind())],1207,272,17,Accent,1);
    }
    else if(!G.Solo && (S.clock<8 || S.taskTime>0 || S.busts>0))
        Objectives(929,47,279);
}
void Dash::Road()
{
    if(S.phase==RivWay::Phase::Intro)
    {
        const int N=FMath::CeilToInt(S.countdown);
        Gradient(-L/K,-T/K,C.SizeX/K,T/K+160,Fade(Ink,.92f),Fade(Ink,0),true);
        Gradient(-L/K,490,C.SizeX/K,230+T/K,Fade(Ink,0),Fade(Ink,.91f),true);
        Text(FString(Kinds[int(S.Kind())]).ToUpper(),640,64,25,Accent,.5);
        Text(Events[S.event],640,103,34,White,.5);
        Text(N>3 ? TEXT("ГОТОВІ?") : FString::FromInt(N),640,552,N>3 ? 29 : 67+11*(S.countdown-N+1),White,.5,570,true);
        Text(FString(Levels[S.Mission().tier])+TEXT("    /    ")+Money(S.Mission().reward),640,626,19,Gold,.5);
        return;
    }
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
    Gradient(-L/K,469,L/K+381,251+T/K,Fade(Ink,.35f),Fade(Ink,0));
    Gradient(865,470,415+L/K,250+T/K,Fade(Ink,0),Fade(Ink,.37f));
    Radar();
    Meters();
    Navigator();
    Rect(66,44,141,30,Fade(Ink,.46f));
    Button(TEXT("Esc"),TEXT("Меню"),77,59);
    const Color Plate=Fade(Ink,.68f);
    Rect(517,37,246,58,Plate);
    Tri(Vec(517,37),Vec(517,95),Vec(497,73),Plate);
    Tri(Vec(763,37),Vec(763,95),Vec(783,73),Plate);
    Line(517,37,763,37,Chrome);
    Line(517,95,763,95,Chrome);
    if(!P.police)
    {
        Badge(Heat,575,75,10,Amber);
        Text(FString::FromInt(S.heat),595,75,19,Amber);
    }
    else Badge(Law,582,74,11,Blue);
    Text(Money(S.unbanked),729,75,20,Gold,1,117);
    Text(P.police ? S.suspects ? TEXT("ПОГОНЯ") : TEXT("ПАТРУЛЬ") : S.pursuit ? TEXT("ПЕРЕСЛІДУВАННЯ") : TEXT("ОЧКИ ЗАЇЗДУ"),640,51,14,White,.5);
    if(S.multiplier>1) Text(FString::Printf(TEXT("× %d"),S.multiplier),640,113,18,White,.5);
    if(S.arrest>.02 || S.lockOn>.02 || S.escape>.02 || S.disabled>.02)
    {
        const bool Good=S.escape>.02 || P.police;
        const FString Label=S.arrest>.02 ? TEXT("ЗАТРИМАННЯ") : S.disabled>.02 ? TEXT("ЕЛЕКТРОНІКУ ВИМКНЕНО") :
            S.lockOn>.02 ? TEXT("НАВЕДЕННЯ ЕМІ") : TEXT("ВТЕЧА");
        const double V=S.arrest>.02 ? S.arrest/(P.police ? 1.6 : 3.) : S.disabled>.02 ? S.disabled/3 :
            S.lockOn>.02 ? S.lockOn : S.escape/5.5;
        Rect(499,208,282,38,Glass);
        Text(Label,640,226,18,White,.5); Bar(499,242,282,V,Good ? Mint : Red);
    }
    if(S.noticeTime>0 && S.notice!=Notice::None)
    {
        FString Label=Notices[int(S.notice)];
        if(S.notice==Notice::Zone)
            Label+=FString::Printf(TEXT("    %d км/год"),S.value);
        Gradient(393,582,247,44,Fade(Ink,0),Fade(Ink,.75f));
        Gradient(640,582,247,44,Fade(Ink,.75f),Fade(Ink,0));
        Line(475,626,805,626,Chrome);
        Text(Label,640,604,19,White,.5,428);
    }
    if(S.awardTime>0 && S.lastAward)
    {
        const double Y=326-17*(1-FMath::Min(1.,S.awardTime));
        Text(FString(TEXT("+ "))+Money(S.lastAward),1189,Y,22,Gold,1);
        Text(Notices[int(S.bonus)],1189,Y+24,17,White,1,234);
    }
    if(S.taskTime>0 && !G.Solo)
    {
        const double Alpha=RivWay::Smooth(S.taskTime/.5);
        const double Y=133+(1-Alpha)*15;
        Glow(640,Y,287,40,Fade(Ink,float(.83*Alpha)));
        const FString Title=S.listPrize ? (P.police ? FString(TEXT("НАКАЗ ВИКОНАНО    + ")) : FString(TEXT("SPEEDLIST    + ")))+
            Money(S.listPrize) : FString(TEXT("ЦІЛЬ ВИКОНАНО"));
        Text(Title,640,Y,21,Fade(S.listPrize ? Gold : Mint,float(Alpha)),.5,462);
    }
    if(S.jammer>0 || S.shield>0 || S.turbo>0)
    {
        const auto Name=S.jammer>0 ? TEXT("ГЛУШНИК") : S.shield>0 ? TEXT("ЩИТ") : TEXT("ТУРБО");
        Text(FString::Printf(TEXT("%s     %.1f с"),Name,S.jammer>0 ? S.jammer : S.shield>0 ? S.shield : S.turbo),
             1189,416,17,Mint,1);
    }
}
}
