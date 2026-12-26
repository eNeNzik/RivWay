#include "Terrain.h"
#include "PadGameMode.h"
#include "SprintPhysics.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
constexpr RivWay::Setting ChaosSettings[]={
    RivWay::Settings[0], RivWay::Settings[8], RivWay::Settings[5],
    {"Engine torque   %",&RivWay::Tuning::acceleration,2,24,1},
    {"Brake power   %",&RivWay::Tuning::brake,4,40,1}
};
}

bool APadHud::HandlePanel(float Dt,bool Chaos,bool Guest)
{
    auto Press=[this](FKey Key){return PlayerOwner->WasInputKeyJustPressed(Key);};
    if(Press(EKeys::Escape))
    {
        if(!bMap && !bTuning && !GIsEditor) FPlatformMisc::RequestExit(false);
        bMap=bTuning=false;
        return false;
    }
    if(Press(EKeys::M)) { bMap=!bMap; bTuning=false; }
#if !UE_BUILD_SHIPPING
    if(Press(EKeys::F5)) { bTuning=!bTuning; bMap=false; Repeat=0; }
#endif
    bReadOnly=Guest;
    if(!bTuning || Guest) return false;
    const int Count=Chaos ? UE_ARRAY_COUNT(ChaosSettings) : RivWay::SettingCount;
    Row=(Row+Count+int(Press(EKeys::Down))-int(Press(EKeys::Up)))%Count;
    if(Press(EKeys::BackSpace)) { Tune={}; return true; }
    const auto& S=Chaos ? ChaosSettings[Row] : RivWay::Settings[Row];
    const int Direction=int(PlayerOwner->IsInputKeyDown(EKeys::Right))-int(PlayerOwner->IsInputKeyDown(EKeys::Left));
    Repeat-=Dt;
    const bool First=Press(EKeys::Right)||Press(EKeys::Left);
    if(Direction==0 || (!First && Repeat>0)) return false;
    Repeat=First?.32f:.065f;
    double& Value=Tune.*S.value;
    Value=RivWay::Limit(Value+Direction*S.step,S.min,S.max);
    return true;
}

