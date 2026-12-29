#pragma once
#include "CoreMinimal.h"
#include "BreezeModel.h"
#include "ProceduralMeshComponent.h"

namespace RivFlight
{
// Positions enter in metres. One dynamic buffer contains all the folded
// wings, tails and windblown material. Grow in blocks, reuse between ticks.
struct FBatch
{
    TArray<FVector> Points;
    TArray<FVector2D> UV;
    TArray<FColor> Tint;
    UProceduralMeshComponent* Mesh=nullptr;
    int Used=0,Capacity=0;
    bool Drawing=false;

    void Init(AActor* Owner,UMaterialInterface* Coating)
    {
        if(!Coating) return;
        Mesh=NewObject<UProceduralMeshComponent>(Owner);
        Owner->AddInstanceComponent(Mesh);
        Mesh->SetupAttachment(Owner->GetRootComponent());
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetMaterial(0,Coating);
        Mesh->SetVisibility(false);
        Mesh->RegisterComponent();
    }

    void Face(FVector A,FVector B,FVector C,FVector D,FColor Color,int Type=0)
    {
        if(!Mesh || !Color.A) return;
        if(Used==Points.Num())
        {
            Points.AddUninitialized(256);
            UV.AddUninitialized(256);
            Tint.AddUninitialized(256);
        }
        const int I=Used;
        Used+=4;
        Points[I]=A*100.; Points[I+1]=B*100.; Points[I+2]=C*100.; Points[I+3]=D*100.;
        const double Start=Type*2.;
        UV[I]={Start,0}; UV[I+1]={Start+.9999,0};
        UV[I+2]={Start+.9999,1}; UV[I+3]={Start,1};
        for(int J=0;J<4;++J) Tint[I+J]=Color;
    }

    void Upload()
    {
        if(!Mesh) return;
        if(Drawing!=(Used!=0)) { Drawing=Used!=0; Mesh->SetVisibility(Drawing); }
        if(!Used) return;
        for(int I=Used;I<Points.Num();++I)
        {
            Points[I]=Points[0];
            UV[I]=FVector2D::ZeroVector;
            Tint[I]=FColor::Transparent;
        }
        if(Capacity!=Points.Num())
        {
            Capacity=Points.Num();
            TArray<int32> Faces;
            Faces.Reserve(Capacity*3/2);
            for(int I=0;I<Capacity;I+=4) Faces.Append({I,I+1,I+2,I,I+2,I+3});
            Mesh->CreateMeshSection(0,Points,Faces,{},UV,Tint,{},false);
        }
        else Mesh->UpdateMeshSection(0,Points,{},UV,Tint,{});
        Used=0;
    }
};

inline FColor Gradation(FColor Tone,double Energy)
{
    auto Light=[&](uint8 Value){ return uint8(FMath::Clamp(Value*Energy,0.,255.)); };
    return FColor(Light(Tone.R),Light(Tone.G),Light(Tone.B),Tone.A);
}

struct FGlider
{
    RivWay::Breeze::Bird Kind=RivWay::Breeze::Bird::Rook;
    FVector Origin{},Heading{};
    double Offset=0,Scale=1,Age=0,Life=0,Clearance=0,Climb=0,Probe=0;

