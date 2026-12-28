#include "Terrain.h"
#include "RivText.h"
#include "Camera/CameraActor.h"
#include "Engine/Texture2D.h"
#include "Async/ParallelFor.h"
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

void APadHud::UpdateFlight(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::F4))
    {
        bMap=bTuning=false;
        if(FlightCamera)
        {
            PlayerOwner->SetViewTarget(PlayerOwner->GetPawn());
            FlightCamera->Destroy();
            FlightCamera=nullptr;
            return;
        }
        FVector Pos;
        FRotator Rot;
        PlayerOwner->GetPlayerViewPoint(Pos,Rot);
        Rot.Roll=0;
        FlightCamera=GetWorld()->SpawnActor<ACameraActor>(Pos,Rot);
        if(FlightCamera) PlayerOwner->SetViewTarget(FlightCamera);
    }
    if(!FlightCamera || bMap) return;
    const int Steps=int(PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollUp))
        -int(PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollDown));
    FlightSpeed=FMath::Clamp(FlightSpeed*FMath::Pow(1.4f,float(Steps)),1.f,1500.f);
    float Dx=0,Dy=0;
    PlayerOwner->GetInputMouseDelta(Dx,Dy);
    FRotator R=FlightCamera->GetActorRotation();
    R.Yaw+=Dx*.15;
    R.Pitch=FMath::Clamp(R.Pitch+Dy*.15,-89.,89.);
    auto Axis=[this](FKey Positive,FKey Negative) {
        return int(PlayerOwner->IsInputKeyDown(Positive))-int(PlayerOwner->IsInputKeyDown(Negative));
    };
    const bool Up=PlayerOwner->IsInputKeyDown(EKeys::SpaceBar) || PlayerOwner->IsInputKeyDown(EKeys::E);
    const bool Down=PlayerOwner->IsInputKeyDown(EKeys::LeftShift) ||
        PlayerOwner->IsInputKeyDown(EKeys::RightShift) || PlayerOwner->IsInputKeyDown(EKeys::Q);
    // Give explicit altitude input priority over camera pitch when flying forward.
    const FRotator Level(0,R.Yaw,0);
    const FVector Forward=(Up || Down) ? Level.Vector() : R.Vector();
    const FVector Move=Forward*Axis(EKeys::W,EKeys::S)
        +Level.RotateVector(FVector::RightVector)*Axis(EKeys::D,EKeys::A)
        +FVector::UpVector*(int(Up)-int(Down));
    FlightCamera->SetActorLocationAndRotation(FlightCamera->GetActorLocation()+
        Move.GetSafeNormal()*(100*FlightSpeed*Dt),R);
#endif
}