void APadHud::DrawPanel()
{
    const APawn* Pawn=PlayerOwner->GetPawn();
    const FLinearColor Ink(.008f,.02f,.031f,.96f),Lime(.64f,1.f,.025f),White=FLinearColor::White;
    if(bMap)
    {
        const float K=FMath::Min(Canvas->SizeX/940.f,Canvas->SizeY/740.f);
        const float X=Canvas->SizeX*.5f,Y=Canvas->SizeY*.5f;
        DrawRect(Ink,X-453*K,Y-352*K,906*K,704*K);
        auto Project=[&](RivWay::Point P){return FVector2D(X-100*K+P.x*K*.037,Y+(P.y+8000)*K*.037);};
        const auto LakePos=Project(RivWay::Lake);
        for(int row=-10;row<=10;++row)
        {
            const double t=row/10.;
            const double dx=.037*K*RivWay::LakeRadius*std::sqrt(1-t*t);
            const double y=LakePos.Y+.037*K*RivWay::LakeRadius/RivWay::LakeAspect*t;
            DrawLine(LakePos.X-dx,y,LakePos.X+dx,y,FLinearColor(.08f,.60f,.79f),2.3f*K);
        }
        const auto& Roads=RivWay::Roads();
        for(int I=0;I<int(Roads.size());)
        {
            const auto& S=Roads[I];
            int J=I;
            while(J+1<int(Roads.size()) && J<I+5 && Roads[J+1].route==S.route) ++J;
            const auto A=Project(S.a),B=Project(Roads[J].b);
            DrawLine(A.X,A.Y,B.X,B.Y,S.route ? White : Lime,S.route ? 2.f : 3.5f);
            I=J+1;
        }
        auto Label=[&](const TCHAR* Text,double East,double South){
            const auto At=Project(RivWay::MapPosition(East,South));
            DrawText(Text,FLinearColor(.6f,.82f,.76f),At.X,At.Y,GEngine->GetSmallFont(),K);
        };
        Label(TEXT("LAKE"),RivWay::Lake.x/RivWay::ScaleEast-26,RivWay::Lake.y/RivWay::ScaleSouth+19);
        Label(TEXT("RIDGE"),-672,-563);
        Label(TEXT("CANYON"),-286,-610);
        Label(TEXT("DESERT"),395,-601);
        Label(TEXT("FOREST"),-344,-302);
        Label(TEXT("FARMS"),521,-378);
        Label(TEXT("COAST"),-74,-81);
        const FVector Pos=Pawn->GetActorLocation(),Dir=Pawn->GetActorForwardVector();
        const auto Marker=Project({Pos.X*.01,Pos.Y*.01});
        const FVector2D Forward(Dir.X,Dir.Y),Right(-Dir.Y,Dir.X);
        for(int Side:{-1,1})
        {
            const auto Tip=Marker+Forward*12,Base=Marker-Forward*8+Right*(Side*8);
            DrawLine(Tip.X,Tip.Y,Base.X,Base.Y,FLinearColor::Black,10);
            DrawLine(Tip.X,Tip.Y,Base.X,Base.Y,FLinearColor(1,.21f,.03f),6);
        }
        const float Left=X+242*K;
        DrawText(TEXT("RIVWAY"),White,Left,Y-290*K,GEngine->GetMediumFont(),1.55f*K);
        DrawText(TEXT("M    /    CLOSE"),Lime,Left,Y-253*K,GEngine->GetSmallFont(),K);
        DrawText(TEXT("16 x 16 km"),White,Left,Y-120*K,GEngine->GetMediumFont(),K);
        DrawText(TEXT("166 km of roads"),White,Left,Y-92*K,GEngine->GetMediumFont(),K);
        DrawText(TEXT("Coastal loop"),Lime,Left,Y-26*K,GEngine->GetMediumFont(),K);
        DrawText(TEXT("Other roads"),White,Left,Y+2*K,GEngine->GetMediumFont(),K);
        DrawText(FString::Printf(TEXT("%.0f m  /  ALT"),Pos.Z*.01-RivWay::SeaLevel),White,Left,Y+221*K,GEngine->GetMediumFont(),K);
        DrawLine(Left,Y+285*K,Left+74*K,Y+285*K,White,2);
        DrawText(TEXT("2 km"),White,Left,Y+257*K,GEngine->GetSmallFont(),K);
        return;
    }
    if(!bTuning) return;
    const bool Chaos=Pawn->IsA<ASprintPhysics>();
    const int Count=Chaos ? UE_ARRAY_COUNT(ChaosSettings) : RivWay::SettingCount;
    const float H=bReadOnly ? 100 : 116+Count*36;
    const float K=FMath::Min3(1.f,Canvas->SizeY/(H+32),Canvas->SizeX/454.f);
    const float X=Canvas->SizeX-438*K,Y=(Canvas->SizeY-H*K)*.5f;
    auto Text=[&](const FString& Str,float Left,float Top,FLinearColor Color,float Size=1.f) {
        DrawText(Str,Color,X+Left*K,Y+Top*K,GEngine->GetMediumFont(),Size*K);
    };
    DrawRect(Ink,X,Y,418*K,H*K);
    DrawRect(Lime,X,Y,418*K,3*K);
    Text(Chaos ? TEXT("F5    /    CHAOS") : TEXT("F5    /    DRIVE SETUP"),20,16,Lime,1.2f);
    if(bReadOnly) { Text(TEXT("The lobby host controls both cars."),20,56,White); return; }
    for(int I=0;I<Count;++I)
    {
        const auto& S=Chaos ? ChaosSettings[I] : RivWay::Settings[I];
        const float Top=54+36*I;
        const double V=Tune.*S.value;
        if(I==Row) DrawRect(FLinearColor(.115f,.18f,.18f),X+8*K,Y+(Top-4)*K,402*K,33*K);
        Text(ANSI_TO_TCHAR(S.label),20,Top,I==Row ? Lime : White);
        DrawRect(FLinearColor(.16f,.22f,.25f),X+248*K,Y+(Top+9)*K,93*K,4*K);
        DrawRect(I==Row ? Lime : White,X+248*K,Y+(Top+9)*K,93*K*(V-S.min)/(S.max-S.min),4*K);
        const double Display=Chaos && I>=3 ? V*100/(RivWay::Tuning{}.*S.value) : V;
        Text(FString::Printf(TEXT("%g"),Display),359,Top,White);
    }
    Text(TEXT("UP / DOWN   Select       LEFT / RIGHT   Adjust"),20,H-57,White,.85f);
    Text(TEXT("BACKSPACE   Defaults                F5   Close"),20,H-32,Lime,.85f);
}
