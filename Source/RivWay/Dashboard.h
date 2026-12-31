#pragma once
#include "RoadGame.h"
#include "RivText.h"
#include "PadGameMode.h"
#include "Engine/Canvas.h"

namespace RivHUD
{
using Color=FLinearColor;
using Vec=FVector2D;
using Page=ERivPage;
using Point=RivWay::Point;
inline Color Fade(Color C,float Alpha) { C.A=Alpha; return C; }
inline const Color White(.96f,.977f,1),Muted(.43f,.5f,.57f),Gold(1,.77f,.12f),Amber(1,.375f,.065f);
inline const Color Ink(.005f,.008f,.012f),Glass(.001f,.002f,.004f,.31f),Steel(.24f,.28f,.31f,.36f);
inline const Color Blue(.08f,.55f,1),Red(1,.048f,.08f),Mint(.23f,1,.53f),Chrome(.46f,.55f,.59f,.55f);
inline constexpr auto Events=RivText::Labels(
    TEXT("ПОРТОВА ДАМБА"),TEXT("ГОРИЗОНТ"),TEXT("СИРЕНИ НА УЗБЕРЕЖЖІ"),
    TEXT("АЛЬПІЙСЬКИЙ СХИЛ"),TEXT("ЗНИКНУТИ З РАДАРА"),TEXT("ПІВНІЧНИЙ ДВОБІЙ"),
    TEXT("КОЛО ОСТРОВА"),TEXT("СХІДНИЙ ВІТЕР"),TEXT("ГІРСЬКИЙ РИТМ"),
    TEXT("ПЕРЕВАЛ БЕЗ СЛІДУ"),TEXT("ОЗЕРНА СТАНЦІЯ"),TEXT("ВЕРХНЄ МІСТО"),
    TEXT("ЗАХІДНИЙ БЕРЕГ"),TEXT("ПЕРЕХОПЛЕННЯ НА ДАМБІ"),TEXT("ТЕРМІНОВИЙ ВИКЛИК"),
    TEXT("ОПЕРАЦІЯ «ШТОРМ»"),TEXT("ПІВНІЧНИЙ КОРДОН"),TEXT("КІЛЬЦЕ БЛОКАДИ"),TEXT("ЧАС РЕАГУВАННЯ"),
    TEXT("ПЕРША МИЛЯ"),TEXT("ЗЕЛЕНИЙ КОРИДОР"),TEXT("НА КРАЮ МОРЯ"),
    TEXT("ЗУСТРІЧНА СМУГА"),TEXT("ПОЛЯРНА НІЧ"),TEXT("ПІВДЕННИЙ ФРОНТ"),
    TEXT("ПРЯМА ДО ЗАТОКИ"),TEXT("ДО ГРЕБЛІ"),TEXT("ШПИЛЬКИ"),
    TEXT("ТІНЬ МАЯКА"),TEXT("БЕЗ СЛІДУ"),TEXT("ТРЕТІЙ З’ЇЗД"),
    TEXT("ПЕРЕСЛІДУВАННЯ В ЛІСІ"),TEXT("ПАСТКА НА МОСТУ"),TEXT("ПЕРШИЙ ПАТРУЛЬ"),
    TEXT("КІЛЬЦЕ НА МИСІ"),TEXT("ОСТАННІЙ РУБІЖ"),TEXT("ЧЕРГУВАННЯ"),
    TEXT("ДОПОМОГА В ДОРОЗІ"),TEXT("СИГНАЛ ІЗ БУХТИ"),TEXT("СЕРПАНТИН"),
    TEXT("СХІДНИЙ ДОК"),TEXT("ПІВНІЧНИЙ МАЯК"),TEXT("РИБАЛЬСЬКИЙ ПРИЧАЛ"),
    TEXT("СТАРИЙ КАР’ЄР"),TEXT("СОЛОНИЙ МИС"),TEXT("ЛІСНИЦТВО"),
    TEXT("БІЛІ СКЕЛІ"),TEXT("ПІВДЕННИЙ АНГАР"),TEXT("ТРАНЗИТНИЙ ДВІР"),
    TEXT("ГІРСЬКЕ ДЕПО"),TEXT("СХІДНА ВЕЖА"),TEXT("ЧОВНОВА СТАНЦІЯ"),
    TEXT("КАМ’ЯНА АРКА"),TEXT("СТРІЛА"),TEXT("ВИХІД НА ТРАСУ"),
    TEXT("ПОПУТНИЙ ВІТЕР"),TEXT("ПОДВІЙНИЙ АПЕКС"),TEXT("ЗА ПІВНІЧНИМ МИСОМ"),
    TEXT("ДОВГА ХВИЛЯ"),TEXT("ПИЛ НА ПЕРЕВАЛІ"),TEXT("ПЕРШІ МАЯЧКИ"),
    TEXT("ПОРТОВИЙ ПРОРИВ"),TEXT("ЧЕРВОНИЙ ПРИПЛИВ"),TEXT("НА ПЕРЕХОПЛЕННЯ"),
    TEXT("ГРІМ У ДОЛИНІ"),TEXT("ХОЛОДНИЙ ФРОНТ"),TEXT("МІЖ СОСНАМИ"),
    TEXT("НА КРАЮ УРВИЩА"),TEXT("РЕКОРД БУХТИ"),TEXT("СЕКУНДОМІР"),
    TEXT("СХІДНИЙ ЕКСПРЕС"),TEXT("ДРУГЕ ДИХАННЯ"),TEXT("НАВВИПЕРЕДКИ З ХВИЛЕЮ"),
    TEXT("СЛІПА ЗОНА"),TEXT("ПРОЛОМ"),TEXT("ЗІРВАТИ ХВІСТ"),
    TEXT("ТИХИЙ ОБ’ЇЗД"),TEXT("У ТУМАНІ"),TEXT("ЗА МЕЖЕЮ ЗВ’ЯЗКУ"),
    TEXT("ОДИН НА ОДИН"),TEXT("ДО НИЖНЬОГО МОСТУ"),TEXT("ЛІНІЯ РОЗЛОМУ"),
    TEXT("ПАРАЛЕЛІ"),TEXT("КРУТИЙ СПУСК"),TEXT("ОСТАННІЙ РИВОК"),
    TEXT("МІСЦЕ ЗУСТРІЧІ"),TEXT("ЗАХІДНИЙ ПОСТ"),TEXT("ГАРЯЧИЙ СЛІД"),
    TEXT("ЗА БАР’ЄРОМ"),TEXT("МАЯК У ПРИЦІЛІ"),TEXT("КАМ’ЯНІ ВОРОТА"),
    TEXT("КІЛЬЦЕ ЗВУЖУЄТЬСЯ"),TEXT("СМУГА ПЕРЕХОПЛЕННЯ"),TEXT("КОНТРОЛЬ ВИЇЗДУ"),
    TEXT("НАПЕРЕРІЗ"),TEXT("ДАЛЕКИЙ СЕКТОР"),TEXT("ЕКІПАЖ У ДОРОЗІ"),
    TEXT("ВИКЛИК З ПЕРЕВАЛУ"),TEXT("ТРИВОГА В ПОРТУ"),TEXT("ПІДКРІПЛЕННЯ"),
    TEXT("ЧИСТИЙ ПРОЇЗД"),TEXT("КОД ТРИ"),TEXT("ВИСОКИЙ ПРІОРИТЕТ"),
    TEXT("ЗА ЛІЧЕНІ СЕКУНДИ"),TEXT("НА ЗВ’ЯЗКУ БЕРЕГ"),TEXT("ДО ЗМІНИ ВАРТИ"),
    TEXT("ЗАЧИНЕНА БРАМА"),TEXT("ПОРТОВИЙ РЕЙД"),TEXT("СТАЛЕВА СІТКА"),
    TEXT("ОПЕРАЦІЯ «СОКІЛ»"),TEXT("ГІРСЬКА БЛОКАДА"),TEXT("ПІВНІЧНИЙ ЩИТ"),
    TEXT("ПЕРЕКРИТИ УЗБЕРЕЖЖЯ"),TEXT("СПІЛЬНИЙ РЕЙД"),TEXT("ОПЕРАЦІЯ «ВИХОР»"),
    TEXT("ЗАХІДНИЙ РУБІЖ"));
static_assert(Events.Num()==RivWay::EventCount);
inline constexpr auto Kinds=RivText::Labels(TEXT("Вільна їзда"),TEXT("Гонка"),TEXT("Гаряча погоня"),
    TEXT("Гонка на час"),TEXT("Відрив"),TEXT("Гонка 1 на 1"),TEXT("Перехоплення"),TEXT("Реагування"),TEXT("Гаряча погоня"));
inline constexpr auto Levels=RivText::Labels(TEXT(""),TEXT("ЛЕГКО"),TEXT("СЕРЕДНЬО"),TEXT("СКЛАДНО"));
inline constexpr auto Stats=RivText::Labels(TEXT("Максимальна швидкість"),TEXT("Розгін  0–100 км/год"),TEXT("Керованість"),
    TEXT("Гальмування  100–0"),TEXT("Міцність"),TEXT("Запас нітро"));
inline constexpr auto Gadgets=RivText::Labels(TEXT("Ударна хвиля"),TEXT("Турбо"),TEXT("ЕМІ"),TEXT("Глушник"),TEXT("Міна"),TEXT("Щит"),TEXT("Шипи"));
inline constexpr auto GadgetHints=RivText::Labels(TEXT("Відкидає машини в радіусі дії"),TEXT("Короткочасно прискорює авто"),
    TEXT("Вимикає електроніку цілі попереду"),TEXT("Зриває наведення поліції"),
    TEXT("Залишає заряд позаду"),TEXT("Пом’якшує зіткнення та атаки"),TEXT("Сповільнює автомобіль позаду"));
inline constexpr auto PaintNames=RivText::Labels(TEXT("Скарлет"),TEXT("Мандарин"),TEXT("Сонце"),TEXT("Блакить"),TEXT("Гранат"),
    TEXT("Порцеляна"),TEXT("Кобальт"),TEXT("Лайм"),TEXT("Титан"),TEXT("Графіт"),TEXT("Онікс"),TEXT("Бірюза"),
    TEXT("Аметист"),TEXT("Фуксія"));
inline constexpr auto RimNames=RivText::Labels(TEXT("Графіт"),TEXT("Карбон"),TEXT("Срібло"),TEXT("Бронза"),TEXT("Білий"),TEXT("Червоний"));
inline constexpr auto StripeNames=RivText::Labels(TEXT("Без смуг"),TEXT("Сніг"),TEXT("Карбон"),TEXT("Червоні"));
inline constexpr auto Cosmetics=RivText::Labels(TEXT("Фарба"),TEXT("Диски"),TEXT("Смуги"),TEXT("Номер"));
inline constexpr auto Medals=RivText::Labels(TEXT("БЕЗ МЕДАЛІ"),TEXT("БРОНЗА"),TEXT("СРІБЛО"),TEXT("ЗОЛОТО"));
inline Color Medal(int N) { return N>=3 ? Gold : N==2 ? White : N==1 ? Amber : Muted; }
inline FString Vehicle(int Id)
{
    const auto& F=RivWay::Fleet[Id];
    return FString(ANSI_TO_TCHAR(F.make))+TEXT(" ")+UTF8_TO_TCHAR(F.model);
}
inline FString Time(double Seconds)
{
    const int T=FMath::Max(0,int(Seconds*100));
    return FString::Printf(TEXT("%02d:%02d.%02d"),T/6000,T/100%60,T%100);
}
inline FString Distance(double Metres)
{
    return Metres<1000 ? RivText::Format(TEXT("%d м"),int(FMath::Max(0.,Metres))) :
        RivText::Format(TEXT("%.1f км"),Metres*.001);
}
inline FString Money(int V)
{
    FString Out=FString::FromInt(V);
    for(int I=Out.Len()-3;I>0;I-=3) Out.InsertAt(I,TEXT(" "));
    return Out+TEXT(" SP");
}
inline Vec Polar(double R,double Degrees)
{
    return Vec(std::cos(Degrees*RivWay::Pi/180),std::sin(Degrees*RivWay::Pi/180))*R;
}
enum Icon { Exit,Grid,List,Auto,Tech,Style,Tune,Law,Flag,Clock,Arrow,Service,Person,Lock,
            Speed,Motor,Handling,Disc,Armor,Bottle,Wave,Boost,Bolt,Signal,Mine,Shield,Spikes,Check,Star,Heat,Place,
            House,Pump,Twin,Flare,Chevron,Cog,Network,ControlsIcon,ReturnKey,TipDown,MarkerTip,MouseWheel,WayTurn,RankRing,Rim,
            AwardMedal, ScorePlate, Speaker, DisplayIcon,
            SunShadow, TexelGrid, ReflectIcon, ScaleFrame, SampleIcon, LatencyIcon, FramesIcon, BadgeCount };
int EventSymbol(int Id,bool Cop=false);
inline FString LocationName(int Id,bool Cop)
{
    return Cop && RivWay::Events[Id].kind==RivWay::Event::Cruise
        ? RivText::Format(TEXT("ДІЛЬНИЦЯ %02d"),RivWay::Precinct(Id)) : FString(Events[Id]);
}

// Every projected tag has a world anchor. Use the same detection,
// elevation and identity for the native pass and the Canvas fallback.
struct FDriverTag
{
    enum EKind { Contact,Traffic,Facility };
    EKind Type;
    FVector Anchor;
    Color Tint;
    int Shape;
    double Width;
    double Life;
    FString Label;
    bool bKeepClear=false;
};
using FDriverTags=TArray<FDriverTag,TInlineAllocator<16>>;
void DriverTags(const APadCar& Player,const FRivGame& Game,FDriverTags& Out);

struct Dash
{
    FRivGame& G;
    APadCar& Player;
    APadHud& H;
    UCanvas& C;
    const RivWay::RoadSession& S;
    const RivWay::Profile& P;
    const RivWay::Career& D;
    const float K,L,T;
    const Color Accent;
    RivWay::RaceTags RaceLabels;
    Dash(FRivGame& Game,APadCar& Car,APadHud& Hud,UCanvas& Canvas);
    Vec Screen(double X,double Y) const { return Vec(L+X*K,T+Y*K); }
    void Rect(double X,double Y,double W,double Height,Color Tint);
    void Fill(Color Tint);
    void Shade(double X,double Y,double W,double Height,double Opacity=.31,double Falloff=24);
    void Panel(double X,double Y,double W,double Height,double Opacity=.31);
    void Line(double X,double Y,double A,double B,Color Tint,double W=1);
    void Line(Vec A,Vec B,Color Tint,double W=1) { Line(A.X,A.Y,B.X,B.Y,Tint,W); }
    void Box(double X,double Y,double W,double Height,Color Tint=Chrome,double Thick=1);
    void Tri(Vec A,Vec B,Vec E,Color Tint);
    void Gradient(double X,double Y,double W,double Height,Color Start,Color End,bool Vertical=false);
    void Stroke(TConstArrayView<Vec> Path,Color Tint,double Width=1,double Feather=0);
    void Round(double X,double Y,double W,double Height,double R,Color Tint,double Thickness=1);
    void Arc(double X,double Y,double R,double From,double To,Color Tint,double W=1);
    void Dot(double X,double Y,double R,Color Tint);
    void Halo(double X,double Y,double R,Color Tint);
    void Glow(double X,double Y,double Radius,double Height,Color Tint);
    void Text(FString Value,double X,double Y,double Size=18,Color Tint=White,double Anchor=0,double Max=0,
              bool Heavy=false,double Stretch=.87,bool Outline=false);
    void Button(FString Key,FString Label,double X,double Y,bool Right=false);
    void Soft(double X,double Y,double W,double Height,double R,Color Start,Color End,bool Vertical=false);
    void Keycap(const FString& Key,double X,double Y,double W);
    void Graphic(int Kind,double X,double Y,double Width,double Height,Color Tint=White,double Angle=0);
    void Badge(int Kind,double X,double Y,double R,Color Tint=White,double Angle=0)
        { Graphic(Kind,X,Y,2*R,2*R,Tint,Angle); }
    void Proof();
    void PrepareRoadArt();
    void Hot(int Id,double X,double Y,double W,double Height);
    void Bar(double X,double Y,double W,double Ratio,Color Tint,double Height=4);
    void Selection(double X,double Y,double W,double Height,bool Focus,bool Hover=false);
    void ChromeFrame(FString Title);
    void Interference();
    void Dialog();
    void Overlay();
    void Home();
    void Workshop();
    void Cards();
    void StatsPanel();
    void GearPanel();
    void ModPanel();
    void Goals();
    void Objectives(double X,double Y,double W);
    void Records();
    void Map();
    void Aerial();
    void MissionInfo(int Id,Vec Centre,double Animation);
    void Pause();
    void Controls();
    void Friends();
    void Settings();
    void Developer();
    void Conflict();
    void Finish();
    void Meters();
    void Score();
    bool GatedRace() const;
    void Reward();
    void Warnings();
    void TimeBoard();
    void EventBriefing();
    void NoticeText();
    void Message(const FString& Label,double X,double Y,double Width,double In,float Alpha);
    void Needle(Vec Centre,double Angle,double R);
    void CaptionShade(Vec Centre,double Width,double Height,double Opacity);
    void WorldTag(const FString& Label,Vec Centre,double Width,double Size=16,float Opacity=1);
    void Radar();
    void Road();
    void Markers();
    void Navigator();
    void Paint();
};
}
