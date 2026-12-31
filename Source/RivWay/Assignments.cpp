#include "Dashboard.h"

namespace RivHUD
{
namespace
{
using Lists=RivWay::Speedlist;
constexpr auto Chapters=RivText::Labels(
    TEXT("Лінія старту"),
    TEXT("Набираючи темп"),
    TEXT("Сліпий поворот"),
    TEXT("Сліди на асфальті"),
    TEXT("Друга передача"),
    TEXT("Вийти на слід"),
    TEXT("Скоротити розрив"),
    TEXT("Під тиском"),
    TEXT("Відрив"),
    TEXT("До межі"),
    TEXT("Зустрічний вітер"),
    TEXT("На хвості"),
    TEXT("Високі оберти"),
    TEXT("Сигнал тривоги"),
    TEXT("Крутий віраж"),
    TEXT("Без права на помилку"),
    TEXT("Остання зміна"),
    TEXT("Повний газ"),
    TEXT("Фінішна пряма"),
    TEXT("Навколо острова"));
static_assert(Chapters.Num()==Lists::Chapters);
const TCHAR* Branch(bool Cop,int Side)
{
    const TCHAR* Labels[][3]={{RIV_TEXT("Гонки"),RIV_TEXT("Погоні"),RIV_TEXT("Водіння")},
        {RIV_TEXT("Патруль"),RIV_TEXT("Гаряча погоня"),RIV_TEXT("Водіння")}};
    return Labels[int(Cop)][Side];
}
FString GoalText(const RivWay::Assignment& Card,int Index,float Value)
{
    using enum RivWay::Objective;
    const auto Goal=Card.goals[Index];
    if(Goal.kind==RivWay::Objective::Medal)
    {
        const auto& Site=RivWay::Events[Card.event];
        const auto Plus=TEXT("+");
        return FString::Printf(TEXT("%s   %s%s   %s%s   %d/%d"),Kinds[int(Site.kind)],Levels[Site.tier],
            Site.tier<3 ? Plus : TEXT(""),Medals[Card.minimumMedal],Card.minimumMedal<3 ? Plus : TEXT(""),
            int(Value),Goal.amount);
    }
    const TCHAR* Names[]={TEXT(""),RIV_TEXT("Розженіться до"),RIV_TEXT("Проїдьте сумарно"),RIV_TEXT("У дрифті сумарно"),
        RIV_TEXT("Обгони впритул"),RIV_TEXT("Їдьте з нітро"),RIV_TEXT("Використати техніку"),RIV_TEXT("Влучання"),
        RIV_TEXT("Втечі від поліції"),RIV_TEXT("Затримання"),RIV_TEXT("Час погоні"),RIV_TEXT("Контрольні точки"),
        RIV_TEXT("Тарани передком"),RIV_TEXT("Передком у бік"),RIV_TEXT("Тарани з нітро"),
        RIV_TEXT("Без ударів поспіль"),RIV_TEXT("Від 180 км/год")};
    static_assert(UE_ARRAY_COUNT(Names)==int(HighSpeed)+1);
    const TCHAR* Unit=Goal.kind==Peak ? RIV_TEXT(" км/год") : Goal.kind==Travel || Goal.kind==Slide || Goal.kind==Clean ? RIV_TEXT(" м") :
        Goal.kind==Chase || Goal.kind==Boost || Goal.kind==HighSpeed ? RIV_TEXT(" с") : TEXT("");
    return FString::Printf(TEXT("%s   %d / %d%s"),Names[int(Goal.kind)],int(Value),Goal.amount,Unit);
}
}

void Dash::Objectives(double X,double Y,double W)
{
    const auto& Book=D.lists;
    const int Id=Book.active;
    if(G.OnRoad())
    {
        const double Right=X+W;
        if(Id<0)
        {
            CaptionShade({X+W*.5,Y+15},W-9,26,.285);
            Text(RivText::Format(TEXT("Ранг   %d"),D.Rank(P.police))+TEXT("    /    ")+
                (Book.Completed(P.police)==Lists::Count ? RIV_TEXT("ВИКОНАНО") : RIV_TEXT("Оберіть новий список")),
                Right-9,Y+15,16,White,1,W-12);
            return;
        }
        const auto Task=Book.Card(P.police,Id);
        for(int I=0;I<3;++I)
        {
            const auto Score=Book.counts[Id][I];
            const bool Done=Score>=Task.goals[I].amount;
            const double Centre=Y+14+27*I;
            // Keep the feathered edges inside the 27 px row pitch.
            // The tick and text share a single, stable backing.
            CaptionShade({X+W*.5,Centre},W-7,21.5,.29);
            // A lane marking can otherwise wash out the empty check box.
            Round(Right-19,Centre-5,10,10,1.7,Fade(Ink,.43f),2.6);
            Round(Right-19,Centre-5,10,10,1.7,Done ? Mint : White,1.25);
            if(Done) Badge(Check,Right-14,Centre,7,Mint);
            Text(GoalText(Task,I,Score),Right-29,Centre,17,Done ? Mint : White,1,W-24);
        }
        return;
    }
    const double Height=Id>=0 ? 211 : 143;
    const double Entry=RivWay::Smooth((G.PageAge-.13)/.29);
    X+=(1-Entry)*65;
    if(Entry<=0) return;
    Gradient(X-54,Y,W+54,Height,Fade(Ink,0),Fade(Color::Black,.37f));
    Gradient(X,Y,W,47,Fade(White,0),Fade(White,.084f));
    Gradient(X-74,Y,W+74,1.2,Fade(White,0),Fade(White,.76f));
    Gradient(X-74,Y+Height,W+74,1.2,Fade(White,0),Fade(White,.76f));
    Line(X+W,Y,X+W,Y+Height,Fade(White,.78f),1.24);
    Gradient(X-74,Y+48,W+74,1.1,Fade(White,0),Fade(White,.64f));
    Text(P.police ? RIV_TEXT("Поточний наказ") : RIV_TEXT("Поточні цілі"),X+W-14,Y+23,21,White,1);
    if(Id<0)
    {
        Text(D.contract ? Events[D.contract] : RIV_TEXT("Оберіть новий список"),X+W-14,Y+73,18,White,1,W-28);
        Text(D.contract ? RIV_TEXT("Медаль    +2 500 SP") :
            RivText::Format(TEXT("Виконано   %d / 60"),Book.Completed(P.police)),X+W-14,Y+107,17,Gold,1,W-28);
        return;
    }
    const auto Card=Book.Card(P.police,Id);
    for(int I=0;I<3;++I)
    {
        const auto Current=Book.counts[Id][I];
        const bool Has=Current>=Card.goals[I].amount;
        const double LineY=Y+69+34*I;
        Round(X+W-26,LineY-6,11,11,2,Has ? Mint : Fade(White,.75f),1.17);
        if(Has) Badge(Check,X+W-19,LineY-1,7,Mint);
        Text(GoalText(Card,I,Current),X+W-35,LineY,17,Has ? Mint : White,1,W-22);
        if(Current>0 && !Has)
        {
            const double Portion=Current/Card.goals[I].amount;
            Gradient(X+W-35-160*Portion,LineY+14,160*Portion,1.45,Fade(White,.16f),White);
        }
    }
    Line(X+8,Y+162,X+W-9,Y+162,Fade(White,.18f));
    Text(FString::Printf(TEXT("%02d    %s"),Id/3+1,Branch(P.police,Id%3)),X+12,Y+186,15,White,0,W*.5);
    Text(FString(TEXT("+ "))+Money(Card.reward),X+W-13,Y+186,16,Gold,1,W*.45);
}

void Dash::Goals()
{
    const auto& Book=D.lists;
    const int Chapter=G.Row,Unlocked=Book.Unlocked(P.police);
    const bool Locked=Chapter>Unlocked;
    const auto Heading=RIV_TEXT("ЗМІНИТИ SPEEDLIST");
    Fill(Fade(Ink,.31f));
    ChromeFrame(P.police ? RIV_TEXT("НАКАЗИ ПОЛІЦІЇ") : Heading);
    const auto Title=RivText::Format(TEXT("РАНГ    %02d   /   20"),Chapter+1);
    Text(Title+TEXT("    —    ")+Chapters[Chapter],640,146,23,White,.5,640);
    for(int I=0;I<Lists::Chapters;++I)
    {
        const double X=472+17*I;
        const bool Selected=I==Chapter;
        const Color Hue=I==Chapter ? White : I<=Unlocked ? Fade(Accent,.77f) : Fade(White,.26f);
        Soft(X,171,12,Selected ? 3 : 1.5,.7,Hue,Hue);
    }
    for(int I=0;I<2;++I)
    {
        const double Sign=I ? 1 : -1;
        const double X=640+Sign*551;
        Hot(3+I,X-23,317,46,86);
        Badge(Chevron,X+Sign*std::sin(G.Clock*4)*2,360,18,G.Cursor==3+I ? White : Muted,Sign*90);
        Hot(5+I,640+Sign*284-24,126,48,42);
        Badge(Chevron,640+Sign*284,146,10,G.Cursor==5+I ? White : Muted,Sign*90);
    }
    const double Mid=360;
    for(int I=0;I<3;++I)
    {
        const int Id=Chapter*3+I;
        const bool Focus=G.Choice==I,Done=Book.Done(P.police,Id);
        const double Open=RivWay::Smooth(G.CardReveal[I]);
        const float A=float(RivWay::Smooth((G.PageAge-.025*I)/.19));
        const double W=338,Centre=640+360*(I-1),X=Centre-W*.5;
        const double Height=86+254*Open,Y=Mid-Height*.5;
        const auto Card=Book.Card(P.police,Id);
        const auto& Scores=Book.counts[Id];
        const bool Accepted=Book.active==Id;
        const Color Hue=Done ? Mint : Locked ? Muted : White;
        Hot(I,X,Y,W,Height);
        const double Light=G.Cursor==I ? .19 : .07;
        Shade(X-7,Y-2,W+14,Height+4,.24*A,34);
        if(Focus || G.Cursor==I || Open>0)
        {
            const auto Edge=Fade(White,float((.19+.75*Open)*A));
            Soft(X,Y,W,Height,2.7,Fade(White,float((.11+Light*Open)*A)),Fade(White,.025f*A),true);
            Round(X,Y,W,Height,2.7,Edge,1.12);
        }
        Gradient(X,Y+43,W*.5,1.2,Fade(White,0),Fade(White,.6f*A));
        Gradient(Centre,Y+43,W*.5,1.2,Fade(White,.6f*A),Fade(White,0));
        Text(Branch(P.police,I),Centre,Y+22,24,Fade(Hue,A),.5,W-84);
        if(Done || Locked || Accepted)
            Badge(Done ? Check : Locked ? Lock : RankRing,X+24,Y+22,10,Fade(Done ? Mint : Accepted ? Accent : Muted,A));
        if(Open<.47)
        {
            const float FadeTitle=A*float(1-RivWay::Smooth(Open/.46));
            Text(GoalText(Card,0,Scores[0]),Centre,Y+65,17,Fade(Hue,FadeTitle),.5,W-40);
        }
        if(Open<.52) continue;
        const float Reveal=float(RivWay::Smooth((Open-.52)/.48));
        const float Read=float(RivWay::Smooth((Open-.86)/.14));
        for(int J=0;J<3;++J)
        {
            const double V=Y+(76+59*J)*Open;
            const bool Complete=Scores[J]>=Card.goals[J].amount;
            const auto Tone=Complete ? Mint : Locked ? Muted : White;
            const float StepAlpha=Reveal*float(RivWay::Smooth((Open-.50-.11*J)/.24));
            const double Right=X+W-20;
            if(Complete || J==0)
                Soft(X+10,V-16,W-20,34,1.9,Fade(Complete ? Mint : White,.17f*StepAlpha),Fade(White,.03f*StepAlpha));
            Round(X+18,V-6,12,12,2.1,Fade(Tone,.8f*StepAlpha),1.14);
            if(Complete) Badge(Check,X+25,V-1,8,Fade(Mint,StepAlpha));
            if(J==0 && Card.goals[J].kind==RivWay::Objective::Medal)
            {
                Badge(EventSymbol(Card.event),X+53,V,12,Fade(White,StepAlpha));
                const auto& Site=RivWay::Events[Card.event];
                Text(FString(Kinds[int(Site.kind)])+TEXT("    /    ")+Levels[Site.tier]+(Site.tier<3 ? RIV_TEXT(" або складніше") : TEXT("")),
                    X+74,V-10,16,Fade(Tone,StepAlpha),0,W-91);
                Text(FString::Printf(TEXT("%s%s    %d / %d"),Medals[Card.minimumMedal],
                    Card.minimumMedal<3 ? RIV_TEXT(" або краще") : TEXT(""),int(Scores[J]),Card.goals[J].amount),
                    X+74,V+11,17,Fade(Tone,StepAlpha),0,W-91);
            }
            else
            {
                Text(GoalText(Card,J,Scores[J]),X+44,V,18,Fade(Tone,StepAlpha),0,W-63);
                Gradient(X+44,V+18,W-64,1,Fade(White,.42f*StepAlpha),Fade(White,.08f*StepAlpha));
                const double Ratio=Scores[J]/Card.goals[J].amount;
                if(Ratio>0) Line(X+44,V+18,X+44+(Right-X-44)*Ratio*Reveal,V+18,Fade(Tone,StepAlpha),2.5);
            }
        }
        const auto Status=Done ? RIV_TEXT("ВИКОНАНО") : Locked ? RIV_TEXT("НЕДОСТУПНО") :
            Accepted ? RIV_TEXT("АКТИВНО") : RIV_TEXT("ВИНАГОРОДА");
        Line(X+18,Y+Height-70,X+W-18,Y+Height-70,Fade(White,.36f*Read));
        Text(Status,X+21,Y+Height-35,16,Fade(Hue,Read),0,142);
        Text(FString(TEXT("+ "))+Money(Card.reward),X+W-21,Y+Height-35,21,Fade(Done ? Mint : Gold,Read),1,151);
    }
    // Twin scanning edges follow the actual panel opening; both fade out
    // completely once the objectives are readable.
    const auto U=G.CardReveal[G.Choice];
    const float Flash=float(std::sin(U*RivWay::Pi));
    if(Flash>.005f && P.settings.glitch)
    {
        for(int Sign:{-1,1})
        {
            const double Y=Mid+Sign*(26+137*RivWay::Smooth(U));
            Glow(640,Y,1040,22,Fade(Color(.7f,1,.94f),Flash*.54f));
            Gradient(-L/K,Y-1,640+L/K,2,Fade(White,0),Fade(White,Flash));
            Gradient(640,Y-1,640+L/K,2,Fade(White,Flash),Fade(White,0));
            for(int X=0;X<=1280;X+=5)
            {
                const double R=3.2+2.3*std::sin(G.Clock*41+X);
                Line(X,Y-R,X,Y+R,Fade(White,.22f*Flash),.84);
            }
        }
    }
    if(!Locked && Book.Card(P.police,G.Row*3+G.Choice).goals[0].kind==RivWay::Objective::Medal)
        Text(RIV_TEXT("Зараховується будь-яка подія цього типу. Можна повторювати."),640,599,16,White,.5,810);
    Text(Locked ? RIV_TEXT("Виконайте один список попереднього рангу") :
        RivText::Format(TEXT("Виконано списків    %d / 60"),Book.Completed(P.police)),640,569,18,White,.5,657);
    Button(TEXT("Esc"),RIV_TEXT("Назад"),123,640);
    Button(TEXT("W  S"),RIV_TEXT("Ранг"),253,640);
    Button(TEXT("A  D"),RIV_TEXT("Список"),426,640);
    Button(G.KeyLabel(EKeys::Tab),RIV_TEXT("Приклад події"),684,640);
    Button(TEXT("Enter"),RIV_TEXT("Вибрати"),1160,640,true);
}
}
