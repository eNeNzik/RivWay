#include "Dashboard.h"
#include "RoadKeys.h"
#include "Development.h"
#include "DriveLobby.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "GlobalRenderResources.h"
#include "FleetView.h"
#include "ProgressStore.h"
#include "GameFramework/PlayerController.h"
#include <array>

namespace RivHUD
{
Dash::Dash(FRivGame& Game,APadCar& Car,APadHud& Hud,UCanvas& Canvas)
    : G(Game),Player(Car),H(Hud),C(Canvas),S(G.Run),P(S.profile),D(P.Driver()),
      K(FMath::Min(C.SizeX/1280.f,C.SizeY/720.f)),L((C.SizeX-1280*K)/2),T((C.SizeY-720*K)/2),
      Accent(P.police ? Blue : Amber)
{
    RivText::Use(P.settings.language);
    G.UiScale=K; G.UiLeft=L; G.UiTop=T;
    // UE 5.9 asks the UObject for its cache type even with a Slate typeface.
    // FCoreStyle provides a composite font, with no UFont as its FontObject.
    if(!H.CanvasFont)
    {
        H.CanvasFont=NewObject<UFont>(&H);
        H.CanvasFont->FontCacheType=EFontCacheType::Runtime;
    }
    G.Cursor=-1;
    G.HotKey=FKey();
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
// Rounded, smooth opacity falloff for 2D captions and the Canvas fallback.
// Draw a single mesh of adjacent bands. The lettering is a later draw.
void Dash::CaptionShade(Vec Centre,double Width,double Height,double Opacity)
{
    if(Opacity<=.001 || Width<=0 || Height<=0) return;
    constexpr int Segments=9,Bands=5;
    TArray<FCanvasUVTri> Faces;
    Faces.Reserve(4*(Segments+1)*(1+2*Bands));
    const Vec Origin=Screen(Centre.X,Centre.Y);
    const Color Core=Fade(Ink,float(Opacity));
    const Vec Extent=Vec(Width*.5,Height*.38)*K;
    const Vec FadeSize=Vec(.59,.24)*(Height*K);
    constexpr int Count=4*(Segments+1);
    static const auto Directions=[]()
    {
        std::array<Vec,Count> Corners;
        for(int I=0;I<Count;++I)
            Corners[I]=Polar(1.,-90+90.*(I/(Segments+1))+90.*(I%(Segments+1))/Segments);
        return Corners;
    }();
    Vec Inner[Count],Delta[Count];
    for(int I=0;I<Count;++I)
    {
        const int Corner=I/(Segments+1);
        Inner[I]=Origin+Vec(Corner<2 ? Extent.X : -Extent.X,
                            Corner==1 || Corner==2 ? Extent.Y : -Extent.Y);
        Delta[I]=Vec(Directions[I].X*FadeSize.X,Directions[I].Y*FadeSize.Y);
    }
    for(int I=0;I<Count;++I)
    {
        const int Next=(I+1)%Count;
        Vec A=Inner[I],B=Inner[Next];
        const bool Edge=I%(Segments+1)==Segments;
        if(Edge) Faces.Add(Face(Origin,A,B,Core,Core,Core));
        auto NearTone=Core;
        for(int J=1;J<=Bands;++J)
        {
            const double T1=double(J)/Bands;
            const auto FarTone=Fade(Core,float(Opacity*(1.-RivWay::Smooth(T1))));
            const auto E=Inner[I]+Delta[I]*T1,F=Inner[Next]+Delta[Next]*T1;
            Faces.Add(Face(A,E,F,NearTone,FarTone,FarTone));
            if(J>1 || Edge) Faces.Add(Face(A,F,B,NearTone,FarTone,NearTone));
            A=E; B=F; NearTone=FarTone;
        }
    }
    Shapes(C,Faces);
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
void Dash::Stroke(TConstArrayView<Vec> Path,Color Tint,double Width,double Feather)
{
    if(Path.Num()<2 || Tint.A<.001f || Width<=0) return;
    // Canvas lines discard opacity and rasterize on pixel boundaries. Build
    // one joined strip in physical screen pixels, with a coverage ramp on
    // both sides so even a subpixel road survives a smooth pan or zoom.
    const double Radius=Width*K*.5;
    const double Edge=FMath::Max(.625,Feather*K);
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
void Dash::Text(FString Value,double X,double Y,double Size,Color Tint,double Anchor,double Max,bool Heavy,double Stretch,bool Outline)
{
    if(Value.IsEmpty() || Tint.A<=0) return;
    const float Pt=FMath::Max(6.f,float(FMath::RoundToInt(Size*K*.75)));
    auto Font=FCoreStyle::GetDefaultFontStyle(Heavy ? TEXT("Black") : TEXT("BoldCondensed"),Pt);
    if(Outline) Font.OutlineSettings=FFontOutlineSettings(FMath::Max(1,FMath::RoundToInt(K*1.1f)),Color(0,0,0,Tint.A));
    LabelItem Item(Screen(X,Y),FText::FromString(Value),Font,Tint);
    Item.Font=H.CanvasFont;
    Item.Scale=Vec(Stretch,1);
    const auto Extent=Item.Measure();
    double Width=Extent.X;
    if(Max>0 && Width>Max*K) { Item.Scale.X*=Max*K/Width; Width=Max*K; }
    Item.Position.X=FMath::RoundToDouble(Item.Position.X-Width*Anchor);
    Item.Position.Y=FMath::RoundToDouble(Item.Position.Y-Extent.Y*.5);
    if(Tint.R+Tint.G+Tint.B>.36)
    {
        const auto Amount=Size>=17 ? G.Distortion() : 0.;
        if(Amount>.05)
        {
            const auto Original=Item.Position;
            const double Jitter=(std::sin(int(G.Clock*29)+Y*.61)>0 ? 1. : -1.)*K*Amount;
            Item.Position.X+=Jitter*8;
            Item.SetColor(Color(.09f,.82f,1.f,float(Tint.A*Amount*.53)));
            C.DrawItem(Item);
            Item.Position=Original-Vec(Jitter*4,0.);
            Item.SetColor(Color(1.f,.16f,.27f,float(Tint.A*Amount*.42)));
            C.DrawItem(Item);
            Item.Position=Original;
            Item.SetColor(Tint);
        }
        Item.EnableShadow(Color(0,0,0,Tint.A*.55f),Vec(1,1));
    }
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
    Vec A=Centre,B=Centre;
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
    if(G.bPad)
    {
        const auto Binding=Key==TEXT("Esc") ? EKeys::Escape : Key==RIV_TEXT("Пробіл") ? EKeys::SpaceBar :
            FKey(FName(*Key));
        auto Pad=RivKeys::Button(G.Page,Binding);
        if(Key==TEXT("A")) Pad=EKeys::Gamepad_DPad_Left;
        if(Key==TEXT("D")) Pad=EKeys::Gamepad_DPad_Right;
        if(Key==TEXT("W")) Pad=EKeys::Gamepad_DPad_Up;
        if(Key==TEXT("S")) Pad=EKeys::Gamepad_DPad_Down;
        const double CX=X+W*.5;
        if(Pad==EKeys::Gamepad_DPad_Left || Pad==EKeys::Gamepad_DPad_Right ||
           Pad==EKeys::Gamepad_DPad_Up || Pad==EKeys::Gamepad_DPad_Down)
        {
            const int Angle=Pad==EKeys::Gamepad_DPad_Up ? 0 : Pad==EKeys::Gamepad_DPad_Left ? -90 :
                Pad==EKeys::Gamepad_DPad_Right ? 90 : 180;
            Soft(CX-10,Y-9,20,18,4,White,Cap);
            Badge(WayTurn,CX,Y,7,Ink,Angle);
            return;
        }
        if(Pad==EKeys::Gamepad_Special_Left)
        {
            Round(CX-9,Y-7,12,9,1,White,1.6);
            Soft(CX-4,Y-3,14,11,1,Cap,White);
            return;
        }
        const TCHAR* Face=Pad==EKeys::Gamepad_FaceButton_Bottom ? TEXT("A") :
            Pad==EKeys::Gamepad_FaceButton_Right ? TEXT("B") :
            Pad==EKeys::Gamepad_FaceButton_Left ? TEXT("X") :
            Pad==EKeys::Gamepad_FaceButton_Top ? TEXT("Y") : nullptr;
        if(Face)
        {
            Dot(CX,Y,10.2,Cap);
            Text(Face,CX,Y,15.5,Ink,.5,13,true,.92);
            return;
        }
        const TCHAR* Shoulder=Pad==EKeys::Gamepad_LeftShoulder ? TEXT("LB") :
            Pad==EKeys::Gamepad_RightShoulder ? TEXT("RB") :
            Pad==EKeys::Gamepad_LeftThumbstick ? TEXT("LS") :
            Pad==EKeys::Gamepad_RightThumbstick ? TEXT("RS") :
            Key==TEXT("+") ? TEXT("RT") : Key==TEXT("–") ? TEXT("LT") : nullptr;
        if(Shoulder)
        {
            Soft(CX-11,Y-9,22,18,5,White,Cap);
            Text(Shoulder,CX,Y,14,Ink,.5,18,true,.86);
            return;
        }
    }
    if(Key==TEXT("Enter")) { Badge(ReturnKey,X+W*.5,Y,11.8,Cap); return; }
    Soft(X,Y-8.7,W,17.4,2.4,White,Cap,true);
    Text(Key,X+W*.5,Y-.25,14.5,Ink,.5,W-4,true,.79);
}
void Dash::Button(FString Key,FString Label,double X,double Y,bool Right)
{
    const bool Pair=Key==TEXT("A  D") || Key==TEXT("A   D") || Key==TEXT("W  S") || Key==TEXT("+  –");
    const double W=Pair ? 48 : Key==TEXT("Enter") ? 24 : FMath::Max(23.,11.+Key.Len()*7.15);
    const double Start=Right ? X-W-Label.Len()*7.2-9 : X;
    const double Length=W+9+Label.Len()*7.2;
    if(G.Ask==ERivAsk::Nothing && G.Page!=Page::Road &&
       FBox2D(Vec(Start-5,Y-16),Vec(Start+Length+6,Y+16)).IsInsideOrOn(G.Mouse))
    {
        const bool Left=G.Mouse.X<Start+24;
        if(Pair) G.HotKey=Key[0]=='W' ? (Left ? EKeys::W : EKeys::S) :
                          Key[0]=='+' ? (Left ? EKeys::Equals : EKeys::Hyphen) : (Left ? EKeys::A : EKeys::D);
        else if(Key==RIV_TEXT("Пробіл")) G.HotKey=EKeys::SpaceBar;
        else if(Key==TEXT("Esc")) G.HotKey=EKeys::Escape;
        else G.HotKey=FKey(FName(*Key));
        Soft(Start-6,Y-14,Length+12,28,3,Fade(White,.29f),Fade(White,.025f));
        Gradient(Start-5,Y+13,Length+10,1,Fade(White,.85f),Fade(White,0));
    }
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
    Text(RivText::Upper(Title),130-28*(1-Sweep),63,30,White,0,650,false,.775);
    const int Tab=RivGarage::TabIndex(G.Page);
    if(G.InGarage() && G.Ask==ERivAsk::Nothing && FMath::Abs(G.Mouse.Y-90)<13)
    {
        if(G.Mouse.X>131 && G.Mouse.X<192) G.HotKey=EKeys::Q;
        if(G.Mouse.X>284 && G.Mouse.X<358) G.HotKey=EKeys::E;
    }
    if(G.InGarage())
    {
        Keycap(TEXT("Q"),158,90,31);
        Keycap(TEXT("E"),288,90,31);
    }
    for(int I=0;I<RivGarage::TabCount;++I)
    {
        const double X=232+20*(I-.5*(RivGarage::TabCount-1));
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
    Text(G.SteamId.IsEmpty() ? FString(RivText::Tr(*G.Driver)) : G.Driver,869,82,15,Fade(White,.75f),1,174);
}
void Dash::Home()
{
    ChromeFrame(P.police ? RIV_TEXT("ШТАБ ПОЛІЦІЇ") : RIV_TEXT("ГАРАЖ"));
    const TCHAR* Rows[]={P.police ? RIV_TEXT("Вийти на патрулювання") : RIV_TEXT("Виїхати з гаража"),RIV_TEXT("Налаштування"),
        P.police ? RIV_TEXT("Змінити наказ") : RIV_TEXT("Змінити Speedlist"),RIV_TEXT("Вибір авто"),RIV_TEXT("Техніка погоні"),RIV_TEXT("Персоналізація"),
        RIV_TEXT("Поліпшення"),RIV_TEXT("Онлайн"),P.police ? RIV_TEXT("Стати гонщиком") : RIV_TEXT("Стати поліцейським")};
    Glow(34,343,477+L/K,315,Fade(Color::Black,.26f));
    constexpr int Icons[]={Exit,Cog,List,Auto,Tech,Style,Tune,Network,Law};
    static_assert(UE_ARRAY_COUNT(Icons)==int(RivGarage::Item::Count) && UE_ARRAY_COUNT(Rows)==UE_ARRAY_COUNT(Icons));
    for(int I=0;I<RivGarage::Count(P.police);++I)
    {
        const int Id=int(RivGarage::RowAt(I));
        const double Age=G.SelectionAge<G.PageAge-.001 ? 1.0 : G.PageAge-.074*I;
        if(Age<0) continue;
        const double Y=147+47*I;
        const bool Active=G.Home==I;
        const double X=110-18*(1-RivWay::Smooth(Age/.13));
        const float A=float(RivWay::Smooth(Age/.07));
        Hot(I,110,Y,335,42);
        Selection(X,Y,409,42,Active,G.Cursor==I);
        const float Sweep=float(1-RivWay::Smooth(Age/.265));
        if(Sweep>0) Soft(X,Y,432,42,2.5,Fade(White,.82f*Sweep),Fade(White,0));
        const Color Base=RivGarage::RowAt(I)==RivGarage::Item::SwitchRole ? P.police ? Amber : Color(.10f,.65f,.79f) : White;
        const Color Tint=Active ? Fade(White,A) : G.Cursor==I ? White : Fade(Base,A*.59f);
        Badge(Icons[Id],139+X-110,Y+21,Active ? 15 : 11.8,Tint);
        Text(RivText::Upper(Rows[Id]),X+(Active ? 56 : 49),Y+21,Active ? 27 : 21,Tint,0,293,false,.8);
    }
    Objectives(899,238,268);
    Button(G.KeyLabel(EKeys::Tab),RIV_TEXT("Карта"),122,641);
    Button(TEXT("F1"),RIV_TEXT("Керування"),794,641);
    Button(TEXT("I"),RIV_TEXT("Запросити"),927,641);
    Button(TEXT("Enter"),RIV_TEXT("Вибрати"),1164,641,true);
    Text(RivText::Tr(*G.SyncText),122,675,14,Muted,0,760);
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
    Panel(112,130,349,340,.25);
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
        if(Selected) Selection(114,Y-17,345,40,true);
        Text(Stats[I],132,Y,17,Selected ? White : Fade(White,.86f),0,183);
        const TCHAR* UnitSuffix[]={RIV_TEXT(" км/год"),RIV_TEXT(" с"),TEXT(" g"),RIV_TEXT(" м"),TEXT(""),RIV_TEXT(" с")};
        const FString Before=Value(I,Now.Stat(I));
        const FString Label=(Selected && Upgrade ? Before+TEXT(" › ")+Value(I,After.Stat(I)) : Before)+UnitSuffix[I];
        Text(Label,440,Y,17,Selected && Upgrade ? Mint : White,1,130);
        const double Shown=G.BarValues[I];
        Bar(132,Y+14,240,Shown,White,5);
        if(Selected && Upgrade)
        {
            const double Extra=FMath::Max(0.,After.Bar(I)-Now.Bar(I));
            Rect(132+240*Shown,Y+14,240*Extra*RivWay::Smooth(G.SelectionAge/.26),5,Mint);
        }
        for(int J=0;J<5;++J)
        {
            const Color Tone=J<Setup.levels[I] ? Accent : Fade(White,.33f);
            Soft(386+11*J,Y+13,8,6,1,Tone,Tone);
        }
    }
}
void Dash::GearPanel()
{
    Panel(112,137,365,270,.26);
    Text(RIV_TEXT("ОБЛАДНАННЯ"),134,163,22);
    Text(RIV_TEXT("W / S   змінити слот"),457,163,15,Muted,1);
    const auto& Set=P.Current();
    for(int I=0;I<2;++I)
    {
        const int Item=int(Set.slots[I]);
        const int Y=185+57*I;
        Selection(114,Y,357,52,I==G.Slot);
        Badge(Wave+Item,144,Y+26,15);
        Text(Gadgets[Item],176,Y+26,21,White,0,184);
        Text(FString::Printf(TEXT("%s   /   %d"),*G.KeyLabel(I ? EKeys::X : EKeys::Q),Set.tech[Item]),446,Y+26,18,White,1,96);
    }
    Line(134,305,453,305,Chrome);
    Text(Gadgets[G.Choice],134,330,21,Accent);
    const int Tier=FMath::Min(RivWay::PursuitLimit,Set.tech[G.Choice]+1);
    Text(G.Choice==0 ? RivText::Format(TEXT("Шкода до %d"),RivWay::Car::WaveDamage(Tier)) :
         RivText::Format(TEXT("Макс. швидкість −%d%% на 10 с"),RivWay::Car::SpikeLoss(Tier)),134,356,18,White,0,318);
    Text(RivText::Format(TEXT("Рівень  %d / %d"),Set.tech[G.Choice],RivWay::PursuitLimit),134,383,17,Muted);
    if(G.Price()) Text(Money(G.Price()),454,383,17,Gold,1);
}
void Dash::ModPanel()
{
    Panel(112,137,310,263,.26);
    Text(RIV_TEXT("СТИЛЬ АВТО"),130,164,22);
    Text(RIV_TEXT("W / S   розділ"),397,164,15,Muted,1);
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
    if(P.police) Text(RIV_TEXT("Патрульне оформлення закріплено за службою"),112,426,16,White);
}
void Dash::Cards()
{
    const bool VehicleList=G.Page==Page::Cars, TechList=G.Page==Page::Equipment;
    const bool Upgrade=G.Page==Page::Performance;
    const int Count=VehicleList ? RivWay::GarageSize(P.police) : TechList ? 2 : Upgrade ? RivWay::StatCount :
        G.Row==0 ? RivWay::PaintCount : G.Row==1 ? 6 : G.Row==2 ? 4 : 1;
    constexpr uint32 Rims[]={0x56606d,0x242932,0xb7bec9,0xb98446,0xe7ebed,0xba2421};
    const double Ready=RivWay::Smooth((G.SelectionAge-.135)/.155);
    const double Rise=RivWay::Smooth(G.PageAge/.255);
    for(int I=-2;I<=6;++I)
    {
        if(Count==1 && I!=2) continue;
        const double Offset=I-2+G.Slide;
        const double Opacity=(1-RivWay::Smooth((std::abs(Offset)-2.)/.87))*Rise;
        if(Opacity<=.002) continue;
        const int Card=(VehicleList ? RivWay::GarageIndex(P.police,G.Choice) : TechList ? int(G.Choice!=0) : G.Choice)+I-2;
        if((VehicleList || TechList) && (Card<0 || Card>=Count)) continue;
        const int Id=VehicleList ? RivWay::GarageCar(P.police,Card) : TechList ? Card*int(RivWay::Gadget::Spikes) : (Card+Count*3)%Count;
        const double X=116+213*(I+G.Slide);
        const bool Selected=I==2;
        const double Active=Selected ? Ready : 0;
        if(I>=0 && I<=4) Hot(I,X,493,195,96);
        const float A=float(Opacity);
        const Color Tint=Fade(White,A*float(.56+.44*Active));
        const double Top=493-3*Active,High=96+6*Active;
        Soft(X,Top,194,High,2.7,Fade(Color::Black,.23f*A),Fade(Color::Black,.38f*A),true);
        if(Active>.001)
        {
            const float Intensity=float(Active*A);
            const double H1=High*Active;
            Soft(X,541-H1*.5,194,H1,2.5,Fade(White,.41f*Intensity),Fade(White,.24f*Intensity),true);
        }
        const double Bright=I==G.Cursor ? 1. : .37+.63*Active;
        Round(X,Top,194,High,2.5,Fade(White,float(Bright*A)),1+Active*.86);
        if(VehicleList)
        {
            if(auto* Thumb=G.Visuals->Thumbnail(Id))
            {
                const float Light=float(.49+Active*.51);
                H.DrawTexture(Thumb,L+X*K,T+494.5*K,194*K,93.12*K,0,0,1,1,Color(Light,Light,Light,A));
            }
            if(!P.cars[Id].owned) Badge(Lock,X+16,509,8.4,Fade(White,A*.78f));
            if(Id==P.selected) Badge(Check,X+176,510,10,Fade(Mint,A));
        }
        else if(TechList || Upgrade)
        {
            const int Level=TechList ? P.Current().tech[Id] : P.Current().levels[Id];
            const int Max=TechList ? RivWay::PursuitLimit : RivWay::MaxLevel;
            if(TechList)
            {
                Arc(X+97,537,34,153,324,Fade(Tint,A*.36f),1.25);
                Arc(X+97,537,34,333,503,Fade(Tint,A*.36f),1.25);
                Badge(Wave+Id,X+97,537,27,Tint);
            }
            else Graphic(BadgeCount+Id,X+97,536,166,68.5,Tint);
            for(int J=0;J<Max;++J)
            {
                const auto LevelTint=J<Level ? Fade(Accent,A) : Fade(White,.21f*A);
                Soft(X+97-Max*7+J*14,577,11,3,1,LevelTint,LevelTint);
            }
            if(TechList && !Level) Badge(Lock,X+18,511,9,Fade(Gold,A));
        }
        else if(G.Row==0)
        {
            const auto Code=RivWay::Paints[Id];
            const auto Col=Color::FromSRGBColor(FColor(Code>>16,(Code>>8)&255,Code&255));
            Soft(X+13,506,169,70,4,Fade(Col*1.29f,A),Fade(Col*.54f,A),true);
            Glow(X+85,522,80,12,Fade(White,.18f*A));
            Line(X+14,518,X+180,518,Fade(White,.32f*A),1.5);
        }
        else if(G.Row==1)
        {
            const auto Code=Rims[Id];
            const auto Col=Color::FromSRGBColor(FColor(Code>>16,(Code>>8)&255,Code&255));
            const Vec Hub(X+97,540);
            Dot(Hub.X,Hub.Y,44,Fade(Ink,A));
            Arc(Hub.X,Hub.Y,36,0,360,Fade(White,.7f*A),2);
            Badge(Rim,Hub.X,Hub.Y,40,Fade(Col,A),Id%2 ? 18 : 0);
            Dot(Hub.X,Hub.Y,4,Fade(White,.8f*A));
        }
        else if(G.Row==2)
        {
            Badge(Auto,X+97,541,40,Tint);
            if(Id) for(int J:{-1,1}) Rect(X+92+9*J,503,8,76,Fade(Id==1 ? White : Id==2 ? Ink : Red,A));
        }
        else
        {
            Soft(X+23,519,148,44,4,White,Fade(White,.86f),true);
            Text(G.bPlate ? G.Plate+TEXT("_") : FString(ANSI_TO_TCHAR(P.Current().plate.data())),X+97,541,30,Ink,.5,125,true);
        }
    }
    const float LabelFade=float(Ready*Rise);
    if(LabelFade<.01f) return;
    const double Y=602+10*(1-Ready);
    Soft(515,Y,250,53,2,Fade(Color::Black,.41f*LabelFade),Fade(Color::Black,.3f*LabelFade),true);
    const Vec Edge[]={{630,Y},{640,Y-9},{650,Y},{764,Y},{765,Y+1},{765,Y+52},{764,Y+53},
                      {516,Y+53},{515,Y+52},{515,Y+1},{516,Y},{630,Y}};
    Stroke(MakeArrayView(Edge),Fade(White,.76f*LabelFade),1.3);
    FString Title,Action;
    if(VehicleList)
    {
        Title=Vehicle(G.Choice);
        Text(FString::Printf(TEXT("%02d  /  %02d"),RivWay::GarageIndex(P.police,G.Choice)+1,
            RivWay::GarageSize(P.police)),640,473,16,Fade(White,LabelFade*.84f),.5);
        Action=G.Price() ? Money(G.Price()) : G.Choice==P.selected ? RIV_TEXT("Вибрано") : RIV_TEXT("У гаражі");
    }
    else if(Upgrade || TechList)
    {
        const int Level=Upgrade ? P.Current().levels[G.Choice] : P.Current().tech[G.Choice];
        Title=FString::Printf(TEXT("%s    %d / %d"),Upgrade ? Stats[G.Choice] : Gadgets[G.Choice],
                         Level,Upgrade ? RivWay::MaxLevel : RivWay::PursuitLimit);
        Action=G.Price() ? Money(G.Price()) : RIV_TEXT("Максимум");
    }
    else
    {
        Title=Cosmetics[G.Row];
        Action=G.Row==0 ? FString(PaintNames[G.Choice]) : G.Row==1 ? FString(RimNames[G.Choice]) :
            G.Row==2 ? FString(StripeNames[G.Choice]) : G.bPlate ? RIV_TEXT("A–Z   0–9   Del   до 7 знаків") : RIV_TEXT("Ввести номер");
    }
    Text(Title,640,Y+16,17,Fade(White,LabelFade),.5,235);
    Text(Action,640,Y+37,17,Fade(Gold,LabelFade),.5,236);
}
void Dash::Workshop()
{
    const bool Cars=G.Page==Page::Cars;
    const bool Gear=G.Page==Page::Equipment;
    const bool StylePage=G.Page==Page::Personalise;
    ChromeFrame(FString(P.police ? RIV_TEXT("ШТАБ") : RIV_TEXT("ГАРАЖ"))+TEXT("  /  ")+
        (Cars ? RIV_TEXT("ВИБІР АВТО") : Gear ? RIV_TEXT("ТЕХНІКА ПОГОНІ") : StylePage ? RIV_TEXT("ПЕРСОНАЛІЗАЦІЯ") : RIV_TEXT("ПОЛІПШЕННЯ")));
    if(Gear) GearPanel(); else if(StylePage) ModPanel(); else StatsPanel();
    Cards();
    Button(TEXT("A  D"),RIV_TEXT("Вибір"),120,640);
    if(Gear && P.Current().tech[G.Choice]) Button(TEXT("R"),RIV_TEXT("Встановити"),260,640);
    Button(TEXT("Enter"),Gear ? (G.Price() ? (P.Current().tech[G.Choice] ? RIV_TEXT("Поліпшити") : RIV_TEXT("Купити")) : RIV_TEXT("Встановити")) : StylePage ? RIV_TEXT("Застосувати") : Cars && G.Price() ? RIV_TEXT("Купити") : RIV_TEXT("Вибрати"),945,640);
    Button(TEXT("Esc"),RIV_TEXT("Назад"),1164,640,true);
}

void Dash::Records()
{
    ChromeFrame(RIV_TEXT("ОГЛЯД КАР’ЄРИ"));
    Rect(110,143,355,441,Glass); Box(110,143,355,441);
    Text(P.police ? RIV_TEXT("ПОЛІЦІЯ") : RIV_TEXT("ГОНЩИК"),135,175,24,Accent);
    Text(RivText::Format(TEXT("Ранг   %d"),D.Rank(P.police)),437,175,20,White,1);
    const TCHAR* Keys[]={RIV_TEXT("Кар’єрні SP"),RIV_TEXT("Медалі"),RIV_TEXT("Перемоги"),RIV_TEXT("Затримання"),
        RIV_TEXT("Втечі"),RIV_TEXT("Рекорд швидкості"),RIV_TEXT("Зона швидкості"),RIV_TEXT("Авто в гаражі")};
    int Owned=0;
    for(const auto& Item:P.cars) if(Item.owned) ++Owned;
    const int Values[]={D.points,D.medals,D.wins,D.busts,D.escapes,D.bestSpeed,D.bestZone,Owned};
    for(int I=0;I<8;++I)
    {
        double Y=237+40*I;
        Text(Keys[I],135,Y,19,Muted);
        Text(FString::FromInt(Values[I])+(I==5 || I==6 ? RIV_TEXT(" км/год") : I==7 ? TEXT(" / 10") : TEXT("")),437,Y,19,White,1);
    }
    Bar(135,204,301,D.Rank(P.police)/double(RivWay::Speedlist::Chapters),Accent);
    Rect(490,143,674,441,Glass); Box(490,143,674,441);
    Text(RIV_TEXT("ПОДІЯ"),517,175,18,Muted);
    Text(RIV_TEXT("МЕДАЛЬ"),937,175,18,Muted,1);
    Text(RIV_TEXT("ЧАС"),1139,175,18,Muted,1);
    int Row=0;
    for(int I=1;I<RivWay::EventCount;++I)
    {
        const auto& E=RivWay::Events[I];
        if(!E.Available(P.police) || E.kind==RivWay::Event::Cruise) continue;
        if(Row++/RivWay::RecordsPerPage!=G.Row) continue;
        const double Y=216+41*((Row-1)%RivWay::RecordsPerPage);
        Line(515,Y-19,1137,Y-19,Fade(Chrome,.28f));
        Text(Events[I],517,Y,17,D.contract==I ? Accent : White,0,293);
        Text(D.stars[I] ? Medals[D.stars[I]] : TEXT("—"),937,Y,17,Medal(D.stars[I]),1);
        Text(D.bestMs[I] ? Time(D.bestMs[I]*.001)+(D.PreviousTime(I) ? TEXT("*") : TEXT("")) : TEXT("—"),1139,Y,18,White,1);
    }
    Text(FString::Printf(TEXT("◀    %d   /   %d    ▶"),G.Row+1,RivWay::RecordPages(P.police)),835,559,16,White,.5);
    Button(TEXT("Esc"),RIV_TEXT("Назад"),123,640);
    Button(TEXT("A   D"),RIV_TEXT("Сторінка"),284,640);
    Button(TEXT("Enter"),RIV_TEXT("Карта"),1160,640,true);
}

void Dash::Pause()
{
    Fill(Fade(Ink,.58f));
    ChromeFrame(Player.Lobby && Player.Lobby->Active() ? RIV_TEXT("ОНЛАЙН   /   ГРА ТРИВАЄ") : RIV_TEXT("ПАУЗА"));
    const TCHAR* Items[]={RIV_TEXT("Продовжити"),RIV_TEXT("Карта"),G.Solo ? RIV_TEXT("Покинути лобі") : RIV_TEXT("Повернутися в гараж"),
        (G.Solo || S.phase==RivWay::Phase::Drive) ? (P.police ? RIV_TEXT("GPS до штабу") : RIV_TEXT("GPS до сховища")) : RIV_TEXT("Завершити заїзд"),RIV_TEXT("Онлайн"),RIV_TEXT("Керування"),RIV_TEXT("Налаштування"),RIV_TEXT("Вийти з гри")};
    for(int I=0;I<8;++I)
    {
        const double Y=145+54*I;
        Hot(I,113,Y,383,48);
        Selection(113,Y,425,48,G.PauseRow==I,G.Cursor==I);
        Text(RivText::Upper(Items[I]),143,Y+24,23,G.PauseRow==I ? White : Muted);
    }
    Panel(836,152,327,92);
    Text(LocationName(S.event,P.police),1147,178,21,White,1,297);
    Text(Kinds[int(S.Kind())],1147,215,18,Accent,1,274);
    Objectives(871,269,292);
    Text(Money(S.unbanked),1147,497,23,Gold,1);
    Button(TEXT("Esc"),RIV_TEXT("На дорогу"),123,640);
    Button(TEXT("Enter"),RIV_TEXT("Вибрати"),1162,640,true);
}
void Dash::Controls()
{
    Fill(Fade(Ink,.63f));
    ChromeFrame(G.Page==Page::Help ? RIV_TEXT("КЕРУВАННЯ") : RIV_TEXT("ПРИЗНАЧЕННЯ КЛАВІШ"));
    const TCHAR* Pad[]={TEXT("RT"),TEXT("LT"),TEXT("LS ←"),TEXT("LS →"),TEXT("X"),TEXT("A"),
        TEXT("D ↓"),TEXT("RS"),TEXT("VIEW"),TEXT("D ↑"),TEXT("D ←"),TEXT("D →"),
        TEXT("RT"),TEXT("LT"),TEXT("LS ←"),TEXT("LS →"),TEXT("LB"),TEXT("RB")};
    static_assert(UE_ARRAY_COUNT(Pad)==UE_ARRAY_COUNT(RivKeys::Actions));
    for(int I=0;I<G.Bindings.Num();++I)
    {
        const double X=117+532*(I/9),Y=132+42*(I%9);
        const bool Focus=G.Row==I;
        if(!G.bListening) Hot(I,X,Y,509,41);
        Rect(X,Y,509,41,Glass);
        Selection(X,Y,509,41,Focus,G.Cursor==I);
        const auto& Key=G.Bindings[I];
        const FString Name=Key.IsValid() ? Key.GetDisplayName().ToString() : FString(TEXT("—"));
        Text(Focus && G.bListening ? TEXT("…") : Name,X+64,Y+20,19,Focus ? Gold : Accent,.5,118);
        Text(RivText::Tr(RivKeys::Actions[I].Name),X+132,Y+20,18,White,0,297);
        Text(G.bPad ? Pad[I] : I>=12 && I<16 ? RIV_TEXT("Додаткова") : TEXT(""),X+496,Y+20,15,Muted,1,78);
    }
    Text(G.bListening ? RIV_TEXT("Натисніть нову клавішу") : RIV_TEXT("Виберіть дію та натисніть Enter"),640,531,22,White,.5);
    Text(RIV_TEXT("Вільна камера   /   миша та колесо"),640,562,17,Muted,.5);
    Text(RIV_TEXT("I   Запросити     L   Вийти з лобі     Esc   Меню     F3   FPS"),640,588,17,Muted,.5);
    Button(TEXT("Enter"),RIV_TEXT("Змінити"),1161,640,true);
    Button(TEXT("Esc"),RIV_TEXT("Назад"),120,640);
}

void Dash::Developer()
{
    Fill(Fade(Ink,.68f));
    ChromeFrame(TEXT("F5   /   RIVWAY"));
    const auto Specs=P.Specs();
    Text(FString::Printf(TEXT("%.0f km/h     •     %.0f HP     •     %.2f s  /  0–100"),Specs.top,Specs.armour,Specs.sprint),
        640,143,21,Accent,.5);
    for(int I=0;I<RivWay::RecoveryRow;++I)
    {
        const auto& Item=RivWay::Adjustments[I];
        const double X=115+532*(I/9),Y=168+42*(I%9);
        const bool Active=I==G.Row;
        Hot(I,X,Y,514,39);
        Rect(X,Y,514,39,Glass);
        Selection(X,Y,514,39,Active,G.Cursor==I);
        Text(RivText::Tr(Item.label),X+20,Y+20,18,White,0,210);
        const double V=RivWay::balance.*Item.member;
        Bar(X+240,Y+18,135,(V-Item.min)/(Item.max-Item.min),Active ? Gold : Mint,4);
        Text(FString::Printf(TEXT("‹   %.2f   ›"),V),X+445,Y+20,19,Active ? Gold : White,.5);
    }
    if(G.bDiagnostics)
    {
        Hot(RivWay::RecoveryRow,400,552,480,43);
        Selection(400,552,480,43,G.Row==RivWay::RecoveryRow,G.Cursor==RivWay::RecoveryRow);
        Text(RIV_TEXT("Enter   /   Повернути авто на дорогу"),640,574,20,Gold,.5);
    }
    Text(RIV_TEXT("↑ ↓   Вибір      ← →   Змінити      Backspace   Скинути      F5   Закрити"),640,638,18,White,.5);
}

void Dash::Settings()
{
    namespace Quality=RivWay::Graphics;
    if(!G.InGarage()) Fill(Fade(Ink,.29f));
    const bool Advanced=G.bGraphicsPage;
    const auto& Gpu=G.Display.gpu;
    const auto Image=G.Picture();
    const int Mode=G.GraphicsMode();
    if(G.bRadioPage)
    {
        namespace Radio=RivWay::Radio;
        ChromeFrame(RIV_TEXT("МУЗИКА"));
        Shade(132,131,1008,462,.39,58);
        auto Heading=[&](double X,double Y,const TCHAR* Label,int Icon)
        {
            Badge(Icon,X+15,Y,12,White);
            Text(Label,X+38,Y,19,White,0,332);
            Gradient(X,Y+19,386,1,Fade(White,.62f),Fade(White,.09f));
        };
        Heading(202,174,RIV_TEXT("НАЛАШТУВАННЯ"),Cog);
        Heading(202,306,RIV_TEXT("ПОГОНЯ"),Signal);
        Heading(659,174,RIV_TEXT("ВІЛЬНА ЇЗДА"),Auto);
        const auto& List=G.Music;
        const auto Toggle=[](bool V){return V ? RIV_TEXT("Увімкнено") : RIV_TEXT("Вимкнено");};
        for(int I=0;I<FRivGame::RadioRows;++I)
        {
            const int Track=I-2;
            const bool Song=I>=2,Chase=Track>=Radio::Roam,Normal=Song && !Chase;
            const int J=Normal ? Track : Chase ? Track-Radio::Roam : I;
            const bool Active=G.Row==I;
            const bool Play=Song && G.PlayingTrack==Track;
            const bool Enabled=Song ? List.Has(Track) : List.enabled;
            const double Ease=RivWay::Smooth((G.PageAge-.023*J)/.183);
            const double Y=(Chase ? 331. : 199.)+J*34.;
            const double X=(Normal ? 653. : 196.)-14.*(1.-Ease);
            const auto Light=Fade(White,float(Ease*(Active ? 1. : Enabled ? .83 : .52)));
            Hot(I,X,Y,410,33);
            Selection(X,Y,410,33,Active,G.Cursor==I);
            if(Play) Badge(Speaker,X+22,Y+16,10,Light);
            else if(Song) Text(FString::Printf(TEXT("%02d"),J+1),X+22,Y+16,16,Light,.5);
            else Badge(I ? Tune : Speaker,X+22,Y+16,11,Light);
            const FString Caption=Song ? FString(UTF8_TO_TCHAR(Radio::Titles[Track])) :
                FString(I ? RIV_TEXT("Гучність музики") : RIV_TEXT("Музика"));
            Text(Caption,X+44,Y+16,Active ? 22 : 20,Light,0,204);
            const FString Value=I==1 ? FString::Printf(TEXT("%d%%"),List.level*10) : FString(Toggle(Enabled));
            Text(Value,X+326,Y+16,18,Light,.5,114);
            if(I==1) for(const int Side:{-1,1}) Badge(Chevron,X+326+Side*66,Y+16,9,Light,Side*90);
            Gradient(X+7,Y+33,385,1,Fade(Light,.21f),Fade(Light,0));
        }
        Heading(202,464,RIV_TEXT("ЗАРАЗ ГРАЄ"),Speaker);
        const FString Title=G.PlayingTrack>=0 && G.PlayingTrack<Radio::Count ?
            FString(UTF8_TO_TCHAR(Radio::Titles[G.PlayingTrack])) : FString(Toggle(false));
        Text(Title,218,512,26,White,0,363);
        Text(RIV_TEXT("Виберіть увімкнений трек для прослуховування"),208,561,16,Muted,0,475);
        Text(RIV_TEXT("Зміни зберігаються автоматично"),1046,561,16,Muted,1,350);
        Button(TEXT("Esc"),RIV_TEXT("Назад"),121,640);
        Button(TEXT("W  S"),RIV_TEXT("Вибір"),282,640);
        Button(TEXT("A  D"),RIV_TEXT("Змінити"),456,640);
        Button(TEXT("Enter"),G.Row==1 ? RIV_TEXT("Змінити") : RIV_TEXT("Перемкнути"),1161,640,true);
        return;
    }
    ChromeFrame(Advanced ? RIV_TEXT("ГРАФІКА") : RIV_TEXT("НАЛАШТУВАННЯ"));
    const auto& Prefs=P.settings;
    const TCHAR* General[]={RIV_TEXT("Мова інтерфейсу"),RIV_TEXT("Спідометр"),RIV_TEXT("Глітч у меню"),
        RIV_TEXT("Лічильник FPS"),RIV_TEXT("Камера"),RIV_TEXT("Гучність ефектів"),RIV_TEXT("Графіка"),
        RIV_TEXT("Оптимізація графіки"),RIV_TEXT("Тонування скла"),RIV_TEXT("Призначення клавіш"),RIV_TEXT("Сила тряски камери"),RIV_TEXT("Музика"),RIV_TEXT("Місць у лобі"),RIV_TEXT("Античіт лобі")};
    const TCHAR* Rendering[]={RIV_TEXT("Деталізація світу"),RIV_TEXT("Якість тіней"),RIV_TEXT("Фільтрація текстур"),
        RIV_TEXT("Якість відбиттів на воді"),RIV_TEXT("Масштаб рендерингу"),RIV_TEXT("Згладжування"),
        TEXT("NVIDIA Reflex"),TEXT("DLSS Frame Generation"),RIV_TEXT("Різкість зображення"),
        RIV_TEXT("Розмиття руху"),RIV_TEXT("Кольорокорекція"),RIV_TEXT("Час доби"),RIV_TEXT("Погода")};
    const TCHAR* Looks[]={RIV_TEXT("Вимкнено"),RIV_TEXT("Природна"),RIV_TEXT("Кінематографічна")};
    static_assert(UE_ARRAY_COUNT(Looks)==RivWay::DriveLight::Looks);
    const TCHAR* Periods[]={RIV_TEXT("Автоматично"),RIV_TEXT("Ранок"),RIV_TEXT("День"),RIV_TEXT("Захід сонця"),RIV_TEXT("Ніч")};
    const TCHAR* Forecasts[]={RIV_TEXT("Автоматично"),RIV_TEXT("Ясно"),RIV_TEXT("Вітер"),RIV_TEXT("Дощ"),
        RIV_TEXT("Мряка"),RIV_TEXT("Гроза"),RIV_TEXT("Піщана буря")};
    static_assert(UE_ARRAY_COUNT(Periods)==RivWay::Weather::PeriodCount &&
                  UE_ARRAY_COUNT(Forecasts)==RivWay::Weather::ForecastCount);
    const TCHAR* Languages[]={RIV_TEXT("Українська"),TEXT("English"),RIV_TEXT("Русский")};
    const auto Toggle=[](bool Value) { return Value ? RIV_TEXT("Увімкнено") : RIV_TEXT("Вимкнено"); };
    const TCHAR* Presets[]={RIV_TEXT("Низька"),RIV_TEXT("Середня"),RIV_TEXT("Висока"),RIV_TEXT("Ультра"),RIV_TEXT("Власна")};
    const TCHAR* Details[]={RIV_TEXT("Стандартна дальність деталізації"),RIV_TEXT("Дальність деталізації  ×2"),
        RIV_TEXT("Дальність деталізації  ×4"),RIV_TEXT("Повна деталізація без обмеження відстані"),RIV_TEXT("Власні параметри цього ПК")};
    const TCHAR* Reflections[]={RIV_TEXT("Вимкнено"),RIV_TEXT("Середня"),RIV_TEXT("Висока")};
    const TCHAR* Smoothing[]={TEXT("TAA"),TEXT("TSR"),TEXT("DLSS Quality")};
    const TCHAR* Latency[]={RIV_TEXT("Вимкнено"),RIV_TEXT("Увімкнено"),RIV_TEXT("Увімкнено + Boost")};
    const TCHAR* Unavailable=RIV_TEXT("Недоступно");
    const TCHAR* Explanations[]={Details[Image.distance],RIV_TEXT("Дальність і чіткість тіней"),
        RIV_TEXT("Чіткість текстур під кутом"),RIV_TEXT("Деталізація й частота оновлення"),
        Image.Adaptive(Gpu) ? RIV_TEXT("Змінний масштаб сцени · Інтерфейс 100%") :
                              RIV_TEXT("Інтерфейс завжди у повній роздільності"),
        Gpu.dlss ? RIV_TEXT("DLSS доступний") : RIV_TEXT("DLSS потребує сумісного плагіна й GPU"),
        Gpu.reflex ? RIV_TEXT("Зменшення затримки керування") : RIV_TEXT("Reflex недоступний на цьому ПК"),
        Gpu.frames ? RIV_TEXT("Використовує NVIDIA Reflex") : RIV_TEXT("Потрібні сумісний GPU і Streamline"),
        RIV_TEXT("Чіткість сцени без зміни інтерфейсу"),RIV_TEXT("Залежить від швидкості авто"),
        RIV_TEXT("Відтінки світла й тіней у світі"),RIV_TEXT("Повний цикл за 24 хвилини їзди"),RIV_TEXT("У пустелі завжди сухо")};
    const TCHAR* Views[]={RIV_TEXT("За авто"),RIV_TEXT("Зверху"),RIV_TEXT("Вільна камера"),RIV_TEXT("Із салону")};
    const TCHAR* Policies[]={RIV_TEXT("Вимкнено"),RIV_TEXT("Поблажливий"),RIV_TEXT("Звичайний"),RIV_TEXT("Суворий")};
    const bool Joined=Player.Lobby && Player.Lobby->Visiting();
    const FString Values[]={Languages[Prefs.language],Prefs.miles ? TEXT("mph") : RIV_TEXT("км/год"),
        Toggle(Prefs.glitch),Toggle(Player.bShowFPS),Views[G.CameraMode],
        FString::Printf(TEXT("%d%%"),Prefs.effects*10),Presets[Mode],Toggle(G.bOptimizeRendering),
        FString::Printf(TEXT("%d%%"),Prefs.tint),RIV_TEXT("Відкрити"),FString::Printf(TEXT("%d%%"),G.ShakeStrength),
        RIV_TEXT("Відкрити"),FString::FromInt(Joined ? Player.Lobby->Capacity() : G.LobbyLimit),Policies[Joined ? Player.Lobby->Checks() : G.DriveChecks]};
    const FString Numbers[]={Presets[Image.distance],Presets[Image.shadows],
        FString::Printf(TEXT("×%d"),Quality::FilterSamples[Image.filter]),Reflections[Image.water],
        Image.Adaptive(Gpu) ? FString(RIV_TEXT("Авто · 60 FPS")) : FString::Printf(TEXT("%.0f%%"),Image.Percent(Gpu)),
        Smoothing[Image.aa],
        Gpu.reflex ? Latency[Image.reflex] : Unavailable,Gpu.frames ? Toggle(Image.frames!=0) : Unavailable,
        FString::Printf(TEXT("%d%%"),G.SceneSharpness*10),
        G.MotionStrength ? FString::Printf(TEXT("%d%%"),G.MotionStrength*10) : FString(Toggle(false)),
        Looks[G.ColourLook],Periods[G.Atmosphere.period],Forecasts[G.Atmosphere.forecast]};
    constexpr int Icons[]={Person,Speed,Signal,Grid,Auto,Speaker,DisplayIcon,Tune,Auto,ControlsIcon,Tune,Speaker,Network,Law};
    constexpr int VideoIcons[]={DisplayIcon,SunShadow,TexelGrid,ReflectIcon,ScaleFrame,SampleIcon,LatencyIcon,FramesIcon,Tune,Speed,Tune,SunShadow,Signal};
    static_assert(UE_ARRAY_COUNT(Presets)==Quality::ProfileCount && UE_ARRAY_COUNT(Details)==Quality::ProfileCount);
    static_assert(UE_ARRAY_COUNT(General)==FRivGame::OptionCount && UE_ARRAY_COUNT(Values)==FRivGame::OptionCount &&
                  UE_ARRAY_COUNT(Icons)==FRivGame::OptionCount && UE_ARRAY_COUNT(Rendering)==FRivGame::PictureRows && UE_ARRAY_COUNT(Numbers)==FRivGame::PictureRows &&
                  UE_ARRAY_COUNT(VideoIcons)==FRivGame::PictureRows && UE_ARRAY_COUNT(Explanations)==FRivGame::PictureRows);
    Shade(132,131,1008,462,.36,58);
    Badge(Cog,234,178,15,White,G.PageAge*12);
    Text(Advanced ? RIV_TEXT("ПАРАМЕТРИ ГРАФІКИ") : RIV_TEXT("ГРАФІКА, ІНТЕРФЕЙС І ЗВУК"),262,178,20,White);
    if(Advanced) Text(Presets[Mode],1041,178,20,White,1,245);
    Line(209,200,1055,200,Fade(White,.4f));
    const int Rows=Advanced ? FRivGame::PictureRows : FRivGame::OptionCount;
    const auto Editable=[&](int Index){ return !Advanced || Index>=FRivGame::SharpRow || Image.Enabled(Index,Gpu); };
    for(int I=0;I<Rows;++I)
    {
        const bool Active=I==G.Row;
        const bool Adjustable=Editable(I) && (Advanced || !Joined || I<FRivGame::LobbyRow);
        const double Ease=RivWay::Smooth((G.PageAge-.038*I)/.203);
        const double Pitch=Advanced ? 26. : 24.;
        const double Y=205+Pitch*I,X=205-32*(1-Ease);
        const double Mid=Y+.5*Pitch;
        Hot(I,X,Y,864,Pitch-1);
        Selection(X,Y,855,Pitch-1,Active,G.Cursor==I);
        const Color Light=Fade(White,float(Ease*(Active ? 1 : Adjustable ? .72 : .48)));
        Badge(Advanced ? VideoIcons[I] : Icons[I],X+29,Mid,12.5,Light);
        Text(Advanced ? Rendering[I] : General[I],X+61,Mid,Active ? 24 : 21,Light,0,416);
        Text(Advanced ? Numbers[I] : Values[I],X+611,Mid,22,Light,.5,226);
        if(Adjustable) for(int Side:{-1,1})
        {
            const double Centre=X+611+Side*(143+3*Active*std::sin(G.Clock*5.7));
            Badge(Chevron,Centre,Mid,10,Light,Side<0 ? -90 : 90);
        }
        if(I+1<Rows) Gradient(X+17,Y+Pitch-1,807,1,Fade(White,.25f),Fade(White,0));
    }
    const bool Open=!Advanced && (G.Row==6 || G.Row==9 || G.Row==FRivGame::MusicRow);
    Text(Open ? RIV_TEXT("Натисніть для детальних налаштувань") :
        RIV_TEXT("Зміни зберігаються автоматично"),228,563,17,Muted,0,360);
    const TCHAR* Hint=Advanced ? Explanations[G.Row] :
        G.Row==FRivGame::CheckRow ? RIV_TEXT("Перевірка руху, ударів і дій гравців") :
        G.Row==FRivGame::LobbyRow ? RIV_TEXT("Від 2 до 100 гравців") :
        G.Row==FRivGame::MusicRow ? RIV_TEXT("Гучність і вибір треків") : G.Row==7 ? (G.bRTX ?
        RIV_TEXT("RTX  ·  Геометрія, тіні та відбиття") : RIV_TEXT("Геометрія, тіні та відбиття")) : Details[Mode];
    Text(Hint,1041,563,17,Advanced || G.Row>=6 ? White : Muted,1,435);
    Button(TEXT("Esc"),RIV_TEXT("Назад"),121,640);
    Button(TEXT("W  S"),RIV_TEXT("Вибір"),282,640);
    Button(TEXT("A  D"),RIV_TEXT("Змінити"),456,640);
    if(Editable(G.Row))
        Button(TEXT("Enter"),Open ? RIV_TEXT("Налаштувати") : RIV_TEXT("Далі"),1161,640,true);
}

void Dash::Friends()
{
    if(!G.InGarage()) Fill(Fade(Ink,.32f));
    ChromeFrame(RIV_TEXT("ОНЛАЙН   /   STEAM"));
    const auto& Lobby=Player.Lobby;
    const bool Connected=!G.bDemo && Lobby && Lobby->Online();
    const bool Open=Connected && Lobby->FriendsOnly();
    const bool Host=Connected && Lobby->Hosting();
    const bool Visiting=Connected && Lobby->Visiting();
    const TCHAR* Options[]={RIV_TEXT("Приєднатися"),Open ? RIV_TEXT("Лише за запрошенням") : RIV_TEXT("Відкрити лобі для друзів"),
        RIV_TEXT("Запросити друга"),RIV_TEXT("Оновити список"),RIV_TEXT("Покинути лобі")};
    constexpr int Icons[]={Network,House,Person,WayTurn,Exit};
    Shade(76,143,508,422,.34,52);
    Text(G.SteamId.IsEmpty() ? FString(RivText::Tr(*G.Driver)) : G.Driver,141,182,26,White,0,342);
    Badge(Person,115,182,16,White);
    Text(G.SteamId.IsEmpty() ? RIV_TEXT("Гра без підключення") : FString(TEXT("SteamID   "))+G.SteamId,141,213,17,Muted);
    for(int I=0;I<5;++I)
    {
        const bool Active=!G.bBrowse && G.Row==I;
        const double Y=243+52*I;
        const double A=RivWay::Smooth((G.PageAge-I*.04)/.18),X=105-23*(1-A);
        Hot(I,X,Y,437,46);
        Selection(X,Y,450,46,Active,G.Cursor==I);
        const auto Light=Fade(White,float(A*(Active ? 1. : G.Cursor==I ? .89 : .66)));
        Badge(Icons[I],X+28,Y+23,13,Light);
        Text(RivText::Upper(Options[I]),X+54,Y+23,Active ? 23 : 20,Light,0,330);
        if(I==2 || I==4) Keycap(I==2 ? TEXT("I") : TEXT("L"),X+398,Y+23,23);
    }
    Text(Connected ? G.LobbyStatus : RIV_TEXT("Steam поза мережею"),118,539,17,Connected ? Mint : Muted,0,441);
    Panel(623,151,540,402,.27);
    Text(G.bBrowse ? RIV_TEXT("ВИБЕРІТЬ ДРУГА") : Host || Visiting ? RIV_TEXT("ВАШЕ ЛОБІ") : RIV_TEXT("ДРУЗІ В RIVWAY"),
        652,185,22,White,0,367);
    if(Host || Visiting)
    {
        Text(FString::Printf(TEXT("%d  /  %d"),Lobby->Members(),Lobby->Capacity()),1136,185,20,White,1);
        TArray<FString> Members;
        TArray<bool> Accepted;
        Lobby->Roster(Members,Accepted);
        const int Pages=FMath::Max(1,(Members.Num()+9)/10), Index=int(G.PageAge/4.)%Pages;
        Text(G.SteamId.IsEmpty() ? FString(RivText::Tr(*G.Driver)) : G.Driver,657,236,21,White,0,394);
        Badge(Person,1120,236,12,Mint);
        if(!Members.Num()) Text(RIV_TEXT("Очікуємо на друга…"),657,305,21,Muted,0,395);
        for(int I=0;I<10 && Index*10+I<Members.Num();++I)
        {
            const int N=Index*10+I;
            const double X=657+(I/5)*240,Y=269+(I%5)*28;
            Text(Members[N],X,Y,18,Accepted[N] ? Mint : White,0,205);
            if(Accepted[N]) Badge(Person,X+218,Y,8,Mint);
        }
        if(Pages>1) Text(FString::Printf(TEXT("%d / %d"),Index+1,Pages),1136,410,16,Muted,1);
        Text(Visiting ? RIV_TEXT("Ви гість") : Open ? RIV_TEXT("Для друзів") : RIV_TEXT("Лише за запрошенням"),657,410,18,Mint);
    }
    else if(G.Friends.Num())
    {
        Text(FString::FromInt(G.Friends.Num()),1136,185,20,Mint,1);
        const int Start=FMath::Max(0,G.Choice-3);
        for(int I=Start;I<FMath::Min(Start+4,G.Friends.Num());++I)
        {
            const double Y=225+49*(I-Start);
            Hot(5+I,643,Y,496,44);
            Selection(643,Y,496,44,G.bBrowse && G.Choice==I,G.Cursor==I+5);
            Text(G.Friends[I].Name,663,Y+22,20,White,0,373);
            Text(FString::Printf(TEXT("%d / %d"),G.Friends[I].Seats,G.Friends[I].Limit),1118,Y+22,17,Mint,1);
        }
    }
    else
    {
        Badge(Network,889,286,29,Fade(White,.68f));
        Text(Connected ? RIV_TEXT("Немає відкритих лобі друзів") : RIV_TEXT("Увійдіть у Steam і перезапустіть RivWay"),
            892,347,19,White,.5,456);
    }
    Line(652,210,1135,210,Fade(White,.32f));
    Line(652,437,1135,437,Fade(White,.28f));
    Text(G.Solo ? RIV_TEXT("Після виходу відновиться ваш заїзд.") :
        RIV_TEXT("Відкриття лобі зберігає поточний заїзд."),652,474,18,White,0,487);
    Text(RIV_TEXT("Події й нагороди зараховуються господарю."),652,505,17,Muted,0,487);
    Button(TEXT("Esc"),RIV_TEXT("Назад"),119,640);
    Button(TEXT("Enter"),G.bBrowse ? RIV_TEXT("Приєднатися") : RIV_TEXT("Вибрати"),1161,640,true);
    Text(RivText::Tr(*G.SyncText),122,675,14,Muted,0,740);
}
void Dash::Conflict()
{
    if(!G.Storage || !G.Storage->Disputed()) return;
    Fill(Fade(Ink,.86f));
    Text(RIV_TEXT("ДВІ ВЕРСІЇ ПРОГРЕСУ"),640,116,33,White,.5);
    Text(RIV_TEXT("Виберіть профіль для продовження. Обидві копії залишаться на диску."),640,171,19,Muted,.5);
    for(int I=0;I<2;++I)
    {
        const auto& A=G.Storage->Alternative(I);
        const auto& Profile=A.run.profile;
        const double X=217+433*I;
        Hot(I,X,223,411,300);
        Rect(X,223,411,300,Glass);
        Box(X,223,411,300,G.Choice==I ? White : Chrome,G.Choice==I ? 2 : 1);
        Selection(X,224,401,56,G.Choice==I);
        Text(I ? TEXT("Steam Cloud") : RIV_TEXT("Цей комп’ютер"),X+25,251,24);
        Text(FDateTime(int64(A.stamp)).ToString(TEXT("%d.%m.%Y   %H:%M UTC")),X+25,304,17,Muted);
        Text(Vehicle(Profile.selected),X+25,342,21,White,0,360);
        Text(Money(Profile.bank),X+25,379,20,Gold);
        Text(RivText::Format(TEXT("Медалі   %d   /   Ранг   %d"),Profile.Driver().medals,Profile.Driver().Rank(Profile.police)),
             X+25,416,19);
        Text(A.driving ? LocationName(A.run.event,A.run.profile.police) : A.run.profile.police ? RIV_TEXT("ШТАБ") : RIV_TEXT("Гараж"),X+25,459,18,Accent,0,359);
        if(A.driving) Text(Time(A.run.elapsed),X+25,490,16,White);
    }
    Button(TEXT("A   D"),RIV_TEXT("Обрати"),239,607);
    Button(TEXT("Esc"),RIV_TEXT("Вийти без змін"),501,607);
    Button(TEXT("Enter"),RIV_TEXT("Відновити"),1035,607,true);
}
void Dash::Finish()
{
    const auto& Result=S.result;
    const auto Tone=Result.busted ? Red : Result.medal ? Medal(Result.medal) : White;
    const double Age=G.PageAge;
    if(Result.busted)
    {
        // The live image stays at full scale as two shutters close around it.
        const bool Arrest=S.health>0;
        const double Duration=Arrest ? 5. : 2.4;
        const double Close=RivWay::Smooth(Age/.44),Out=RivWay::Smooth((Age-Duration+.38)/.38);
        const double Half=(C.SizeY/K*.5*(1-Close)+49*Close)*(1-Out);
        const float Reveal=float(RivWay::Smooth((Age-.07)/.33)*(1-Out));
        Fill(Fade(Ink,.30f*Reveal));
        Rect(-L/K,-T/K,C.SizeX/K,360+T/K-Half,Color::Black);
        Rect(-L/K,360+Half,C.SizeX/K,360+T/K-Half,Color::Black);
        const double Shift=(1-Close)*194;
        Shade(383,319,516,82,.65*Reveal,36);
        const bool WreckedInPursuit=S.notice==RivWay::Notice::Wrecked && S.value!=0;
        const auto Caption=Arrest ? RIV_TEXT("ЗАТРИМАНО") :
            WreckedInPursuit ? RIV_TEXT("АВТО РОЗБИТО") : RIV_TEXT("РОЗБИТО");
        Text(Caption,695-Shift,360,48,Fade(White,Reveal),1,320,true,.77);
        Badge(Arrest ? Law : Auto,761+Shift,360,49,Fade(White,Reveal));
        Text(FString(TEXT("– "))+Money(Result.lost),640,597,21,Fade(White,Reveal),.5);
        return;
    }
    const double Enter=RivWay::Smooth(Age/.37);
    const float A=float(Enter);
    const float Reveal=float(RivWay::Smooth((Age-.18)/.38));
    const double Offset=27*(1-Enter);
    const auto Light=Fade(White,A);
    Fill(Fade(Color::Black,.30f*A));
    Glow(640,295,741,291,Fade(Tone,.08f*A));
    Shade(170,176,940,320,.27*A,61);
    Gradient(156,174,484,1.25,Fade(White,0),Fade(White,.65f*A));
    Gradient(640,174,484,1.25,Fade(White,.65f*A),Fade(White,0));
    Badge(Result.busted ? (S.health<=0 ? Auto : Law) : Result.medal ? AwardMedal : Flag,640,152+Offset,41,Fade(Tone,A));
    Text(S.duel.Active() ? Kinds[int(RivWay::Event::Duel)] : Events[S.event],640,216+Offset,24,Light,.5);
    Text(Result.medal ? Medals[Result.medal] : RIV_TEXT("ЗАЇЗД ЗАВЕРШЕНО"),640,280+Offset,59,Fade(Tone,A),.5,935,false,.85);
    Line(640-307*Reveal,331,640+307*Reveal,331,Fade(White,.45f*Reveal));
    Text(Time(Result.seconds),640,372,35,Fade(White,Reveal),.5);
    if(Result.place) Text(RivText::Format(TEXT("%d / %d   МІСЦЕ"),Result.place,S.Entrants()),390,372,21,Fade(White,Reveal),.5);
    if(Result.record) Text(RIV_TEXT("ОСОБИСТИЙ РЕКОРД"),885,372,18,Fade(Mint,Reveal),.5);
    const int Value=FMath::RoundToInt((Result.busted ? Result.lost : Result.payout)*RivWay::Smooth((Age-.26)/.68));
    Text(FString(Result.busted ? TEXT("– ") : TEXT("+ "))+Money(Value),640,439,37,Fade(Result.busted ? Red : Gold,Reveal),.5);
    if(!Result.busted && S.unbanked>0) Text(P.police ? RIV_TEXT("Дістаньтеся штабу, щоб зберегти SP.") : RIV_TEXT("Дістаньтеся сховища, щоб зберегти SP."),640,493,18,Fade(White,Reveal),.5);
    if(Age<.31) return;
    const double Y=590+21*(1-Reveal);
    Shade(293,Y-22,693,44,.25*Reveal,17);
    Button(TEXT("Enter"),RIV_TEXT("Продовжити"),944,Y,true);
}
void Dash::Interference()
{
    const double Gain=G.Distortion();
    if(Gain<.005) return;
    // Short, deterministic groups of displaced horizontal bands. Never strobe
    // the entire screen, and never shift hit boxes or vehicle controls.
    const int Phase=int(std::floor(G.Clock*26.));
    FRandomStream Noise(Phase*173+127);
    const Color Cyan(.18f,.86f,1.f),Rose(1,.1f,.32f);
    for(int I=0;I<13;++I)
    {
        const double Y=I==0 ? 59 : I==1 ? 169+47*G.Home : 43+628*Noise.GetFraction();
        const double X=I==0 ? 127. : I==1 ? 106. : Noise.GetFraction()*1194.;
        const double W=62+Noise.GetFraction()*369;
        const double DX=Gain*Noise.FRandRange(-27,27);
        const double Height=Noise.FRandRange(1.1f,6.f);
        const float A=float(Gain*Noise.FRandRange(.13f,.4f));
        Gradient(X+DX,Y,W,Height,Fade(I%2 ? Cyan : White,A),Fade(White,0));
        Gradient(X+DX*1.27,Y+Height,W*.87,1.4,Fade(I%2 ? Rose : Cyan,A),Fade(White,0));
        Gradient(X-DX*.51,Y-3,W*.48,2.8,Fade(Color::Black,A),Fade(Color::Black,0));
    }
    for(int I=0;I<44;++I)
    {
        const double X=Noise.FRandRange(70.f,1200.f);
        Rect(X,Noise.FRandRange(49.f,655.f),Noise.FRandRange(7.f,54.f),.78,Fade(White,float(Gain*.16)));
    }
}
void Dash::Dialog()
{
    G.Cursor=-1;
    G.HitAreas.Reset();
    const float A=float(RivWay::Smooth(G.DialogAge/.158));
    Fill(Fade(Color::Black,.48f*A));
    const bool Spend=G.Ask==ERivAsk::Buy || G.Ask==ERivAsk::Improve || G.Ask==ERivAsk::Research;
    const double Y=180+12*(1-A);
    Shade(320,Y,640,360,.34*A,19);
    if(G.Ask==ERivAsk::Rebind) Rect(320,Y,640,360,Fade(Ink,.93f*A));
    Soft(320,Y,640,360,2,Fade(White,A*.105f),Fade(White,A*.035f),true);
    Round(320,Y,640,360,2,Fade(White,.87f*A),1.6);
    Text(G.Prompt(),640,Y+44,28,Fade(White,A),.5,572);
    Line(321,Y+76,959,Y+76,Fade(White,A*.15f));
    if(Spend)
    {
        const TCHAR* Items[]={RIV_TEXT("На рахунку"),RIV_TEXT("Вартість покупки"),RIV_TEXT("Залишок")};
        const int Points[]={P.bank,G.Price(),P.bank-G.Price()};
        for(int I=0;I<3;++I)
        {
            const double At=Y+135+I*45+(I==2 ? 13. : 0.);
            Text(Items[I],625,At,20,Fade(White,A),1,234);
            Text(Money(Points[I]),650,At,20,Fade(Gold,A),0,218);
        }
        Line(478,Y+209,802,Y+209,Fade(White,A*.21f));
    }
    else if(G.Ask==ERivAsk::Rebind)
    {
        Text(RivText::Tr(RivKeys::Actions[G.PreviousAction].Name),640,Y+123,26,Fade(Gold,A),.5,570);
        Text(RIV_TEXT("Скасувати попереднє призначення й використати клавішу для дії"),640,Y+177,18,Fade(White,A),.5,588);
        Text(RivText::Format(TEXT("«%s»?"),RivText::Tr(RivKeys::Actions[G.Row].Name)),640,Y+211,23,Fade(White,A),.5,576);
    }
    else if(G.Ask==ERivAsk::Forfeit)
        Text(FString(RIV_TEXT("Під ризиком   "))+Money(S.unbanked),640,Y+172,25,Fade(Red,A),.5,583);
    else Text(RIV_TEXT("Підтвердьте дію"),640,Y+172,22,Fade(White,A),.5);
    Line(321,Y+273,959,Y+273,Fade(White,A*.15f));
    for(int I=0;I<2;++I)
    {
        const double X=640+(I ? 64 : -64);
        Hot(I,X-58,Y+283,116,68);
        const bool Focused=G.bYes==(I==0);
        if(Focused || G.Cursor==I)
            Soft(X-55,Y+282,110,68,3,Fade(White,.018f*A),Fade(White,.16f*A),true);
        if(Focused) Keycap(TEXT("Enter"),X-12,Y+302,24);
        else Keycap(I ? TEXT("Esc") : TEXT("A"),X-17,Y+302,34);
        Text(I ? RIV_TEXT("Скасувати") : RIV_TEXT("Підтвердити"),X,Y+331,17,Fade(White,A),.5,107);
        if(Focused) Line(X-40,Y+350,X+40,Y+350,Fade(White,A*.88f));
    }
}
void Dash::Message(const FString& Label,double X,double Y,double Width,double In,float Alpha)
{
    // Use the same glass, edge light and pixel-scaled strokes as the menus.
    // The two ends fade into the scene, leaving the centre legible over paint.
    if(Alpha<.005f) return;
    const double Radius=Width*(.44+.06*In);
    Y+=7*(1-In);
    CaptionShade({X,Y},2*Radius-44,39,.255*Alpha);
    for(int Side:{-1,1})
    {
        const bool Left=Side<0;
        const double Start=Left ? X-Radius : X;
        const auto Clear=Fade(White,0);
        auto Band=[&](double Top,double H1,float Opacity)
        {
            const auto Core=Fade(White,Opacity*Alpha);
            Gradient(Start,Top,Radius,H1,Left ? Clear : Core,Left ? Core : Clear);
        };
        Band(Y-19,38,.105f);
        Band(Y-19.5,1,.52f);
        Band(Y+18.5,1,.72f);
    }
    Text(Label,X,Y,19,Fade(White,Alpha),.5,Width-75);
}
void Dash::Overlay()
{
    if(G.NoteLife>0 && G.Ask==ERivAsk::Nothing && G.Page!=Page::Conflict)
    {
        const double In=RivWay::Smooth((G.Clock-G.NoteStart)/.18);
        const float A=float(In*RivWay::Smooth(G.NoteLife/.31));
        double X=640,Y=578;
        switch(G.Page)
        {
            case Page::Road: Y=666; break;
            case Page::Garage: X=831; Y=550; break;
            case Page::Map: Y=511; break;
            case Page::Results: Y=531; break;
            case Page::Cars: case Page::Personalise: case Page::Performance: case Page::Equipment:
                X=779; Y=448; break;
            // Settings and radio use both sides of the lower band for hints.
            // The gap between the page tabs and vehicle plate stays free.
            case Page::Settings: X=582; Y=68; break;
            case Page::Help: case Page::Records: case Page::Goals: Y=686; break;
            default: break;
        }
        Message(G.Note,X,Y,G.Page==Page::Settings ? 416 : 523,In,A);
    }
    if(G.Ask!=ERivAsk::Nothing) Dialog();
    if(Player.bShowFPS)
    {
        Rect(15,12,80,26,Glass);
        Text(FString::Printf(TEXT("%d FPS"),Player.FPS),55,25,16,Mint,.5);
    }
}
void Dash::Paint()
{
    if(G.ProofSheet) { Proof(); return; }
    if(G.Page==Page::Map && G.Photo.reveal>=1. && G.Ask==ERivAsk::Nothing) { Aerial(); return; }
    if(G.Page==Page::Results && S.result.busted) { Finish(); return; }
    if(G.Page==Page::Road && S.crash.Active())
    {
        const double Seconds=S.crash.Time();
        const double BarHeight=RivWay::Smooth(Seconds/.13)*72;
        const double Dust=RivWay::Smooth(Seconds/.42)*(1-RivWay::Smooth((Seconds-1.9)/1.1));
        for(int I=0;!S.crash.tracking && I<18;++I)
        {
            const double A=I*2.39996;
            const double Age=Seconds*(.75+.04*(I%7));
            const double X=578+230*std::cos(A)+S.crash.side*87*Age;
            const double Y=498+55*std::sin(A)-Age*(48+16*(I%4));
            const double Radius=65+Age*68;
            Glow(X,Y,Radius,Radius*.66,Color(.38f,.33f,.29f,float(Dust*.21)));
        }
        if(!S.crash.tracking) Fill(Fade(White,float(.62*(1-RivWay::Smooth(Seconds/.13)))));
        Rect(-L/K,-T/K,C.SizeX/K,T/K+BarHeight,Color::Black);
        Rect(-L/K,720-BarHeight,C.SizeX/K,T/K+BarHeight,Color::Black);
        Fill(Fade(Color::Black,float(1-RivWay::Smooth((S.crash.remaining-.075)/.22))));
        return;
    }
    if((G.Page==Page::Garage && G.PageAge>.5) ||
       (G.Page==Page::Road && S.phase==RivWay::Phase::Intro && S.countdown<S.IntroDuration-.4))
        PrepareRoadArt();
    if(G.InGarage()) Gradient(-L/K,-T/K,485+L/K,C.SizeY/K,Fade(Color::Black,.38f),Fade(Color::Black,0));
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
        case Page::Bindings: case Page::Help: Controls(); break;
        case Page::Developer: Developer(); break;
        case Page::Friends: Friends(); break;
        case Page::Settings: Settings(); break;
        case Page::Conflict: Conflict(); break;
    }
    Interference();
    Overlay();
    if(Player.Lobby && Player.Lobby->Connected() && (G.OnRoad() || G.Page==Page::Map || G.Page==Page::Friends))
    {
        const auto& Room=*Player.Lobby;
        const auto& Chat=Room.ChatLines();
        const bool Typing=Room.InputOpen();
        int Y=324;
        if(const int Event=Room.PendingEvent())
        {
            Shade(34,Y-36,468,58,.58,16);
            Text(Events[Event],50,Y-21,18,Gold,0,432);
            Text(RIV_TEXT("1   Прийняти й увімкнути GPS      2   Відхилити"),50,Y+4,17,White,0,432);
            Y-=55;
        }
        else if(Room.InvitedEvent())
        {
            Shade(34,Y-20,468,38,.5,16);
            Text(Room.Accepted(),50,Y,17,Mint,0,432);
            Y-=37;
        }
        if(Typing || Room.ChatTime()<9.)
        {
            const int Count=FMath::Min(Chat.Num(),Typing ? 8 : 4);
            for(int I=0;I<Count;++I)
            {
                Shade(34,Y-13,468,25,.48,10);
                Text(Chat[Chat.Num()-I-1],50,Y,16,White,0,432);
                Y-=25;
            }
        }
    }
    if(G.Page==Page::Map && G.Photo.reveal>0 && G.Ask==ERivAsk::Nothing) Aerial();
    if(G.Page==Page::Road && S.crash.immunity>2.02)
        Fill(Fade(Color::Black,float(RivWay::Smooth((S.crash.immunity-2.02)/.38))));
}
}
void FRivGame::Draw(APadCar& Car,APadHud& Hud,UCanvas& Canvas)
{
    if(!ShowsInstruments()) return;
    if(!Visuals || !Visuals->Ready() || Canvas.SizeX<2 || Canvas.SizeY<2) return;
    RivHUD::Dash(*this,Car,Hud,Canvas).Paint();
}