bool APadHud::HandlePanel(float Dt,bool Chaos,bool Guest)
{
    UpdateFlight(Dt);
    auto Press=[this](FKey Key){return PlayerOwner->WasInputKeyJustPressed(Key);};
    if(Press(EKeys::Escape))
    {
        if(!bMap && !bTuning && !GIsEditor) FPlatformMisc::RequestExit(false);
        bMap=bTuning=false;
        return false;
    }
    if(Press(EKeys::M)) { bMap=!bMap; bTuning=false; }
#if !UE_BUILD_SHIPPING
    if(!Flying() && Press(EKeys::F5)) { bTuning=!bTuning; bMap=false; Repeat=0; }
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
    if(bMap) { DrawIsland(); return; }
    if(Flying())
    {
        DrawRect(Ink,24,Canvas->SizeY-84,510,60);
        DrawText(FString::Printf(TEXT("F4   /   FREE CAMERA     %.1f m/s     ALT  %.0f m"),
            FlightSpeed,FlightCamera->GetActorLocation().Z*.01-RivWay::SeaLevel),
            Lime,40,Canvas->SizeY-76,GEngine->GetMediumFont(),1.15f);
        DrawText(TEXT("WASD  Move    Space  Up    Shift  Down    Wheel  Speed    M  Map    F4  Return"),
            White,40,Canvas->SizeY-51,GEngine->GetSmallFont(),1.f);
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

// Shaded relief from the playable height field. Cache the raster and draw
// the route overlay in screen space so secondary roads remain legible.
UTexture2D* APadHud::IslandTexture()
{
    using namespace RivWay;
    constexpr int W=768,H=512;
    if(!IslandMap)
    {
        TArray<float> Heights;
        Heights.SetNumUninitialized(W*H);
        ParallelFor(H,[&](int Row) {
            for(int Col=0;Col<W;++Col)
            {
                const auto P=MapPosition(2*Col,2*Row);
                const double Hill=TunnelRelief(P);
                double Z=TerrainVertex(P);
                if(Hill>0) Z=std::max(Z,Elevation(P)+Hill-2.3);
                Heights[Row*W+Col]=Z;
            }
        });
        TArray<FColor> Pixels;
        Pixels.SetNumUninitialized(W*H);
        ParallelFor(H,[&](int Row) {
            for(int Col=0;Col<W;++Col)
            {
                const Point P=MapPosition(Col*2,Row*2);
                const int I=Row*W+Col;
                const float Z=Heights[I];
                const float Dx=(Z-Heights[I-(Col>0)])/(Scale*2);
                const float Dy=(Z-Heights[I-(Row>0 ? W : 0)])/(Scale*2);
                const uint32 Grain=(uint32(I)*2654435761u)^(uint32(I*7+Row)*1597334677u);
                const float Texture=(float(Grain>>24)/255.f-.5f)*.18f;
                const float Shade=FMath::Clamp(.78f+Texture+.55f*(Dx+Dy),.23f,1.35f);
                const auto Color=TerrainColor(P,Z,0);
                auto Channel=[&](int C) { return uint8(FMath::Min(255.f,(C&255)*Shade)); };
                FColor Pixel(Channel(Color>>16),Channel(Color>>8),Channel(Color));
                if(Z<SeaLevel)
                {
                    const double Distance=Nearest(P,-1,true).distance;
                    const double Foam=RivWay::Smooth((132-Distance)/129);
                    Pixel=FColor(4+Foam*26,29+Foam*132,38+Foam*139);
                }
                else if((LakeDistance(P)<LakeRadius+120. && Z<LakeLevel) ||
                        (RiverDistance(P)<162. && Z<RiverLevel(P)))
                {
                    const double Depth=RivWay::Smooth((LakeDistance(P)-420)/672);
                    Pixel=FColor(5+Depth*7,48+Depth*67,67+Depth*70);
                }
                Pixels[I]=Pixel;
            }
        });
        IslandMap=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8,NAME_None,
            TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*sizeof(FColor)));
        IslandMap->UpdateResource();
    }
    return IslandMap;
}
void APadHud::DrawIsland()
{
    using namespace RivWay;
    IslandTexture();
    const float K=FMath::Min(Canvas->SizeX/1536.f,Canvas->SizeY/1024.f);
    const float X=(Canvas->SizeX-1536*K)*.5f,Y=(Canvas->SizeY-1024*K)*.5f;
    const FLinearColor White=FLinearColor::White,Ink(.003f,.012f,.018f);
    DrawRect(Ink,0,0,Canvas->SizeX,Canvas->SizeY);
    DrawTextureSimple(IslandMap,X,Y,2*K);
    auto Project=[=](Point P) {
        const auto Q=Plan(P);
        return FVector2D(X+K*Q.x,Y+K*Q.y);
    };
    const auto& Network=Roads();
    for(int Layer=0;Layer<4;++Layer)
    {
        const bool Highway=Layer>=2;
        const bool Edge=Layer%2==0;
        for(int I=0;I<int(Network.size());)
        {
            const auto& S=Network[I];
            int J=I;
            while(J+1<int(Network.size()) && J<I+4 && Network[J+1].route==S.route && Network[J+1].kind==S.kind) ++J;
            if((S.main() && S.kind!=RoadKind::Ramp)==Highway)
            {
                const auto A=Project(S.a),B=Project(Network[J].b);
                const auto Paint=S.tunnel() ? FLinearColor(1,.43f,.06f) :
                    (S.bridge() ? FLinearColor(.32f,.86f,1.f) : White);
                const float Width=(Highway?9:3.7f)+(Edge?4:0);
                DrawLine(A.X,A.Y,B.X,B.Y,Edge?Ink:Paint,K*Width);
            }
            I=J+1;
        }
    }
    auto Label=[&](const TCHAR* Name,float Cx,float Cy,float Size=1.f)
    {
        UFont* Font=GEngine->GetMediumFont();
        float Width,Height;
        const float Zoom=1.7f*Size*K;
        GetTextSize(Name,Width,Height,Font,Zoom);
        const float Left=X+Cx*K-Width*.5f,Top=Y+Cy*K-Height*.5f;
        for(int Side:{-1,1})
        {
            DrawText(Name,Ink,Left+Side,Top-1,Font,Zoom);
            DrawText(Name,Ink,Left+Side,Top+2,Font,Zoom);
        }
        DrawText(Name,White,Left,Top,Font,Zoom);
    };
    Label(TEXT("RIVWAY"),106,38,1.45f);
    Label(RIV_TEXT("ОЗЕРО ЛУНА"),421,147,.84f);
    Label(RIV_TEXT("СРІБНІ ГОРИ"),197,348);
    Label(RIV_TEXT("ЗМІЇНИЙ"),463,378,.77f);
    Label(RIV_TEXT("ПЕРЕВАЛ"),463,402,.77f);
    Label(RIV_TEXT("ЧЕРВОНИЙ КАНЬЙОН"),741,223);
    Label(RIV_TEXT("ПУСТЕЛЯ"),1224,270,1.2f);
    Label(RIV_TEXT("ФЕРМИ"),1160,580,1.1f);
    Label(RIV_TEXT("ХВОЙНИЙ ЛІС"),423,603);
    Label(RIV_TEXT("ПЕРЕДМІСТЯ"),770,680,.9f);
    Label(RIV_TEXT("УЗБЕРЕЖЖЯ"),720,877);
    const AActor* Focus=Flying() ? static_cast<AActor*>(FlightCamera.Get()) : PlayerOwner->GetPawn();
    const auto Location=Focus->GetActorLocation();
    const auto At=Project({Location.X*.01,Location.Y*.01});
    const FVector Facing=FRotator(0,Focus->GetActorRotation().Yaw,0).Vector();
    const FVector2D Forward(Facing.X,Facing.Y),Right(-Facing.Y,Facing.X);
    for(int Side:{-1,1})
    {
        const auto Tip=At+Forward*14,Base=At-Forward*8+Right*(Side*10);
        DrawLine(Tip.X,Tip.Y,Base.X,Base.Y,Ink,11);
        DrawLine(Tip.X,Tip.Y,Base.X,Base.Y,FLinearColor(1,.12f,.01f),6);
    }
    auto Key=[&](float Left,FLinearColor Color,float Width,const TCHAR* Text)
    {
        DrawLine(X+Left*K,Y+970*K,X+(Left+55)*K,Y+970*K,Color,Width*K);
        DrawText(Text,White,X+(Left+72)*K,Y+953*K,GEngine->GetMediumFont(),1.45f*K);
    };
    Key(40,White,9,RIV_TEXT("Головні дороги"));
    Key(351,White,3.7f,RIV_TEXT("Інші дороги"));
    Key(615,FLinearColor(.32f,.86f,1.f),8,RIV_TEXT("Мости"));
    Key(832,FLinearColor(1,.43f,.06f),8,RIV_TEXT("Тунелі"));
    DrawText(RivText::Format(TEXT("%.0f м      M   Закрити"),Location.Z*.01-SeaLevel),
        White,X+1220*K,Y+953*K,GEngine->GetMediumFont(),1.45f*K);
}
