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
void Dash::Shade(double X,double Y,double W,double Height,double Opacity,double Falloff)
{
    // A short black falloff under the content, with no opaque outer band.
    const Color Core=Fade(Color::Black,float(Opacity)),Clear=Fade(Core,0);
    Rect(X,Y,W,Height,Core);
    const double Z=Falloff;
    if(Z<.01) return;
    Gradient(X-Z,Y,Z,Height,Clear,Core);
    Gradient(X+W,Y,Z,Height,Core,Clear);
    Gradient(X,Y-Z,W,Z,Clear,Core,true);
    Gradient(X,Y+Height,W,Z,Core,Clear,true);
    for(int U:{-1,1}) for(int V:{-1,1})
    {
        const double A=U<0 ? X : X+W,B=V<0 ? Y : Y+Height;
        const Vec Root=Screen(A,B);
        TArray<FCanvasUVTri> Corners;
        for(int J=0;J<10;++J)
        {
            auto Corner=[&](int N)
            {
                const Vec Q=Polar(Z*K,N*9.);
                return Root+Vec(Q.X*U,Q.Y*V);
            };
            Corners.Add(Face(Root,Corner(J),Corner(J+1),Core,Clear,Clear));
        }
        Shapes(C,Corners);
    }
}
void Dash::Panel(double X,double Y,double W,double Height,double Opacity)
{
    Shade(X,Y,W,Height,Opacity,17);
    Round(X,Y,W,Height,2.6,Fade(White,.56f),1.12);
}
void Dash::Line(double X,double Y,double A,double B,Color Tint,double W)
{
    const Vec Segment[]={Vec(X,Y),Vec(A,B)};
    Stroke(MakeArrayView(Segment),Tint,W);
}
void Dash::Stroke(TConstArrayView<Vec> Path,Color Tint,double Width)
{
    if(Path.Num()<2 || Tint.A<.001f || Width<=0) return;
    // Canvas lines discard opacity and rasterize on pixel boundaries. Build
    // one joined strip in physical screen pixels, with a coverage ramp on
    // both sides so even a subpixel road survives a smooth pan or zoom.
    const double Radius=Width*K*.5;
    const double Edge=.625;
    const double Outer=Radius+Edge,Inner=FMath::Max(.01,Radius-Edge);
    Tint.A*=float(FMath::Min(1.,Radius/Edge));
    const Color Clear=Fade(Tint,0);
    const Color Tone[]={Clear,Tint,Tint,Clear};
    TArray<FCanvasUVTri> Faces;
    Faces.Reserve(6*(Path.Num()-1));
    Vec Prev[4]{};
    Vec Prior(0,0);
    const int Last=Path.Num()-1;
    const bool Loop=Last>2 && Path[0].Equals(Path[Last],.0001);
    if(Loop) Prior=(Path[Last]-Path[Last-1]).GetSafeNormal();
    for(int I=0;I<=Last;++I)
    {
        const auto Current=Path[I];
        const Vec Forward=I<Last ? (Path[I+1]-Current).GetSafeNormal() :
            Loop ? (Path[1]-Path[0]).GetSafeNormal() : Prior;
        if(Prior.IsNearlyZero()) Prior=Forward;
        Vec Axis=(Prior+Forward).GetSafeNormal();
        if(Axis.IsNearlyZero()) Axis=Prior;
        const Vec N=Vec(-Axis.Y,Axis.X)/FMath::Max(.58,Vec::DotProduct(Axis,Prior));
        Vec Pixel=Screen(Current.X,Current.Y);
        if(!Loop && I==0) Pixel-=Axis*.38;
        if(!Loop && I==Last) Pixel+=Axis*.38;
        const Vec Now[]={Pixel-N*Outer,Pixel-N*Inner,Pixel+N*Inner,Pixel+N*Outer};
        if(I) for(int J=0;J<3;++J)
        {
            Faces.Add(Face(Prev[J],Prev[J+1],Now[J+1],Tone[J],Tone[J+1],Tone[J+1]));
            Faces.Add(Face(Prev[J],Now[J+1],Now[J],Tone[J],Tone[J+1],Tone[J]));
        }
        for(int J=0;J<4;++J) Prev[J]=Now[J];
        Prior=Forward;
    }
    Shapes(C,Faces);
}
void Dash::Round(double X,double Y,double W,double Height,double R,Color Tint,double Thickness)
{
    R=FMath::Min(R,.5*FMath::Min(W,Height));
    if(R<.6) { Box(X,Y,W,Height,Tint,Thickness); return; }
    const Vec Centres[]={{X+W-R,Y+R},{X+W-R,Y+Height-R},{X+R,Y+Height-R},{X+R,Y+R}};
    TArray<Vec> Path;
    const int N=FMath::Clamp(int(R*K*.7),4,24);
    Path.Reserve((N+1)*4+1);
    for(int I=0;I<4;++I)
        for(int J=0;J<=N;++J)
            Path.Add(Centres[I]+Polar(R,-90+90*I+90.*J/N));
    Path.Add(Vec(Path[0]));
    Stroke(Path,Tint,Thickness);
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
    if(To<=From || R<=0 || Tint.A<=0) return;
    TArray<Vec> Path;
    const int Count=FMath::Clamp(int((To-From)*std::sqrt(R*K)/32)+1,4,360);
    Path.Reserve(Count+1);
    for(int I=0;I<=Count;++I) Path.Add(Vec(X,Y)+Polar(R,From+(To-From)*I/Count));
    Stroke(Path,Tint,W);
}
void Dash::Dot(double X,double Y,double R,Color Tint)
{
    if(R<=0 || Tint.A<=0) return;
    const int N=FMath::Clamp(int(11.5*std::sqrt(R*K)),12,260);
    TArray<FCanvasUVTri> Faces;
    Faces.Reserve(N*3);
    const auto Centre=Screen(X,Y);
    const double Inside=FMath::Max(.01,K*R-.6),Outside=K*R+.6;
    const auto Clear=Fade(Tint,0);
    Vec Previous(1,0);
    for(int I=1;I<=N;++I)
    {
        const auto Direction=Polar(1.,360.*I/N);
        const Vec A=Centre+Previous*Inside,B=Centre+Direction*Inside;
        const Vec D1=Centre+Previous*Outside,E=Centre+Direction*Outside;
        Faces.Add(Face(Centre,A,B,Tint,Tint,Tint));
        Faces.Add(Face(A,D1,E,Tint,Clear,Clear));
        Faces.Add(Face(A,E,B,Tint,Clear,Tint));
        Previous=Direction;
    }
    Shapes(C,Faces);
}
void Dash::Halo(double X,double Y,double R,Color Tint)
{
    if(Tint.A<=0 || R<=0) return;
    const double Stops[]={.28,.48,.65,.78,.87,.935,.966,.992,1.,1.035};
    const double Intensities[]={0,.028,.085,.177,.324,.57,.82,1.,.83,0};
    constexpr int Rings=UE_ARRAY_COUNT(Stops);
    const int N=FMath::Clamp(int(15*std::sqrt(R*K)),72,320);
    const Vec Centre=Screen(X,Y);
    TArray<FCanvasUVTri> Faces;
    Faces.Reserve(N*(Rings-1)*2);
    Vec Prev(R*K,0);
    for(int I=1;I<=N;++I)
    {
        const Vec Next=Polar(R*K,360.*I/N);
        for(int J=1;J<Rings;++J)
        {
            const Color Inner=Fade(Tint,float(Tint.A*Intensities[J-1]));
            const Color Outer=Fade(Tint,float(Tint.A*Intensities[J]));
            const Vec A=Centre+Prev*Stops[J-1],B=Centre+Next*Stops[J-1];
            const Vec E=Centre+Prev*Stops[J],F=Centre+Next*Stops[J];
            Faces.Add(Face(A,E,F,Inner,Outer,Outer));
            Faces.Add(Face(A,F,B,Inner,Outer,Inner));
        }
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
void Dash::Soft(double X,double Y,double W,double Height,double R,Color Start,Color End,bool Vertical)
{
    if(W<.1 || Height<.1 || (Start.A<.001f && End.A<.001f)) return;
    R=RivWay::Limit(R,.05,FMath::Min(W,Height)*.5);
    const Vec Centre=Screen(X+W/2,Y+Height/2);
    const Vec Centres[]={Screen(X+W-R,Y+R),Screen(X+W-R,Y+Height-R),Screen(X+R,Y+Height-R),Screen(X+R,Y+R)};
    const int N=FMath::Clamp(int(R*K*.72+1),4,32);
    TArray<FCanvasUVTri> Faces;
    Faces.Reserve((N+1)*12);
    auto Tone=[&](double U) { const float A=float(RivWay::Limit(U,0,1)); return Start*(1-A)+End*A; };
    const auto Mid=Tone(.5);
    Vec A,B;
    Color Prior=Mid;
    for(int I=0;I<=4*(N+1);++I)
    {
        const int Corner=(I/(N+1))%4;
        const Vec Dir=Polar(1,-90+Corner*90+90.*(I%(N+1))/N);
        const Vec D1=Centres[Corner]+Dir*FMath::Max(.0,K*R-.62);
        const Vec E=Centres[Corner]+Dir*(K*R+.62);
        const auto New=Tone(.5+(Vertical ? (D1.Y-Centre.Y)/(Height*K) : (D1.X-Centre.X)/(W*K)));
        if(I)
        {
            Faces.Add(Face(Centre,A,D1,Mid,Prior,New));
            Faces.Add(Face(A,B,E,Prior,Fade(Prior,0),Fade(New,0)));
            Faces.Add(Face(A,E,D1,Prior,Fade(New,0),New));
        }
        Prior=New; A=D1; B=E;
    }
    Shapes(C,Faces);
}
void Dash::Keycap(const FString& Key,double X,double Y,double W)
{
    const Color Cap=Fade(White,.88f);
    if(Key==TEXT("Enter")) { Badge(ReturnKey,X+W*.5,Y,11.8,Cap); return; }
    Soft(X,Y-8.7,W,17.4,2.4,White,Cap,true);
    Text(Key,X+W*.5,Y-.25,14.5,Ink,.5,W-4,true,.79);
}
void Dash::Button(FString Key,FString Label,double X,double Y,bool Right)
{
    const bool Pair=Key==TEXT("A  D") || Key==TEXT("A   D") || Key==TEXT("W  S") || Key==TEXT("+  –");
    const double W=Pair ? 48 : Key==TEXT("Enter") ? 24 : FMath::Max(23.,11.+Key.Len()*7.15);
    const double Start=Right ? X-W-Label.Len()*7.2-9 : X;
    if(Pair) { Keycap(Key.Left(1),Start,Y,22); Keycap(Key.Right(1),Start+26,Y,22); }
    else Keycap(Key,Start,Y,W);
    Text(Label,Start+W+9,Y-.2,16,White,0,Right ? X-Start-W-9 : 0);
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
    if(!Focused && !Hover) return;
    const double A=Focused ? 1-std::pow(1-RivWay::Limit(G.SelectionAge/.18,0,1),3.) : 1.;
    const double H1=Height*(.075+.925*A), Top=Y+(Height-H1)*.5;
    const float Intensity=Focused ? float(.32+.15*(1-A)) : .16f;
    Soft(X,Top,W,H1,2.75,Fade(White,Intensity),Fade(White,0));
    if(!Focused) return;
    Gradient(X+3,Top,W-4,1.17,Fade(White,.92f),Fade(White,0));
    Gradient(X+3,Top+H1-1,W-4,1.17,Fade(White,.90f),Fade(White,0));
    if(H1>7)
    {
        Line(X+.5,Top+3,X+.5,Top+H1-3,White,1.22);
        Arc(X+3,Top+3,2.5,180,270,White,1.2);
        Arc(X+3,Top+H1-3,2.5,90,180,White,1.2);
    }
}

void Dash::ChromeFrame(FString Title)
{
    Gradient(-L/K,-T/K,C.SizeX/K,T/K+132,Fade(Color::Black,.50f),Fade(Color::Black,0),true);
    Gradient(-L/K,523,C.SizeX/K,197+T/K,Fade(Color::Black,0),Fade(Color::Black,.64f),true);
    const double Sweep=RivWay::Smooth(G.PageAge/.235);
    for(double Y:{108.,611.})
    {
        const double R=19.5,Sign=Y<400 ? -1 : 1;
        const Color Tint=Fade(White,float(.58*Sweep));
        Line(640-527*Sweep,Y,640+527*Sweep,Y,Tint,1.24);
        for(int Side:{-1,1})
        {
            const double X=640+Side*527*Sweep;
            const double Start=Sign<0 ? 90. : -90.;
            const double End=Start+45*Sign*Side;
            Arc(X,Y+Sign*R,R,FMath::Min(End,Start),FMath::Max(End,Start),Tint,1.24);
            const auto Bend=Vec(X,Y+Sign*R)+Polar(R,End);
            for(int J=0;J<18;++J)
                Line(Bend+Vec(Side,Sign)*(J*2.44),Bend+Vec(Side,Sign)*((J+1)*2.44),
                     Fade(Tint,float(.49*Sweep*(1-J/18.))),1.07);
        }
    }
    Text(Title.ToUpper(),130-28*(1-Sweep),63,30,White,0,650,false,.775);
    const int Tab=G.Page==Page::Map ? 0 : G.Page==Page::Records ? 2 : G.Page==Page::Friends ? 3 : 1;
    Keycap(TEXT("Page Up"),135,90,53);
    Keycap(TEXT("Page Down"),288,90,66);
    for(int I=0;I<4;++I)
    {
        const double X=202+20*I;
        if(I==Tab) Soft(X,84,11,11,2,White,White);
        else Round(X,84,11,11,2,Fade(White,.52f),1.16);
    }
    Text(Vehicle(P.selected),1036,59,20,White,1,235);
    Badge(P.police ? Law : Heat,1057,59,11.5,Accent);
    Text(FString::FromInt(FMath::Max(1,S.heat)),1075,59,18,Accent,.5);
    Text(Money(P.bank),1079,81,21,Gold,1,194);
    Soft(1086,50,41,41,2,Fade(White,.05f),Fade(White,.16f),true);
    Round(1086,50,41,41,2,White,1.33);
    Badge(Person,1106.5,72,19.5,Fade(White,.91f));
    Badge(RankRing,1151,70,20.5,Accent);
    Text(FString::FromInt(D.Rank(P.police)),1151,70,18,White,.5,25);
    Text(G.Driver,869,82,15,Fade(White,.75f),1,174);
}
void Dash::Home()
{
    ChromeFrame(P.police ? TEXT("ШТАБ ПОЛІЦІЇ") : TEXT("ГАРАЖ"));
    const TCHAR* Rows[]={P.police ? TEXT("Вийти на патрулювання") : TEXT("Виїхати з гаража"),TEXT("Огляд кар’єри"),
        P.police ? TEXT("Змінити наказ") : TEXT("Змінити Speedlist"),TEXT("Вибір авто"),TEXT("Техніка погоні"),TEXT("Персоналізація"),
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
    Objectives(899,238,268);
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

void Dash::Records()
{
    ChromeFrame(TEXT("ОГЛЯД КАР’ЄРИ"));
    Rect(110,143,355,441,Glass); Box(110,143,355,441);
    Text(P.police ? TEXT("ПОЛІЦІЯ") : TEXT("ГОНЩИК"),135,175,24,Accent);
    Text(FString::Printf(TEXT("Ранг   %d"),D.Rank(P.police)),437,175,20,White,1);
    const TCHAR* Keys[]={TEXT("Кар’єрні SP"),TEXT("Медалі"),TEXT("Перемоги"),TEXT("Затримання"),
        TEXT("Втечі"),TEXT("Рекорд швидкості"),TEXT("Зона швидкості"),TEXT("Авто в гаражі")};
    int Owned=0;
    for(const auto& Item:P.cars) if(Item.owned) ++Owned;
    const int Values[]={D.points,D.medals,D.wins,D.busts,D.escapes,D.bestSpeed,D.bestZone,Owned};
    for(int I=0;I<8;++I)
    {
        double Y=237+40*I;
        Text(Keys[I],135,Y,19,Muted);
        Text(FString::FromInt(Values[I])+(I==5 || I==6 ? TEXT(" км/год") : I==7 ? TEXT(" / 10") : TEXT("")),437,Y,19,White,1);
    }
    Bar(135,204,301,D.Rank(P.police)>=60 ? 1 : D.points%15000/15000.,Accent);
    Rect(490,143,674,441,Glass); Box(490,143,674,441);
    Text(TEXT("ПОДІЯ"),517,175,18,Muted);
    Text(TEXT("МЕДАЛЬ"),937,175,18,Muted,1);
    Text(TEXT("ЧАС"),1139,175,18,Muted,1);
    int Row=0;
    for(int I=1;I<RivWay::EventCount;++I)
    {
        const auto& E=RivWay::Events[I];
        if(!E.Available(P.police) || E.kind==RivWay::Event::Cruise) continue;
        if(Row++/8!=G.Row) continue;
        const double Y=216+41*((Row-1)%8);
        Line(515,Y-19,1137,Y-19,Fade(Chrome,.28f));
        Text(Events[I],517,Y,17,D.contract==I ? Accent : White,0,293);
        Text(D.stars[I] ? Medals[D.stars[I]] : TEXT("—"),937,Y,17,Medal(D.stars[I]),1);
        Text(D.bestMs[I] ? Time(D.bestMs[I]*.001) : TEXT("—"),1139,Y,18,White,1);
    }
    Text(FString::Printf(TEXT("◀    %d   /   %d    ▶"),G.Row+1,P.police ? 2 : 3),835,559,16,White,.5);
    Button(TEXT("Esc"),TEXT("Назад"),123,640);
    Button(TEXT("A   D"),TEXT("Сторінка"),284,640);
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
    Panel(836,152,327,92);
    Text(Events[S.event],1147,178,21,White,1,297);
    Text(Kinds[int(S.Kind())],1147,215,18,Accent,1,274);
    Objectives(871,269,292);
    Text(Money(S.unbanked),1147,497,23,Gold,1);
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
        Text(FString::Printf(TEXT("Медалі   %d   /   Ранг   %d"),Profile.Driver().medals,Profile.Driver().Rank(Profile.police)),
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
    if(G.ProofSheet) { Proof(); return; }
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
        case Page::Goals: Goals(); break;
        case Page::Map: Map(); break;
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
