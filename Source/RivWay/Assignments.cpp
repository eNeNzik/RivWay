#include "Dashboard.h"

namespace RivHUD
{
namespace
{
using Lists=RivWay::Speedlist;
const TCHAR* Branch(bool Cop,int Side)
{
    const TCHAR* Labels[][3]={{TEXT("Гонки"),TEXT("Погоні"),TEXT("Водіння")},
        {TEXT("Патруль"),TEXT("Під прикриттям"),TEXT("Силовий відділ")}};
    return Labels[int(Cop)][Side];
}
FString GoalText(const RivWay::Assignment& Card,int Index,float Value)
{
    using enum RivWay::Objective;
    const auto Goal=Card.goals[Index];
    if(Goal.kind==Medal) return FString(TEXT("Медаль   /   "))+Events[Card.event];
    const TCHAR* Names[]={TEXT(""),TEXT("Швидкість"),TEXT("Дистанція"),TEXT("Дрифт"),
        TEXT("Близькі обгони"),TEXT("Витратити нітро"),TEXT("Використати техніку"),TEXT("Влучання"),
        TEXT("Втечі від поліції"),TEXT("Затримання"),TEXT("Час погоні"),TEXT("Контрольні точки"),
        TEXT("Тарани"),TEXT("Удари в бік"),TEXT("Удари з нітро")};
    static_assert(UE_ARRAY_COUNT(Names)==int(NitroHit)+1);
    const TCHAR* Unit=Goal.kind==Peak ? TEXT(" км/год") : Goal.kind==Travel || Goal.kind==Slide ? TEXT(" м") :
        Goal.kind==Chase || Goal.kind==Boost ? TEXT(" с") : TEXT("");
    return FString::Printf(TEXT("%s   %d / %d%s"),Names[int(Goal.kind)],int(Value),Goal.amount,Unit);
}
}

void Dash::Objectives(double X,double Y,double W)
{
    const auto& Book=D.lists;
    const int Id=Book.active;
    const double Height=Id>=0 ? 186 : 143;
    const double Entry=RivWay::Smooth((G.PageAge-.13)/.29);
    X+=(1-Entry)*65;
    if(Entry<=0) return;
    Gradient(X-44,Y,W+44,Height,Fade(Ink,0),Fade(Ink,.76f));
    Gradient(X,Y,W,43,Fade(White,.015f),Fade(White,.115f));
    Box(X,Y,W,Height,Fade(White,.34f),.8);
    Line(X,Y+43,X+W,Y+43,Chrome);
    Text(P.police ? TEXT("Поточний наказ") : TEXT("Поточні цілі"),X+W-14,Y+21,19,White,1);
    if(Id<0)
    {
        Text(D.contract ? Events[D.contract] : TEXT("Оберіть новий список"),X+W-14,Y+73,18,White,1,W-28);
        Text(D.contract ? TEXT("Медаль    +2 500 SP") :
            FString::Printf(TEXT("Виконано   %d / 60"),Book.Completed(P.police)),X+W-14,Y+107,17,Gold,1,W-28);
        return;
    }
    const auto Card=Lists::Get(P.police,Id);
    for(int I=0;I<3;++I)
    {
        const auto Current=Book.counts[Id][I];
        const bool Has=Current>=Card.goals[I].amount;
        const double LineY=Y+63+30*I;
        Box(X+W-25,LineY-5,10,10,Has ? Mint : Chrome);
        if(Has) Badge(Check,X+W-19,LineY-1,7,Mint);
        Text(GoalText(Card,I,Current),X+W-35,LineY,16,Has ? Mint : White,1,W-44);
    }
    Line(X+8,Y+143,X+W-9,Y+143,Fade(White,.18f));
    Text(FString::Printf(TEXT("%02d    %s"),Id/3+1,Branch(P.police,Id%3)),X+12,Y+164,15,White,0,W*.5);
    Text(FString(TEXT("+ "))+Money(Card.reward),X+W-13,Y+164,16,Gold,1,W*.45);
}

void Dash::Goals()
{
    const int Chapter=G.Row,Unlocked=D.lists.Unlocked(P.police);
    const bool Locked=Chapter>Unlocked;
    const Color Tone=P.police ? Color(.02f,.134f,.32f) : Color(.24f,.025f,.008f);
    Fill(Fade(Ink,.75f));
    Glow(615,344,932,662,Fade(Tone,.44f));
    for(int I=0;I<9;++I) Line(-235+I*182,720,450+I*182,0,Fade(White,.034f),I%3 ? .6 : 4);
    ChromeFrame(P.police ? TEXT("НАКАЗИ ПОЛІЦІЇ") : TEXT("ЗМІНИТИ SPEEDLIST"));
    Text(FString::Printf(TEXT("РОЗДІЛ    %02d   /   20"),Chapter+1),640,156,25,White,.5);
    for(int I=0;I<Lists::Chapters;++I)
    {
        const double X=431+21*I;
        const bool Selected=I==Chapter;
        Rect(X,187,17,Selected ? 5 : 3,Selected ? White : I<=Unlocked ? Accent : Chrome);
    }
    for(int I=0;I<2;++I)
    {
        const double Sign=I ? 1 : -1;
        const double X=640+Sign*259;
        Hot(3+I,X-23,132,46,64);
        Tri(Vec(X+Sign*7,157),Vec(X-Sign*5,148),Vec(X-Sign*5,166),G.Cursor==3+I ? White : Muted);
    }
    for(int I=0;I<3;++I)
    {
        const int Id=Chapter*3+I;
        const bool Focus=G.Choice==I,Done=D.lists.Done(P.police,Id);
        const double Open=RivWay::Smooth((G.PageAge-.06*I)/.27);
        if(Open<=0) continue;
        const double X=112+357*I,Y=233+(1-Open)*84-(Focus ? 11 : 0),W=342;
        const auto Card=Lists::Get(P.police,Id);
        const auto& Scores=D.lists.counts[Id];
        const Color Hue=Done ? Mint : Locked ? Muted : Accent;
        Hot(I,X,Y,W,287);
        const Color Edge=Focus || G.Cursor==I ? White : Fade(White,.33f);
        Gradient(X,Y,W,288,Fade(Tone,Focus ? .64f : .27f),Fade(Ink,.46f),true);
        if(Focus) Glow(X+171,Y+35,W*.6,111,Fade(Hue,.16f));
        Box(X,Y,W,288,Edge,Focus ? 1.4 : .8);
        Line(X,Y+65,X+W,Y+65,Fade(Edge,.46f));
        Badge(Locked ? Lock : Done ? Check : P.police ? (I==0 ? Law : I==1 ? Speed : Shield) :
              (I==0 ? Flag : I==1 ? Heat : Handling),X+34,Y+33,16,Hue);
        Text(FString(Branch(P.police,I)).ToUpper(),X+65,Y+32,23,White,0,W-86);
        for(int J=0;J<3;++J)
        {
            const double V=Y+92+45*J;
            const bool Achieved=Scores[J]>=Card.goals[J].amount;
            Box(X+22,V-6,11,11,Achieved ? Mint : Chrome);
            if(Achieved) Badge(Check,X+28,V-1,7,Mint);
            Text(GoalText(Card,J,Scores[J]),X+48,V,17,Achieved ? Mint : Locked ? Muted : White,0,W-68);
            Bar(X+48,V+15,W-72,Open*Scores[J]/Card.goals[J].amount,Achieved ? Mint : Hue,1.8);
        }
        Line(X+20,Y+224,X+W-20,Y+224,Chrome);
        const auto Status=Done ? TEXT("ВИКОНАНО") : Locked ? TEXT("НЕДОСТУПНО") :
            Id==D.lists.active ? TEXT("АКТИВНО") : TEXT("ВИНАГОРОДА");
        Text(Status,X+21,Y+255,16,Hue,0,147);
        Text(FString(TEXT("+ "))+Money(Card.reward),X+W-21,Y+255,21,Done ? Mint : Gold,1,145);
    }
    Text(Locked ? TEXT("Виконайте один список попереднього розділу") :
        FString::Printf(TEXT("Виконано списків    %d / 60"),D.lists.Completed(P.police)),640,568,19,White,.5);
    Button(TEXT("Esc"),TEXT("Назад"),123,640);
    Button(TEXT("W  S"),TEXT("Розділ"),284,640);
    Button(TEXT("A  D"),TEXT("Список"),448,640);
    Button(TEXT("Enter"),TEXT("Вибрати"),1160,640,true);
}
}
