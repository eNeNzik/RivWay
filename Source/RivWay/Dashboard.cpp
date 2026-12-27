#include "Dashboard.h"
#include "DriveLobby.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "GlobalRenderResources.h"
#include "FleetView.h"
#include "ProgressStore.h"
#include "GameFramework/PlayerController.h"

namespace RivHUD
{
Dash::Dash(FRivGame& Game,APadCar& Car,APadHud& Hud,UCanvas& Canvas)
    : G(Game),Player(Car),H(Hud),C(Canvas),S(G.Run),P(S.profile),D(P.Driver()),
      K(FMath::Min(C.SizeX/1280.f,C.SizeY/720.f)),L((C.SizeX-1280*K)/2),T((C.SizeY-720*K)/2),
      Accent(P.police ? Blue : Amber)
{
    G.UiScale=K; G.UiLeft=L; G.UiTop=T;
    // UE 5.9 asks the UObject for its cache type even with a Slate typeface.
    // FCoreStyle provides a composite font, with no UFont as its FontObject.
    if(!H.CanvasFont)
    {
        H.CanvasFont=NewObject<UFont>(&H);
        H.CanvasFont->FontCacheType=EFontCacheType::Runtime;
    }
    G.Cursor=-1;
    G.HitAreas.Reset();
}
void Dash::Rect(double X,double Y,double W,double Height,Color Tint)
{
    if(W>0 && Height>0) H.DrawRect(Tint,L+X*K,T+Y*K,W*K,Height*K);
}
void Dash::Fill(Color Tint) { H.DrawRect(Tint,0,0,C.SizeX,C.SizeY); }
void Dash::Box(double X,double Y,double W,double Height,Color Tint,double Thick)
{
    Line(X,Y,X+W,Y,Tint,Thick); Line(X,Y+Height,X+W,Y+Height,Tint,Thick);
    Line(X,Y,X,Y+Height,Tint,Thick); Line(X+W,Y,X+W,Y+Height,Tint,Thick);
}
namespace
{
FCanvasUVTri Face(Vec A,Vec B,Vec E,Color A1,Color B1,Color E1)
{
    FCanvasUVTri F{};
    F.V0_Pos=A; F.V1_Pos=B; F.V2_Pos=E;
    F.V0_Color=A1; F.V1_Color=B1; F.V2_Color=E1;
    return F;
}
struct LabelItem final : FCanvasTextItem
{
    using FCanvasTextItem::FCanvasTextItem;
    FVector2D Measure() const { return GetTextSize(1); }
};
void Shapes(UCanvas& Surface,const TArray<FCanvasUVTri>& Faces)
{
    FCanvasTriangleItem Item(Faces,GWhiteTexture);
    Item.BlendMode=SE_BLEND_Translucent;
    Surface.DrawItem(Item);
}
}
void Dash::Line(double X,double Y,double A,double B,Color Tint,double W)
{
    // FCanvasLineItem discards alpha. Draw a thin translucent quad so the
    // coloured arcs, map roads and fine borders retain their intended opacity.
    const Vec Start=Screen(X,Y),End=Screen(A,B),Axis=(End-Start).GetSafeNormal();
    if(Axis.IsNearlyZero()) return;
    const Vec Width=Vec(-Axis.Y,Axis.X)*FMath::Max(.5,W*K*.5);
    const Vec E=End+Axis*.38;
    Shapes(C,{Face(Start-Width,Start+Width,E+Width,Tint,Tint,Tint),
              Face(Start-Width,E+Width,E-Width,Tint,Tint,Tint)});
}
void Dash::Tri(Vec A,Vec B,Vec E,Color Tint)
{
    Shapes(C,{Face(Screen(A.X,A.Y),Screen(B.X,B.Y),Screen(E.X,E.Y),Tint,Tint,Tint)});
}
void Dash::Gradient(double X,double Y,double W,double Height,Color Start,Color End,bool Vertical)
{
    const Vec A=Screen(X,Y),B=Screen(X+W,Y),D1=Screen(X,Y+Height),F=Screen(X+W,Y+Height);
    Shapes(C,{Face(A,B,F,Start,Vertical ? Start : End,End),
                               Face(A,F,D1,Start,End,Vertical ? End : Start)});
}
void Dash::Arc(double X,double Y,double R,double From,double To,Color Tint,double W)
{
    if(To<=From) return;
    const int Count=FMath::Clamp(int((To-From)*R/275)+1,3,128);
    Vec Prev=Vec(X,Y)+Polar(R,From);
    for(int I=1;I<=Count;++I)
    {
        const Vec Next=Vec(X,Y)+Polar(R,From+(To-From)*I/Count);
        Line(Prev,Next,Tint,W);
        Prev=Next;
    }
}
void Dash::Dot(double X,double Y,double R,Color Tint)
{
    const int N=R<6 ? 9 : R<20 ? 18 : 64;
    TArray<FCanvasUVTri> Faces;
    Faces.Reserve(N);
    Vec Prev=Screen(X+R,Y);
    const Vec Centre=Screen(X,Y);
    for(int I=1;I<=N;++I)
    {
        const Vec Next=Centre+Polar(K*R,360.*I/N);
        Faces.Add(Face(Centre,Prev,Next,Tint,Tint,Tint));
        Prev=Next;
    }
    Shapes(C,Faces);
}
void Dash::Text(FString Value,double X,double Y,double Size,Color Tint,double Anchor,double Max,bool Heavy,double Stretch)
{
    if(Value.IsEmpty() || Tint.A<=0) return;
    const float Pt=FMath::Max(6.f,float(FMath::RoundToInt(Size*K*.75)));
    const auto Font=FCoreStyle::GetDefaultFontStyle(Heavy ? TEXT("Black") : TEXT("BoldCondensed"),Pt);
    LabelItem Item(Screen(X,Y),FText::FromString(Value),Font,Tint);
    Item.Font=H.CanvasFont;
    Item.Scale=Vec(Stretch,1);
    const auto Extent=Item.Measure();
    double Width=Extent.X;
    if(Max>0 && Width>Max*K) { Item.Scale.X*=Max*K/Width; Width=Max*K; }
    Item.Position.X=FMath::RoundToDouble(Item.Position.X-Width*Anchor);
    Item.Position.Y=FMath::RoundToDouble(Item.Position.Y-Extent.Y*.5);
    if(Tint.R+Tint.G+Tint.B>.36)
        Item.EnableShadow(Color(0,0,0,Tint.A*.72f),Vec(1,1));
    C.DrawItem(Item);
}
void Dash::Glow(double X,double Y,double Radius,double Height,Color Tint)
{
    if(Tint.A<=.001f || Radius<.1 || Height<.1) return;
    const int N=Radius>60 ? 32 : 16;
    TArray<FCanvasUVTri> Vert;
    Vert.Reserve(3*N);
    const auto Center=Screen(X,Y);
    const Color Mid=Fade(Tint,Tint.A*.38f),Clear=Fade(Tint,0);
    Vec Last(Radius*K,0);
    for(int I=1;I<=N;++I)
    {
        const double Angle=I*2*RivWay::Pi/N;
        const Vec Next(std::cos(Angle)*Radius*K,std::sin(Angle)*Height*K);
        const auto A=Center+Last*.43,B=Center+Next*.43;
        Vert.Add(Face(Center,A,B,Tint,Mid,Mid));
        Vert.Add(Face(A,Center+Last,Center+Next,Mid,Clear,Clear));
        Vert.Add(Face(A,Center+Next,B,Mid,Clear,Mid));
        Last=Next;
    }
    Shapes(C,Vert);
}
void Dash::Button(FString Key,FString Label,double X,double Y,bool Right)
{
    const double W=FMath::Max(24.,11.+Key.Len()*7.3);
    const double Start=Right ? X-W-Label.Len()*6.8-6 : X;
    Rect(Start,Y-8,W,16,Fade(White,.89f));
    Text(Key,Start+W*.5,Y,13,Ink,.5,W-3,true);
    Text(Label,Start+W+8,Y,16,White,0,Right ? X-Start-W-5 : 0);
}
void Dash::Hot(int Id,double X,double Y,double W,double Height)
{
    if(G.Ask!=ERivAsk::Nothing && Id>=2) return;
    if(G.HitAreas.Num()<=Id) G.HitAreas.SetNum(Id+1);
    FBox2D Box2(Vec(X,Y),Vec(X+W,Y+Height));
    G.HitAreas[Id]=Box2;
    if(Box2.IsInsideOrOn(G.Mouse)) G.Cursor=Id;
}
void Dash::Bar(double X,double Y,double W,double Ratio,Color Tint,double Height)
{
    Rect(X,Y,W,Height,Fade(Muted,.32f));
    Rect(X,Y,W*RivWay::Limit(Ratio,0,1),Height,Tint);
}
void Dash::Selection(double X,double Y,double W,double Height,bool Focused,bool Hover)
{
    if(Focused)
    {
        Gradient(X,Y,W,Height,Color(.39f,.50f,.60f,.81f),Color(.08f,.12f,.16f,.02f));
        Gradient(X,Y,W,1,White,Fade(White,0));
        Gradient(X,Y+Height-1,W,1,White,Fade(White,0));
        Rect(X,Y,2,Height,White);
    }
    else if(Hover) Gradient(X,Y,W,Height,Fade(White,.22f),Fade(White,0));
}

void Dash::Badge(int Kind,double X,double Y,double R,Color Tint)
{
    const double W=FMath::Max(1.35,R*.115);
    auto V=[&](double A,double B){return Vec(X+A*R,Y+B*R);};
    auto Pen=[&](double A,double B,double E,double F){Line(V(A,B),V(E,F),Tint,W);};
    auto Ring=[&](double A,double B,double Rad){Arc(X+A*R,Y+B*R,R*Rad,0,360,Tint,W);};
    auto Square=[&](double A,double B,double Wide,double High){Box(X+A*R,Y+B*R,R*Wide,R*High,Tint,W);};
    auto Solid=[&](double A,double B,double Wide,double High){Rect(X+A*R,Y+B*R,R*Wide,R*High,Tint);};
    switch(Kind)
    {
        case Exit:
            Square(-.56,-.85,1.4,1.7); Pen(-1,0,.37,0); Pen(-1,0,-.48,-.48); Pen(-1,0,-.48,.48); break;
        case Grid:
            for(int I=0;I<9;++I) Square(-.84+.6*(I%3),-.84+.6*(I/3),.41,.41);
            Solid(-.24,-.24,.41,.41); break;
        case List:
            for(int I=-1;I<=1;++I) { Solid(-.85,I*.55-.1,.2,.2); Solid(-.42,I*.55-.1,1.25,.2); } break;
        case Auto:
            Square(-.84,-.17,1.68,.63); Pen(-.84,-.17,-.54,-.62); Pen(.84,-.17,.54,-.62);
            Pen(-.54,-.62,.54,-.62); Solid(-.8,.48,.32,.23); Solid(.5,.48,.32,.23);
            Pen(-.64,.05,-.32,.12); Pen(.64,.05,.32,.12); break;
        case Tech: case Wave:
            Ring(0,0,.73); Ring(0,0,.34);
            for(int I=0;I<4;++I) Line(Vec(X,Y)+Polar(R*.56,I*90),Vec(X,Y)+Polar(R*1.05,I*90),Tint,W); break;
        case Style:
            Pen(-.94,.5,-.26,-.18); Pen(-.76,.66,-.11,0); Pen(-.4,-.4,.4,.4);
            Pen(-.4,-.4,.15,-.95); Pen(.15,-.95,.95,-.15); Pen(.95,-.15,.4,.4); break;
        case Tune: case Motor:
            for(int Side:{-1,1}) { Pen(.1*Side,.27,.7*Side,-.4); Pen(.36*Side,-.67,.95*Side,-.15);
                Pen(.5*Side,-.82,1*Side,-.38); }
            Ring(0,.49,.31); break;
        case Law: case Shield: case Armor:
            Pen(0,-.97,-.76,-.65); Pen(0,-.97,.76,-.65);
            for(int Sign:{-1,1}) { Pen(Sign*.76,-.65,Sign*.62,.35); Pen(Sign*.62,.35,0,.93); }
            if(Kind==Armor) { Pen(-.36,-.08,.36,-.08); Pen(0,-.45,0,.29); }
            else Pen(0,-.6,0,.58);
            break;
        case Flag:
            Pen(-.68,-.88,-.68,.92);
            for(int I=0;I<15;++I) if(I%2==0) Solid(-.65+.31*(I%5),-.84+.30*(I/5),.31,.30);
            break;
        case Speed: case Clock:
            Arc(X,Y,R*.8,140,Kind==Speed ? 397 : 500,Tint,W);
            Pen(0,0,.48,-.49); if(Kind==Clock) Pen(0,0,-.38,-.18); else { Pen(-.47,.1,-.66,.1); Pen(0,-.54,0,-.83); }
            break;
        case Arrow: Tri(V(0,-1),V(-.77,.8),V(0,.44),Tint); Tri(V(0,-1),V(.77,.8),V(0,.44),Tint); break;
        case Camera:
            Square(-.94,-.52,1.88,1.14); Ring(.07,0,.33); Pen(-.63,-.79,-.21,-.79); break;
        case Service:
            Pen(-.68,.7,.33,-.28); Ring(-.69,.69,.18); Arc(X+.38*R,Y-.38*R,R*.45,0,270,Tint,W); break;
        case Person:
            Dot(X,Y-.36*R,R*.35,Tint); Solid(-.32,.07,.64,.51);
            Tri(V(-.29,.08),V(-.77,.62),V(.77,.62),Tint); Tri(V(.29,.08),V(-.77,.62),V(.77,.62),Tint);
            break;
        case Lock: Square(-.68,-.12,1.36,1); Arc(X,Y-.12*R,.46*R,180,360,Tint,W); break;
        case Handling:
            Ring(0,0,.9); Ring(0,0,.22); Pen(-.8,-.28,-.16,-.04); Pen(.8,-.28,.16,-.04); Pen(0,.24,0,.85); break;
        case Disc:
            Ring(0,0,.85); Ring(0,0,.27); Square(.54,-.46,.31,.92);
            for(int I=2;I<10;++I) { const Vec A=Vec(X,Y)+Polar(R*.57,34*I); Dot(A.X,A.Y,.065*R,Tint); } break;
        case Bottle:
            Square(-.4,-.56,.8,1.48); Square(-.19,-.92,.38,.36); Pen(-.4,-.24,.4,-.24); Pen(-.4,.6,.4,.6);
            Pen(-.18,.39,-.18,-.05); Pen(-.18,-.05,.18,.39); Pen(.18,.39,.18,-.05); break;
        case Boost:
            for(int I:{-1,0,1}) { Pen(.47*I-.25,-.57,.47*I+.2,0); Pen(.47*I+.2,0,.47*I-.25,.57); } break;
        case Bolt: case Heat:
            Tri(V(.33,-.98),V(-.59,.12),V(.06,.15),Tint); Tri(V(-.33,.98),V(.59,-.12),V(-.06,-.15),Tint); break;
        case Signal:
            for(int I=1;I<=3;++I) Arc(X,Y+.55*R,I*.45*R,222,318,Tint,W);
            Pen(-.65,-.74,.68,.54); break;
        case Mine:
            Ring(0,0,.62);
            for(int I=0;I<8;++I) Line(Vec(X,Y)+Polar(R*.62,I*45),Vec(X,Y)+Polar(R*.85,I*45),Tint,W); break;
        case Spikes:
            Pen(-1,.44,1,.44);
            for(int I:{-1,0,1}) Tri(V(I*.64-.24,.4),V(I*.64,-.65),V(I*.64+.24,.4),Tint); break;
        case Check: Pen(-.78,0,-.23,.6); Pen(-.23,.6,.84,-.58); break;
        case Star:
            for(int I=0;I<5;++I) Line(Vec(X,Y)+Polar(R,-90+I*72),Vec(X,Y)+Polar(R,-90+I*72+144),Tint,W); break;
        case Place:
            Ring(0,-.29,.54); Pen(-.5,-.08,0,.96); Pen(.5,-.08,0,.96); break;
        default: break;
    }
}
void Dash::ChromeFrame(FString Title)
{
    Gradient(-L/K,-T/K,C.SizeX/K,T/K+128,Fade(Ink,.81f),Fade(Ink,0),true);
    Gradient(-L/K,525,C.SizeX/K,195+T/K,Fade(Ink,0),Fade(Ink,.95f),true);
    for(double Y:{108.,611.})
    {
        Line(111,Y,1169,Y,Chrome);
        const double DY=Y<400 ? -40 : 40;
        Line(111,Y,70,Y+DY,Fade(Chrome,.26f));
        Line(1169,Y,1210,Y+DY,Fade(Chrome,.26f));
    }
    Text(Title.ToUpper(),125,63,29,White,0,650,false,.795);
    const int Tab=G.Page==Page::Map ? 1 : G.Page==Page::Records ? 2 : G.Page==Page::Friends ? 3 : 0;
    Rect(128,82,43,14,White); Text(TEXT("PgUp"),149,89,13,Ink,.5,40,true);
    Rect(255,82,46,14,White); Text(TEXT("PgDn"),278,89,13,Ink,.5,42,true);
    for(int I=0;I<4;++I)
    {
        const double X=182+18*I;
        if(I==Tab) Rect(X,84,10,10,White); else Box(X,84,10,10);
    }
    Text(Vehicle(P.selected),1036,58,20,White,1,244);
    Badge(P.police ? Law : Heat,1057,58,10,Accent);
    Text(FString::FromInt(FMath::Max(1,S.heat)),1074,58,18,Accent,.5);
    Text(Money(P.bank),1079,81,21,Gold,1,194);
    Box(1091,48,41,42,White,1.3);
    Badge(Person,1111,69,19,White);
    Arc(1159,69,18,0,360,Accent,2);
    for(int I=0;I<24;++I) Line(Vec(1159,69)+Polar(19,15*I),Vec(1159,69)+Polar(I%3 ? 20 : 22,15*I),Accent,1);
    Text(FString::FromInt(D.Rank()),1159,69,17,White,.5);
    Text(G.Driver,874,82,15,Muted,1,194);
}
void Dash::Home()
{
    ChromeFrame(P.police ? TEXT("ШТАБ ПОЛІЦІЇ") : TEXT("ГАРАЖ"));
    const TCHAR* Rows[]={P.police ? TEXT("Вийти на патрулювання") : TEXT("Виїхати з гаража"),TEXT("Огляд кар’єри"),
        TEXT("Змінити завдання"),TEXT("Вибір авто"),TEXT("Техніка погоні"),TEXT("Персоналізація"),
        TEXT("Поліпшення"),P.police ? TEXT("Стати гонщиком") : TEXT("Стати поліцейським")};
    Gradient(-L/K,117,L/K+535,425,Fade(Ink,.72f),Fade(Ink,0));
    for(int I=0;I<8;++I)
    {
        const double Y=147+47*I;
        Hot(I,110,Y,335,41);
        const bool Active=G.Home==I;
        Selection(110,Y,409,41,Active,G.Cursor==I);
        const Color Tint=Active ? White : G.Cursor==I ? White : Fade(White,.62f);
        Badge(I,139,Y+20,Active ? 14 : 11,Tint);
        Text(FString(Rows[I]).ToUpper(),165,Y+20,Active ? 25 : 20,Tint,0,274,false,.8);
    }
    const int Id=D.contract;
    const double X=899,W=268;
    Gradient(X-33,238,W+33,177,Fade(Ink,0),Fade(Ink,.84f));
    Box(X,238,W,177,Chrome);
    Rect(X,238,W,42,Fade(Glass,.64f));
    Line(X,280,1167,280,Chrome);
    Text(TEXT("Поточне завдання"),1152,259,20,White,1);
    if(Id>0)
    {
        const auto& E=RivWay::Events[Id];
        Text(Kinds[int(E.kind)],1151,302,18,Accent,1);
        Text(Events[Id],1151,328,19,White,1,233);
        Text(TEXT("Здобути медаль"),1151,355,16,White,1);
        Text(TEXT("Бонус   +2 500 SP"),1151,390,18,Gold,1);
        Badge(Flag,X+23,261,10,White);
    }
    else
    {
        Text(TEXT("Виберіть завдання"),1151,304,19,White,1);
        Text(TEXT("Бонус за медаль   +2 500 SP"),1151,337,17,Gold,1);
        Text(TEXT("Змінити завдання   /   Enter"),1151,386,15,Muted,1);
    }
    Button(TEXT("M"),TEXT("Карта"),122,641);
    Button(TEXT("Пробіл"),G.bResume ? TEXT("Продовжити поїздку") : TEXT("Вільна їзда"),221,641);
    Button(TEXT("F1"),TEXT("Керування"),794,641);
    Button(TEXT("I"),TEXT("Друзі"),929,641);
    Button(TEXT("Enter"),TEXT("Вибрати"),1164,641,true);
    Text(G.SyncText,122,675,14,Muted,0,760);
    Text(TEXT("R I V W A Y"),1164,675,14,Fade(White,.5f),1,0,true);
}

void Dash::StatsPanel()
{
    const auto& Car=RivWay::Fleet[G.Model()];
    const auto& Setup=P.cars[G.Model()];
    const auto Now=RivWay::BuildPerformance(G.Model(),Setup);
    auto Preview=Setup;
    const bool Upgrade=G.Page==Page::Performance && Setup.Price(G.Choice)>0;
    if(Upgrade) ++Preview.levels[G.Choice];
    const auto After=RivWay::BuildPerformance(G.Model(),Preview);
    Rect(112,130,349,340,Glass);
    Box(112,130,349,340);
    Text(ANSI_TO_TCHAR(Car.make),132,155,24);
    Text(FString(ANSI_TO_TCHAR(Car.model)).ToUpper(),132,181,19,White,0,242);
    Text(FString::FromInt(Car.year),439,156,20,Muted,1);
    if(!Setup.owned) Badge(Lock,432,182,10,Gold);
    Line(133,197,442,197,Chrome);
    auto Value=[&](int I,double V)
    {
        return I==1 || I==2 ? FString::Printf(TEXT("%.2f"),V) :
            I==0 || I==4 ? FString::Printf(TEXT("%.0f"),V) : FString::Printf(TEXT("%.1f"),V);
    };
    for(int I=0;I<RivWay::StatCount;++I)
    {
        const bool Selected=G.Page==Page::Performance && G.Choice==I;
        const double Y=218+42*I;
        if(Selected) Rect(114,Y-17,344,40,Fade(Steel,.65f));
        Text(Stats[I],132,Y,17,Selected ? White : Fade(White,.86f),0,183);
        const TCHAR* UnitSuffix[]={TEXT(" км/год"),TEXT(" с"),TEXT(" g"),TEXT(" м"),TEXT(""),TEXT(" с")};
        const FString Before=Value(I,Now.Stat(I));
        const FString Label=(Selected && Upgrade ? Before+TEXT(" › ")+Value(I,After.Stat(I)) : Before)+UnitSuffix[I];
        Text(Label,440,Y,17,Selected && Upgrade ? Mint : White,1,130);
        Bar(132,Y+14,240,After.Bar(I),Mint,5);
        Rect(132,Y+14,240*Now.Bar(I),5,White);
        for(int J=0;J<5;++J) Rect(386+11*J,Y+13,8,6,J<Setup.levels[I] ? Accent : Fade(Muted,.36f));
    }
}
void Dash::GearPanel()
{
    Rect(112,137,365,270,Glass); Box(112,137,365,270);
    Text(TEXT("ОБЛАДНАННЯ"),134,163,22);
    Text(TEXT("W / S   змінити слот"),457,163,15,Muted,1);
    const auto& Set=P.Current();
    for(int I=0;I<2;++I)
    {
        const int Item=int(Set.slots[I]);
        const int Y=185+57*I;
        Selection(114,Y,357,52,I==G.Slot);
        Badge(Wave+Item,144,Y+26,15);
        Text(Gadgets[Item],176,Y+26,21,White,0,184);
        Text(FString::Printf(TEXT("%s   /   %d"),I ? TEXT("X") : TEXT("Q"),Set.tech[Item]),446,Y+26,18,White,1);
    }
    Line(134,305,453,305,Chrome);
    Text(Gadgets[G.Choice],134,330,21,Accent);
    Text(GadgetHints[G.Choice],134,356,18,White,0,318);
    Text(FString::Printf(TEXT("Рівень  %d / %d"),Set.tech[G.Choice],RivWay::TechLimit),134,383,17,Muted);
    if(G.Price()) Text(FString(TEXT("U   "))+Money(G.Price()),454,383,17,Gold,1);
}
void Dash::ModPanel()
{
    Rect(112,137,310,263,Glass); Box(112,137,310,263);
    Text(TEXT("СТИЛЬ АВТО"),130,164,22);
    Text(TEXT("W / S   розділ"),397,164,15,Muted,1);
    for(int I=0;I<4;++I)
    {
        const int Y=189+45*I;
        Selection(114,Y,307,41,G.Row==I);
        Text(Cosmetics[I],130,Y+20,19);
        const auto& A=G.Preview;
        const FString Val=I==0 ? PaintNames[A.paint] : I==1 ? RimNames[A.rims] :
            I==2 ? StripeNames[A.stripe] : FString(ANSI_TO_TCHAR(A.plate.data()));
        Text(Val,399,Y+20,18,I==G.Row ? White : Muted,1,152);
    }
    if(P.police) Text(TEXT("Патрульне оформлення закріплено за службою"),112,426,16,White);
}
void Dash::Cards()
{
    const bool VehicleList=G.Page==Page::Cars, TechList=G.Page==Page::Equipment;
    const bool Upgrade=G.Page==Page::Performance;
    const int Count=VehicleList ? RivWay::CarCount : TechList ? RivWay::GadgetCount : Upgrade ? RivWay::StatCount :
        G.Row==0 ? RivWay::PaintCount : G.Row==1 ? 6 : G.Row==2 ? 4 : 1;
    constexpr uint32 Rims[]={0x56606d,0x242932,0xb7bec9,0xb98446,0xe7ebed,0xba2421};
    for(int I=0;I<5;++I)
    {
        if(Count==1 && I!=2) continue;
        const int Id=(G.Choice+I-2+Count)%Count;
        const double X=116+213*I+66*G.Slide;
        const bool Selected=I==2;
        Hot(I,X,493,195,96);
        const Color Tint=Selected ? White : Fade(White,.57f);
        Gradient(X,493,195,96,Selected ? Fade(Steel,.88f) : Fade(Ink,.61f),
                 Selected ? Color(.28f,.35f,.42f,.86f) : Fade(Ink,.89f),true);
        Box(X,493,195,96,Selected || G.Cursor==I ? White : Fade(Muted,.5f),Selected ? 2 : 1);
        if(VehicleList)
        {
            if(auto* Thumb=G.Visuals->Thumbnail(Id))
                H.DrawTexture(Thumb,L+(X+6)*K,T+490*K,182*K,86*K,0,0,1,1,Selected ? White : Color(.68f,.71f,.77f,.95f));
            Text(ANSI_TO_TCHAR(RivWay::Fleet[Id].model),X+98,577,16,Tint,.5,155);
            if(!P.cars[Id].owned) Badge(Lock,X+17,509,8,Gold);
            if(Id==P.selected) Badge(Check,X+174,510,10,Mint);
        }
        else if(TechList || Upgrade)
        {
            const int Level=TechList ? P.Current().tech[Id] : P.Current().levels[Id];
            const int Max=TechList ? RivWay::TechLimit : RivWay::MaxLevel;
            Badge((TechList ? Wave : Speed)+Id,X+97,539,32,Tint);
            for(int J=0;J<Max;++J) Rect(X+97-Max*7+J*14,577,11,4,J<Level ? Accent : Fade(White,.29f));
            if(TechList && !Level) Badge(Lock,X+18,511,9,Gold);
        }
        else if(G.Row==0)
        {
            const auto Code=RivWay::Paints[Id];
            const auto Col=Color::FromSRGBColor(FColor(Code>>16,(Code>>8)&255,Code&255));
            Gradient(X+13,506,169,70,Col*1.35f,Col*.46f,true);
            Line(X+14,518,X+180,518,Fade(White,.32f),1.5);
        }
        else if(G.Row==1)
        {
            const auto Code=Rims[Id];
            const auto Col=Color::FromSRGBColor(FColor(Code>>16,(Code>>8)&255,Code&255));
            const Vec Hub(X+97,540);
            Dot(Hub.X,Hub.Y,44,Ink);
            Arc(Hub.X,Hub.Y,35,0,360,Fade(White,.7f),2);
            const int Spokes=Id%2 ? 10 : 6;
            for(int J=0;J<Spokes;++J)
                Line(Hub,Hub+Polar(33,360.*J/Spokes),Col,5);
            Dot(Hub.X,Hub.Y,7,White);
        }
        else if(G.Row==2)
        {
            Badge(Auto,X+97,541,40,Tint);
            if(Id) for(int J:{-1,1}) Rect(X+92+9*J,503,8,76,Id==1 ? White : Id==2 ? Ink : Red);
        }
        else
        {
            Rect(X+23,519,148,44,White);
            Text(G.bPlate ? G.Plate+TEXT("_") : FString(ANSI_TO_TCHAR(P.Current().plate.data())),X+97,541,30,Ink,.5,125,true);
        }
    }
    Rect(478,598,324,61,Fade(Ink,.93f));
    Box(478,598,324,61,Chrome);
    Line(630,598,640,589,White); Line(640,589,650,598,White);
    FString Title,Action;
    if(VehicleList)
    {
        Title=Vehicle(G.Choice);
        Action=G.Price() ? Money(G.Price()) : G.Choice==P.selected ? TEXT("Вибрано") : TEXT("У гаражі");
    }
    else if(Upgrade || TechList)
    {
        const int Level=Upgrade ? P.Current().levels[G.Choice] : P.Current().tech[G.Choice];
        Title=FString::Printf(TEXT("%s    %d / %d"),Upgrade ? Stats[G.Choice] : Gadgets[G.Choice],
                         Level,Upgrade ? RivWay::MaxLevel : RivWay::TechLimit);
        Action=TechList && Level ? TEXT("Встановити") : G.Price() ? Money(G.Price()) : TEXT("Максимум");
    }
    else
    {
        Title=Cosmetics[G.Row];
        Action=G.Row==0 ? FString(PaintNames[G.Choice]) : G.Row==1 ? FString(RimNames[G.Choice]) :
            G.Row==2 ? FString(StripeNames[G.Choice]) : G.bPlate ? TEXT("A–Z   0–9   Del   до 7 знаків") : TEXT("Ввести номер");
    }
    Text(Title,640,614,18,White,.5,304);
    Text(Action,640,641,18,Gold,.5,300);
}
void Dash::Workshop()
{
    const bool Cars=G.Page==Page::Cars;
    const bool Gear=G.Page==Page::Equipment;
    const bool StylePage=G.Page==Page::Personalise;
    ChromeFrame(FString(P.police ? TEXT("ШТАБ") : TEXT("ГАРАЖ"))+TEXT("  /  ")+
        (Cars ? TEXT("ВИБІР АВТО") : Gear ? TEXT("ТЕХНІКА ПОГОНІ") : StylePage ? TEXT("ПЕРСОНАЛІЗАЦІЯ") : TEXT("ПОЛІПШЕННЯ")));
    if(Gear) GearPanel(); else if(StylePage) ModPanel(); else StatsPanel();
    Cards();
    Button(TEXT("A  D"),TEXT("Вибір"),120,640);
    if(Gear) Button(TEXT("U"),TEXT("Поліпшити"),260,640);
    Button(TEXT("Esc"),TEXT("Назад"),905,640);
    Button(TEXT("Enter"),StylePage ? TEXT("Застосувати") : Cars && G.Price() ? TEXT("Купити") : TEXT("Вибрати"),1164,640,true);
}

void Dash::MissionInfo(int Id,double X,double Y,double W)
{
    const auto& E=RivWay::Events[Id];
    const int Rank=D.stars[Id];
    Rect(X,Y,W,426,Glass);
    Box(X,Y,W,426);
    Gradient(X,Y,W,83,Fade(Accent,.27f),Fade(Steel,.18f));
    Badge(E.kind==RivWay::Event::Cruise ? Place : E.Police() ? Law : Flag,X+31,Y+24,13,Accent);
    Text(FString(Kinds[int(E.kind)]).ToUpper(),X+58,Y+24,18,Accent,0,W-78);
    Text(Events[Id],X+19,Y+59,24,White,0,W-35);
    double Base=Y+114;
    auto Pair=[&](const FString& Name,const FString& Value,Color Tint=White)
    {
        Text(Name,X+18,Base,17,Muted,0,W*.5);
        Text(Value,X+W-18,Base,18,Tint,1,W*.43);
        Base+=33;
    };
    if(E.kind==RivWay::Event::Cruise)
    {
        Text(TEXT("Виїзд без обмежень часу."),X+19,Y+121,18);
        Text(TEXT("Знаходьте суперників, камери"),X+19,Y+158,17,Muted);
        Text(TEXT("та пункти обслуговування."),X+19,Y+184,17,Muted);
        Text(P.police ? TEXT("Затримуйте порушників.") : TEXT("Уникайте патрулів."),X+19,Y+231,18,Accent);
        Text(TEXT("H     Виклик супернику"),X+19,Y+302,17);
        Text(TEXT("E     Подія поблизу"),X+19,Y+331,17);
        Text(TEXT("G     Повернення до гаража"),X+19,Y+361,17);
        return;
    }
    Pair(TEXT("Складність"),Levels[E.tier],E.tier==3 ? Red : White);
    if(E.gates) { Pair(TEXT("Довжина"),Distance(E.metres)); Pair(TEXT("Контрольні точки"),FString::FromInt(E.gates)); }
    if(E.gold) Pair(TEXT("Час на золото"),Time(E.gold),Gold);
    if(E.kind==RivWay::Event::Sweep) Pair(TEXT("Цілей"),TEXT("3"));
    Pair(TEXT("Винагорода"),Money(E.reward),Gold);
    Pair(TEXT("Результат"),Rank ? Medals[Rank] : TEXT("—"),Medal(Rank));
    Pair(TEXT("Рекорд"),Rank ? Time(D.bestMs[Id]*.001) : TEXT("—"));
    Line(X+18,Y+328,X+W-18,Y+328,Chrome);
    const TCHAR* Tasks[]={TEXT(""),TEXT("Фінішуйте першим"),TEXT("Виграйте гонку з поліцією"),TEXT("Пройдіть трасу за найкращий час"),
        TEXT("Відірвіться від переслідувачів"),TEXT("Випередьте суперника"),TEXT("Зупиніть утікача до фінішу"),
        TEXT("Дістаньтесь фінішу без ударів"),TEXT("Затримайте трьох гонщиків")};
    Text(Tasks[int(E.kind)],X+18,Y+355,18,White,0,W-35);
    if(Id==D.contract || G.Page==Page::Goals)
        Text(TEXT("Завдання   /   +2 500 SP за медаль"),X+18,Y+393,17,Gold,0,W-36);
}
void Dash::Map()
{
    const bool Goals=G.Page==Page::Goals;
    Fill(Fade(Ink,.89f));
    ChromeFrame(Goals ? TEXT("КАР’ЄРА   /   ЗАВДАННЯ") : TEXT("КАРТА ОСТРОВА"));
    const int Id=G.Destination;
    MissionInfo(Id,106,139,317);
    constexpr double Z=.466,X=449,Y=124;
    H.DrawTexture(H.IslandTexture(),L+X*K,T+Y*K,1536*Z*K,1024*Z*K,0,0,1,1,Color(.41f,.49f,.53f));
    Rect(X,Y,1536*Z,1024*Z,Fade(Ink,.22f));
    Box(X,Y,1536*Z,1024*Z,Chrome);
    auto Project=[](Point A) { Point B=RivWay::Plan(A); return Vec(X+B.x*Z,Y+B.y*Z); };
    const auto& Roads=RivWay::Roads();
    for(int I=0;I<int(Roads.size());)
    {
        int J=I;
        while(J+1<int(Roads.size()) && J<I+5 && Roads[J+1].route==Roads[I].route) ++J;
        Line(Project(Roads[I].a),Project(Roads[J].b),Fade(White,.69f),Roads[I].main() ? 2.2 : 1.3);
        I=J+1;
    }
    const auto& Route=G.PreviewRoute;
    if(Route.gates)
    {
        Vec Last=Project(Route.At(0).Centre());
        for(double U=0;U<Route.length;U+=65)
        {
            const Vec Next=Project(Route.At(FMath::Min(Route.length,U+65)).Centre());
            Line(Last,Next,Mint,3.5);
            Last=Next;
        }
        Dot(Last.X,Last.Y,12,Ink);
        Badge(Flag,Last.X,Last.Y,7,Mint);
    }
    if(G.bMapFromRoad || G.bResume)
    {
        const Vec Pos=Project({Player.State.x,Player.State.y});
        Dot(Pos.X,Pos.Y,8,White); Dot(Pos.X,Pos.Y,5,Blue);
        Arc(Pos.X,Pos.Y,13+3*std::sin(G.Clock*3),0,360,White,1.5);
    }
    for(int N=0;N<=RivWay::EventCount;++N)
    {
        if(N==Id) continue;
        const int I=N==RivWay::EventCount ? Id : N;
        const auto& E=RivWay::Events[I];
        const bool Free=E.kind==RivWay::Event::Cruise;
        if(!E.Available(P.police) || (Free && Goals)) continue;
        const Vec Pos=Project(E.Line().Centre());
        const bool Active=Id==I;
        const double R=Active ? 16.5 : 11;
        const Color Tint=Free ? Mint : D.stars[I] ? Medal(D.stars[I]) : E.Police() ? Blue : Amber;
        Hot(I,Pos.X-R,Pos.Y-R,2*R,2*R);
        Dot(Pos.X,Pos.Y,R+2,Ink);
        Dot(Pos.X,Pos.Y,R,Active || G.Cursor==I ? Tint : Steel);
        Badge(Free ? Place : E.Police() ? Law : E.gold ? Clock : Flag,Pos.X,Pos.Y,R*.71,Active ? Ink : White);
        if(D.contract==I || Active) Arc(Pos.X,Pos.Y,R+5,0,360,Active ? White : Gold,1.5);
    }
    Button(TEXT("A   D"),TEXT("Подія"),112,641);
    Button(TEXT("Esc"),G.bMapFromRoad ? TEXT("На дорогу") : TEXT("Назад"),297,641);
    Button(TEXT("Enter"),Goals ? TEXT("Вибрати завдання") : TEXT("Старт"),1162,641,true);
    Text(FString::Printf(TEXT("ВИКОНАНО    %d  /  %d"),[&] {
        int Count=0;
        for(int I=0;I<RivWay::EventCount;++I) if(D.stars[I]) ++Count;
        return Count;
    }(),P.police ? 6 : 9),109,585,16,Muted);
    if(S.pursuit && G.bMapFromRoad) Text(TEXT("Триває погоня"),643,641,18,Red,.5);
}

void Dash::Records()
{
    ChromeFrame(TEXT("ОГЛЯД КАР’ЄРИ"));
    Rect(110,143,355,441,Glass); Box(110,143,355,441);
    Text(P.police ? TEXT("ПОЛІЦІЯ") : TEXT("ГОНЩИК"),135,175,24,Accent);
    Text(FString::Printf(TEXT("Ранг   %d"),D.Rank()),437,175,20,White,1);
    const TCHAR* Keys[]={TEXT("Кар’єрні SP"),TEXT("Медалі"),TEXT("Перемоги"),TEXT("Затримання"),
        TEXT("Втечі"),TEXT("Камера"),TEXT("Зона швидкості"),TEXT("Авто в гаражі")};
    int Owned=0;
    for(const auto& Item:P.cars) if(Item.owned) ++Owned;
    const int Values[]={D.points,D.medals,D.wins,D.busts,D.escapes,D.bestSpeed,D.bestZone,Owned};
    for(int I=0;I<8;++I)
    {
        double Y=237+40*I;
        Text(Keys[I],135,Y,19,Muted);
        Text(FString::FromInt(Values[I])+(I==5 || I==6 ? TEXT(" км/год") : I==7 ? TEXT(" / 10") : TEXT("")),437,Y,19,White,1);
    }
    Bar(135,204,301,D.Rank()>=60 ? 1 : D.points%15000/15000.,Accent);
    Rect(490,143,674,441,Glass); Box(490,143,674,441);
    Text(TEXT("ПОДІЯ"),517,175,18,Muted);
    Text(TEXT("МЕДАЛЬ"),937,175,18,Muted,1);
    Text(TEXT("ЧАС"),1139,175,18,Muted,1);
    int Row=0;
    for(int I=1;I<RivWay::EventCount;++I)
    {
        const auto& E=RivWay::Events[I];
        if(!E.Available(P.police) || E.kind==RivWay::Event::Cruise) continue;
        const double Y=216+41*Row++;
        Line(515,Y-19,1137,Y-19,Fade(Chrome,.28f));
        Text(Events[I],517,Y,17,D.contract==I ? Accent : White,0,293);
        Text(D.stars[I] ? Medals[D.stars[I]] : TEXT("—"),937,Y,17,Medal(D.stars[I]),1);
        Text(D.bestMs[I] ? Time(D.bestMs[I]*.001) : TEXT("—"),1139,Y,18,White,1);
    }
    Button(TEXT("Esc"),TEXT("Назад"),123,640);
    Button(TEXT("Enter"),TEXT("Карта"),1160,640,true);
}

void Dash::Pause()
{
    Fill(Fade(Ink,.58f));
    ChromeFrame(TEXT("ПАУЗА"));
    const TCHAR* Items[]={TEXT("Продовжити"),TEXT("Карта"),S.phase==RivWay::Phase::Drive ? TEXT("На дорогу") : TEXT("Рестарт"),
        TEXT("У гараж"),TEXT("Друзі у Steam"),TEXT("Керування"),TEXT("Вийти з гри")};
    for(int I=0;I<7;++I)
    {
        const double Y=157+55*I;
        Hot(I,113,Y,383,48);
        Selection(113,Y,425,48,G.PauseRow==I,G.Cursor==I);
        Text(FString(Items[I]).ToUpper(),143,Y+24,23,G.PauseRow==I ? White : Muted);
    }
    MissionInfo(S.event,824,143,339);
    Button(TEXT("Esc"),TEXT("На дорогу"),123,640);
    Button(TEXT("Enter"),TEXT("Вибрати"),1162,640,true);
}
void Dash::Controls()
{
    Fill(Fade(Ink,.63f));
    ChromeFrame(TEXT("КЕРУВАННЯ"));
    const TCHAR* Keys[]={TEXT("W  S"),TEXT("A  D"),TEXT("Пробіл"),TEXT("Shift"),TEXT("Q  X"),
        TEXT("C  /  B"),TEXT("R"),TEXT("M"),TEXT("E"),TEXT("H"),TEXT("G"),
        TEXT("I  /  L"),TEXT("Esc"),TEXT("F1  /  F3"),TEXT("PgUp  PgDn"),TEXT("U")};
    const TCHAR* Info[]={TEXT("Газ, гальма та задній хід"),TEXT("Кермо"),TEXT("Ручник у повороті для дрифту  /  виїзд"),
        TEXT("Нітро"),TEXT("Лівий та правий пристрої"),TEXT("Змінити камеру  /  дивитися назад"),TEXT("Повернути авто на дорогу"),
        TEXT("Карта подій"),TEXT("Почати подію поряд"),TEXT("Дуель або перехоплення на ходу"),
        TEXT("Повернутися в гараж і зберегти SP"),TEXT("Запросити у Steam  /  покинути лобі"),
        TEXT("Пауза або назад"),TEXT("Керування  /  лічильник FPS"),TEXT("Вкладки гаража"),TEXT("Поліпшити пристрій")};
    for(int I=0;I<16;++I)
    {
        const double X=117+532*(I/8),Y=155+52*(I%8);
        Rect(X,Y,509,48,Glass);
        Text(Keys[I],X+55,Y+24,19,Accent,.5,98);
        Text(Info[I],X+117,Y+24,18,White,0,380);
    }
    Button(TEXT("Esc"),TEXT("Назад"),120,640);
}
void Dash::Friends()
{
    Fill(Fade(Ink,.58f));
    ChromeFrame(TEXT("ДРУЗІ   /   STEAM"));
    Rect(112,158,538,405,Glass);
    Box(112,158,538,405);
    Text(G.Driver,140,194,26,White,0,477);
    Text(G.SteamId.IsEmpty() ? TEXT("Гра без підключення") : FString(TEXT("SteamID   "))+G.SteamId,140,231,18,Muted);
    Text(G.SyncText,140,269,18,Accent,0,471);
    Line(140,299,620,299,Chrome);
    Text(G.LobbyStatus,140,324,18,White,0,482);
    Hot(0,130,359,484,42);
    Hot(1,130,404,484,42);
    if(G.Cursor==0 || G.Cursor==1) Rect(130,359+45*G.Cursor,484,42,Fade(Accent,.28f));
    Button(TEXT("I"),TEXT("Запросити друга"),140,380);
    Button(TEXT("L"),TEXT("Покинути лобі"),140,425);
    if(Player.Lobby && Player.Lobby->Other())
        Text(Player.Lobby->FriendName(),140,462,19,Mint,0,473);
    Text(G.Solo ? TEXT("Після виходу відновиться ваш заїзд.") :
        TEXT("Відкриття лобі зберігає поточний заїзд."),140,497,18,Muted);
    Text(TEXT("Події й нагороди зараховуються господарю."),140,525,17,Muted,0,487);
    Button(TEXT("Esc"),TEXT("Назад"),119,640);
}
void Dash::Conflict()
{
    if(!G.Storage || !G.Storage->Disputed()) return;
    Fill(Fade(Ink,.86f));
    Text(TEXT("ДВІ ВЕРСІЇ ПРОГРЕСУ"),640,116,33,White,.5);
    Text(TEXT("Виберіть профіль для продовження. Обидві копії залишаться на диску."),640,171,19,Muted,.5);
    for(int I=0;I<2;++I)
    {
        const auto& A=G.Storage->Alternative(I);
        const auto& Profile=A.run.profile;
        const double X=217+433*I;
        Hot(I,X,223,411,300);
        Rect(X,223,411,300,Glass);
        Box(X,223,411,300,G.Choice==I ? White : Chrome,G.Choice==I ? 2 : 1);
        Selection(X,224,401,56,G.Choice==I);
        Text(I ? TEXT("Steam Cloud") : TEXT("Цей комп’ютер"),X+25,251,24);
        Text(FDateTime(int64(A.stamp)).ToString(TEXT("%d.%m.%Y   %H:%M UTC")),X+25,304,17,Muted);
        Text(Vehicle(Profile.selected),X+25,342,21,White,0,360);
        Text(Money(Profile.bank),X+25,379,20,Gold);
        Text(FString::Printf(TEXT("Медалі   %d   /   Ранг   %d"),Profile.Driver().medals,Profile.Driver().Rank()),
             X+25,416,19);
        Text(A.driving ? FString(Events[A.run.event]) : TEXT("Гараж"),X+25,459,18,Accent,0,359);
        if(A.driving) Text(Time(A.run.elapsed),X+25,490,16,White);
    }
    Button(TEXT("A   D"),TEXT("Обрати"),239,607);
    Button(TEXT("Esc"),TEXT("Вийти без змін"),501,607);
    Button(TEXT("Enter"),TEXT("Відновити"),1035,607,true);
}
void Dash::Finish()
{
    Fill(Fade(Ink,.56f));
    const auto& R=S.result;
    const Color Tone=R.busted ? Red : Medal(R.medal);
    Gradient(125,174,1030,373,Fade(Ink,.22f),Fade(Ink,.78f),true);
    Text(Events[S.event],640,210,25,White,.5);
    Text(R.busted ? (P.police ? TEXT("АВТО РОЗБИТО") : TEXT("ЗАТРИМАНО")) :
        R.medal ? Medals[R.medal] : TEXT("ЗАЇЗД ЗАВЕРШЕНО"),640,284,64,Tone,.5,982,true);
    Line(333,336,947,336,Chrome);
    Text(Time(R.seconds),640,378,35,White,.5);
    if(R.place) Text(FString::Printf(TEXT("%d / %d   МІСЦЕ"),R.place,S.grid+1),391,379,21,White,.5);
    if(R.record) Text(TEXT("ОСОБИСТИЙ РЕКОРД"),890,379,18,Mint,.5);
    Text(FString(R.busted ? TEXT("– ") : TEXT("+ "))+Money(R.busted ? R.lost : R.payout),640,447,37,Gold,.5);
    if(S.pursuit) Text(TEXT("Погоня триває. Відірвіться від поліції, щоб зберегти SP."),640,505,18,Amber,.5);
    Button(TEXT("R"),TEXT("Ще раз"),322,590);
    Button(TEXT("G"),TEXT("Гараж"),561,590);
    Button(TEXT("Enter"),R.busted ? TEXT("У гараж") : TEXT("Продовжити"),944,590,true);
}
void Dash::Overlay()
{
    if(G.NoteLife>0 && G.Ask==ERivAsk::Nothing)
    {
        const double Y=G.Page==Page::Road ? 182 : 566;
        const double Mid=G.Page==Page::Road ? 640 : G.Page==Page::Garage ? 926 : 772;
        const double Row=G.Page==Page::Garage || G.Page==Page::Road ? Y : 462;
        const float A=float(FMath::Min(1.,G.NoteLife*3.2));
        Rect(Mid-218,Row-17,436,35,Fade(Ink,.87f*A));
        Rect(Mid-218,Row-17,3,35,Fade(Accent,A));
        Text(G.Note,Mid,Row,18,Fade(White,A),.5,406);
    }
    if(G.Ask!=ERivAsk::Nothing)
    {
        G.Cursor=-1;
        G.HitAreas.Reset();
        Fill(Fade(Ink,.64f));
        Rect(353,243,574,233,Fade(Ink,.94f)); Box(353,243,574,233,White);
        Rect(353,243,574,3,Accent);
        Text(G.Prompt(),640,290,25,White,.5,532);
        if(G.Ask==ERivAsk::Buy || G.Ask==ERivAsk::Improve || G.Ask==ERivAsk::Research)
        {
            Text(Money(P.bank)+TEXT("   –   ")+Money(G.Price())+TEXT("    =    ")+Money(P.bank-G.Price()),640,346,22,Gold,.5,534);
        }
        else if(G.Ask==ERivAsk::Forfeit) Text(FString(TEXT("Під ризиком   "))+Money(S.unbanked),640,346,21,Red,.5);
        else Text(TEXT("Підтвердьте дію"),640,346,19,Muted,.5);
        for(int I=0;I<2;++I)
        {
            const int X=434+214*I;
            Hot(I,X,394,196,48);
            const bool Focused=G.bYes==(I==0);
            Rect(X,394,196,48,Focused ? Steel : Glass);
            Box(X,394,196,48,Focused || G.Cursor==I ? White : Chrome);
            Text(I ? TEXT("Ні") : TEXT("Так"),X+98,418,20,White,.5);
        }
    }
    if(Player.bShowFPS)
    {
        Rect(15,12,80,26,Glass);
        Text(FString::Printf(TEXT("%d FPS"),Player.FPS),55,25,16,Mint,.5);
    }
}
void Dash::Paint()
{
    if(G.Page==Page::Road && S.crash.Active())
    {
        const double Seconds=S.crash.Time();
        const double BarHeight=RivWay::Smooth(Seconds/.13)*72;
        const double Dust=RivWay::Smooth(Seconds/.42)*(1-RivWay::Smooth((Seconds-1.9)/1.1));
        for(int I=0;I<18;++I)
        {
            const double A=I*2.39996;
            const double Age=Seconds*(.75+.04*(I%7));
            const double X=578+230*std::cos(A)+S.crash.side*87*Age;
            const double Y=498+55*std::sin(A)-Age*(48+16*(I%4));
            const double Radius=65+Age*68;
            Glow(X,Y,Radius,Radius*.66,Color(.38f,.33f,.29f,float(Dust*.21)));
        }
        Fill(Fade(White,float(.62*(1-RivWay::Smooth(Seconds/.13)))));
        Rect(-L/K,-T/K,C.SizeX/K,T/K+BarHeight,Color::Black);
        Rect(-L/K,720-BarHeight,C.SizeX/K,T/K+BarHeight,Color::Black);
        Fill(Fade(Color::Black,float(1-RivWay::Smooth((S.crash.remaining-.075)/.22))));
        return;
    }
    if(G.InGarage()) Gradient(-L/K,-T/K,485+L/K,C.SizeY/K,Fade(Ink,.83f),Fade(Ink,0));
    switch(G.Page)
    {
        case Page::Garage: Home(); break;
        case Page::Records: Records(); break;
        case Page::Goals: case Page::Map: Map(); break;
        case Page::Performance: case Page::Cars: case Page::Equipment: case Page::Personalise: Workshop(); break;
        case Page::Road: Road(); break;
        case Page::Pause: Pause(); break;
        case Page::Results: Finish(); break;
        case Page::Help: Controls(); break;
        case Page::Friends: Friends(); break;
        case Page::Conflict: Conflict(); break;
    }
    Overlay();
    if(G.Page==Page::Road && S.crash.immunity>2.02)
        Fill(Fade(Color::Black,float(RivWay::Smooth((S.crash.immunity-2.02)/.38))));
}
}
void FRivGame::Draw(APadCar& Car,APadHud& Hud,UCanvas& Canvas)
{
    if(!Visuals || !Visuals->Ready() || Canvas.SizeX<2 || Canvas.SizeY<2) return;
    RivHUD::Dash(*this,Car,Hud,Canvas).Paint();
}