    void Pose(FBatch& Batch,const FVector& Centre,const FVector& Direction,double Time,double Alpha) const
    {
        using namespace RivWay::Breeze;
        const bool Gull=Kind==Bird::Gull,Hawk=Kind==Bird::Hawk,Swift=Kind==Bird::Swift;
        const auto Form=Shape(Kind);
        const double Body=Form.length*Scale,Span=Form.span*.5*Scale;
        const FVector Forward=Direction.GetSafeNormal();
        const double Bank=.23*std::cos(Time*1.15+Offset);
        const FVector Level=(FVector::UpVector^Forward).GetSafeNormal();
        const FVector Right=Level*std::cos(Bank)+(Forward^Level)*std::sin(Bank);
        const FVector Up=Forward^Right;
        const double Stroke=Time*TWO_PI*Form.beat+Offset;
        const double Wave=std::sin(1.91*Time+.37*Offset);
        const double Active=RivWay::Smooth((Wave+1.-Form.glide*2.)*2.37);
        const double Root=.09+Active*.61*std::sin(Stroke);
        const double Wrist=Root-.156-Active*.41*std::cos(Stroke-.18);
        const uint8 Opacity=uint8(255.*RivWay::Limit(Alpha,0.,1.));
        const auto Colour=[&](int R,int G,int B){ return FColor(uint8(R),uint8(G),uint8(B),Opacity); };
        const FColor Mantle=Gull ? Colour(158,169,179) : Hawk ? Colour(122,84,57) :
                            Swift ? Colour(79,73,69) : Colour(39,42,47);
        const FColor Breast=Gull ? Colour(241,236,217) : Hawk ? Colour(173,129,81) : Gradation(Mantle,1.34);
        const FColor Tips=Gull ? Colour(42,48,55) : Gradation(Mantle,.65);
        const FColor Bill=Gull ? Colour(222,165,62) : Hawk ? Colour(146,112,65) : Tips;
        // Streamlined cross sections from tail mount to beak.
        struct Station { double X,R,Z; };
        constexpr Station Ribs[]={{-.31,.026,.022},{-.135,.103,.002},{.081,.126,0},
                                  {.221,.079,.046},{.28,.093,.077},{.35,.052,.082},{.46,.007,.06}};
        constexpr int N=6;
        FVector Previous[N]{};
        for(int I=0;I<int(std::size(Ribs));++I)
        {
            const auto& Ring=Ribs[I];
            FVector Loop[N];
            for(int J=0;J<N;++J)
            {
                const double A=J*TWO_PI/N;
                Loop[J]=Centre+(Forward*Ring.X+Up*Ring.Z+
                    (Right*std::cos(A)+Up*std::sin(A))*Ring.R*(Swift ? .74 : .91))*Body;
            }
            for(int J=0;J<N;++J)
            {
                const int K=(J+1)%N;
                if(I>0) Batch.Face(Previous[J],Loop[J],Loop[K],Previous[K],
                                   I==6 ? Bill : J>=N/2 || (Gull && I>3) ? Breast : Mantle);
            }
            for(int J=0;J<N;++J) Previous[J]=Loop[J];
        }
        for(double Side:{-1.,1.})
        {
            const FVector Out=Right*Side;
            const double Rake=Swift ? .42 : Gull ? .195 : .132;
            const FVector Joint=Centre+Up*(Body*.039)+Out*(Body*.042);
            const FVector Elbow=Joint+(Out*std::cos(Root)+Up*std::sin(Root)+Forward*.063)*(Span*.44);
            const FVector Tip=(Out*std::cos(Wrist)+Up*std::sin(Wrist)-Forward*Rake)*Span*.52;
            const double Depth=Body*(Hawk ? .41 : Swift ? .26 : .339);
            const auto A=Joint+Forward*Depth*.41,B=Joint-Forward*Depth*.71;
            const auto C=Elbow+Forward*Depth*.46,D=Elbow-Forward*Depth*.54;
            const auto Crest=Elbow+Tip*.48+Forward*Depth*.27;
            const auto Rear=Elbow+Tip*.51-Forward*Depth*(Hawk ? .68 : .46);
            Batch.Face(A,C,D,B,Gradation(Mantle,1.13));
            Batch.Face(C,Crest,Rear,D,Mantle);
            // Fingered outer primaries fan on the downbeat. A swift has
            // pointed, swept tips, while a hawk exposes a much wider fan.
            const int Count=Swift ? 3 : Hawk ? 8 : 6;
            for(int K=0;K<Count;++K)
            {
                const double T=double(K)/Count,U=double(K+1)/Count;
                const auto P=FMath::Lerp(Crest,Rear,T);
                const auto Q=FMath::Lerp(Crest,Rear,U);
                const auto End=Elbow+Tip*(1.06-(Hawk ? .21 : .38)*T*T)+
                    Forward*Depth*((Hawk ? .32 : .16)-T*(Hawk ? 1.19 : .56))+
                    Up*(Active*Depth*.064*std::sin(Stroke-.45*K));
                Batch.Face(P,End,End+(Q-P)*.61,Q,K<Count-2 ? Tips : Mantle);
            }
            const auto Base=Centre-Forward*Body*.204;
            const auto Fork=Base-Forward*Body*(Swift ? .49 : .348);
            Batch.Face(Base,Base+Out*Body*.061,Fork+Out*Body*(Hawk ? .20 : .144),
                       Fork+Forward*Body*(Swift ? .284 : -.024),Tips);
        }
    }
};
}
