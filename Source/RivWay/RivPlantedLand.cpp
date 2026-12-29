#include "RivPlantedLand.h"
#include "PadGameMode.h"
#include "Graphics.h"
#include "Wildland.h"
#include "PlantFrame.h"
#include "GroundPlans.h"
#include "Async/ParallelFor.h"
#include "Ridge.h"
#include "RivSceneryGroup.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "RenderUtils.h"

namespace
{
using RivWay::Scatter;
using RivWay::Understory::Type;
using RivWay::Understory::Peg;
using RivWay::Understory::Plot;

constexpr int32 Line=4096;
constexpr int32 Parameters=9;

struct FPlantBatch
{
    TArray<FTransform> Poses;
    TArray<float> Custom;
};

struct FRivSeeds
{
    RivWay::LayoutSettings Settings;
    TArray<FBox> Clearings;
};

struct FRivSurvey
{
    TArray<FFloat16Color> Surface;
    TArray<FPlantBatch> Patches;
    TArray<TArray<FTransform>> Stands;
    TArray<uint32> Soils;

    int32 FirstRow=0;
    FRivSurvey()
    {
        Patches.SetNum(int(Type::Count));
        Stands.SetNum(int(RivWay::Prefab::Count));
    }

    void Strip(int32 Start,int32 End)
    {
        FirstRow=Start;
        Soils.SetNumZeroed(1281*(End-Start+1));
        Surface.Reserve(7910*(End-Start));
    }

    void Collect(FRivSurvey&& Other)
    {
        // The atlas address on every instance is relative to its local
        // strip. Applying one integer offset preserves exact texel indices.
        const int32 Base=Surface.Num();
        Surface.Append(MoveTemp(Other.Surface));
        for(int32 K=0;K<Patches.Num();++K)
        {
            auto& Source=Other.Patches[K];
            for(int32 I=0;I<Source.Custom.Num();I+=Parameters) Source.Custom[I]+=float(Base);
            Patches[K].Poses.Append(MoveTemp(Source.Poses));
            Patches[K].Custom.Append(MoveTemp(Source.Custom));
        }
        for(int32 K=0;K<Stands.Num();++K)
            Stands[K].Append(MoveTemp(Other.Stands[K]));
    }

    void Plant(const RivWay::Placement& P,const FRivSeeds& Seeds)
    {
        auto Pose=RivScenery::SocketTransform(P);
        for(const auto& Box:Seeds.Clearings) if(Box.IsInsideOrOn(Pose.GetLocation())) return;
        Stands[int(P.model)].Add(MoveTemp(Pose));
    }

    // Store a shared soil sample at each field corner. An integer RGB
    // fits exactly in a float. Vertices unpack it before interpolation.
    float Colour(const Peg& Corner,bool Field)
    {
        using namespace RivWay;
        const auto P=Corner.p;
        auto Sample=[&]() {
            const double R=Grid*.5;
            const double EW=Ground({P.x+R,P.y})-Ground({P.x-R,P.y});
            const double NS=Ground({P.x,P.y+R})-Ground({P.x,P.y-R});
            const double D=EW*EW+NS*NS;
            return TerrainColor(P,Corner.z,std::sqrt(D/(D+Grid*Grid)));
        };
        if(!Field) return float(Sample());
        const int32 I=FMath::RoundToInt(P.x/Grid)+640,J=FMath::RoundToInt(P.y/Grid)-FirstRow;
        uint32& RGB=Soils[I+J*1281];
        if(!RGB) RGB=Sample();
        return float(RGB);
    }

    void Sow(const Plot& Tile,const FRivSeeds& Seeds,bool Field)
    {
        const Peg Centre=Tile.Root(.5,.5);
        const auto Origin=FVector(Centre.p.x,Centre.p.y,Centre.z);
        const FVector World=Origin*100.;
        for(const auto& Box:Seeds.Clearings) if(Box.IsInsideOrOn(World)) return;
        Scatter Vary(Seeds.Settings.seed+12973u,uint32(int(Centre.p.x+14000.))*34183u+uint32(int(Centre.p.y+15000.)));
        if(Seeds.Settings.density<1. && Vary.noise()>Seeds.Settings.density) return;
        // Rotate plantings at right angles to break up repetition. Crop
        // furrows remain aligned across neighbouring plots. Reverse the
        // left-hand bank to retain the same orientation above both lanes.
        const int Turns=!Field ? 0 : Tile.type==Type::Orchard || Tile.type==Type::Barley ?
            int(Vary.noise()*2)*2 : int(Vary.noise()*4);
        const RivWay::Understory::PlantFrame Frame(Tile,Turns);
        auto Index=[&](int X,int Y) { return Frame.Index(X,Y); };
        auto Delta=[&](int X,int Y) {
            const auto& Q=Tile.v[Index(X,Y)];
            return FVector(Q.p.x,Q.p.y,Q.z)-Origin;
        };
        const auto Start=Delta(0,0);
        const auto End=Delta(Tile.nx,Tile.ny);
        const auto Bias=Delta(Tile.nx,0)-Delta(0,Tile.ny);
        const auto Span=(End-Start+Bias)*.5,Out=(End-Start-Bias)*.5;
        if(Span.SizeSquared()<.000001 || Out.SizeSquared()<.000001) return;
        const auto Basis=FRotationMatrix::MakeFromXY(Span,Out).ToQuat();
        const bool Narrow=Tile.type>=Type::Verge;
        const double W=Narrow ? 12. : 16.,H=Narrow ? 3.5 : 16.;
        auto& Batch=Patches[int(Tile.type)];
        Batch.Poses.Emplace(Basis,World,FVector(Span.Size()/W,Out.Size()/H,1.));
        // Only plots touching an active directory tile need the second
        // lookup. Cover every knot, including warped strips at corners.
        double East=8.01,North=8.01;
        if(!Field) for(int K=0;K<Tile.Size();++K)
        {
            const auto Diff=Tile.v[K].p-Centre.p;
            East=FMath::Max(East,std::abs(Diff.x));
            North=FMath::Max(North,std::abs(Diff.y));
        }
        const int32 YardFlag=RivWay::GroundPlans::Map().Near(Centre.p,East,North) ? 256 : 0;
        Batch.Custom.Append({float(Surface.Num()),float(Tile.nx+(Tile.ny<<4)+YardFlag),
                             float(Origin.X),float(Origin.Y),float(Origin.Z),
                             Colour(Tile.v[Index(0,0)],Field),Colour(Tile.v[Index(Tile.nx,0)],Field),
                             Colour(Tile.v[Index(0,Tile.ny)],Field),Colour(Tile.v[Index(Tile.nx,Tile.ny)],Field)});
        for(int J=0;J<=Tile.ny;++J)
        for(int I=0;I<=Tile.nx;++I)
        {
            const auto Local=Delta(I,J);
            const double Mask=Frame.Weight(I,J);
            Surface.Emplace(FLinearColor(float(Local.X),float(Local.Y),float(Local.Z),float(Mask)));
        }
    }

    UTexture2D* Texture()
    {
        const int32 Height=FMath::DivideAndRoundUp(Surface.Num(),Line);
        if(!ensure(Height>0 && Height<=Line)) return nullptr;
        Surface.SetNumZeroed(Height*Line);
        const TConstArrayView64<uint8> Pixels(reinterpret_cast<const uint8*>(Surface.GetData()),
                                              int64(Surface.Num())*sizeof(FFloat16Color));
        auto* Table=UTexture2D::CreateTransient(Line,Height,PF_FloatRGBA,NAME_None,Pixels);
        if(!Table) return nullptr;
        Table->SRGB=false;
        Table->NeverStream=true;
        Table->Filter=TF_Nearest;
        Table->AddressX=TA_Clamp;
        Table->AddressY=TA_Clamp;
        Table->UpdateResource();
        Surface.Empty();
        return Table;
    }
};
}

void ARivPad::BindYards(UMaterialInstanceDynamic* Material)
{
    using RivWay::GroundPlans::Ground;
    if(!YardAtlas.IsValid())
    {
        const auto& Plan=RivWay::GroundPlans::Map();
        TArray<FFloat16Color> Pixels;
        Pixels.SetNumZeroed(Ground::Directory);
        const int32 Count=Plan.Write([&](int Index,double R,double G,double B,double A) {
            const FFloat16Color Value{FLinearColor(float(R),float(G),float(B),float(A))};
            if(Index<Ground::Directory) Pixels[Index]=Value;
            else Pixels.Add(Value);
        });
        const int32 Rows=FMath::DivideAndRoundUp(Count,Ground::Stride);
        if(!ensure(Count==Pixels.Num() && Rows<2048)) return;
        Pixels.SetNumZeroed(Rows*Ground::Stride);
        const TConstArrayView64<uint8> Data(reinterpret_cast<const uint8*>(Pixels.GetData()),
                                             int64(Pixels.Num())*sizeof(FFloat16Color));
        auto* Atlas=UTexture2D::CreateTransient(Ground::Stride,Rows,PF_FloatRGBA,NAME_None,Data);
        if(!Atlas) return;
        Atlas->SRGB=false;
        Atlas->NeverStream=true;
        Atlas->Filter=TF_Nearest;
        Atlas->AddressX=Atlas->AddressY=TA_Clamp;
        Atlas->UpdateResource();
        YardAtlas=Atlas;
    }
    Material->SetTextureParameterValue(TEXT("YardPlan"),YardAtlas.Get());
    Material->SetScalarParameterValue(TEXT("YardsEnabled"),1.f);
}

void FRivPlantedLand::Build(ARivPad& Pad,float WindStrength,bool Source)
{
    using namespace RivWay::Understory;
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Sward.M_Sward"));
    if(!Base || Pad.PlantDensity<=0) return;
    const auto Start=FPlatformTime::Seconds();
    const FRivSeeds Seeds{{uint32(Pad.ScenerySeed),FMath::Clamp(Pad.PlantDensity,0.f,2.f)},Pad.Clearings};
    // Only CPU geometry and the read-only planting plan enter the workers.
    // Merge in map order so worker scheduling cannot change random variation,
    // HISM indices, or colours at a shared meadow edge.
    constexpr int32 Strips=14;
    TArray<FRivSurvey> Fields;
    Fields.SetNum(Strips);
    ParallelFor(Strips,[&](int32 K)
    {
        const int32 StartRow=-640+K*64;
        FRivSurvey& Field=Fields[K];
        Field.Strip(StartRow,StartRow+64);
        auto Plant=[&](const RivWay::Placement& P) { Field.Plant(P,Seeds); };
        Hills([&](const Plot& P){
            Field.Sow(P,Seeds,true);
            RivWay::Wildland::Patch(P,Seeds.Settings).Grow(Plant);
        },StartRow,StartRow+64);
        Field.Soils.Empty();
    });
    FRivSurvey Survey;
    int32 Capacity=0;
    for(const auto& Field:Fields) Capacity+=Field.Surface.Num();
    Survey.Surface.Reserve(Capacity+1900*1024);
    for(auto& Field:Fields) Survey.Collect(MoveTemp(Field));
    Fields.Empty();
    auto Plant=[&](const RivWay::Placement& P) { Survey.Plant(P,Seeds); };
    Shoulders([&](const Plot& P){ Survey.Sow(P,Seeds,false); });
    RivWay::Ridge::Mantles([&](const Plot& P,int,bool Portal){
        Survey.Sow(P,Seeds,false);
        RivWay::Ridge::Grow(P,Portal,Seeds.Settings,Plant);
    });
    const int32 Pegs=Survey.Surface.Num();
    if(!Pegs) return;
    auto* Atlas=Survey.Texture();
    if(!Atlas) return;
    auto* Mat=UMaterialInstanceDynamic::Create(Base,&Pad);
    Mat->SetTextureParameterValue(TEXT("PlantSurvey"),Atlas);
    Pad.BindYards(Mat);
    Mat->SetScalarParameterValue(TEXT("WindStrength"),WindStrength);
    Pad.BindFoliageWind(Mat);
    const auto Planted=FPlatformTime::Seconds();
    int32 Count=0,Missing=0;
    for(int I=0;I<int(Type::Count);++I)
    {
        auto& Batch=Survey.Patches[I];
        if(!Batch.Poses.Num()) continue;
        const FString Name(ANSI_TO_TCHAR(Names[I]));
        const auto Key=FName(*Name);
        UStaticMesh* Model=Pad.PrefabOverrides.FindRef(Key);
        if(!Model)
        {
            const FString Path=FString::Printf(TEXT("/Game/World/Cover/SM_%s.SM_%s"),*Name,*Name);
            Model=LoadObject<UStaticMesh>(nullptr,*Path);
        }
        if(!Model) { ++Missing; continue; }
        auto* Parts=NewObject<UHierarchicalInstancedStaticMeshComponent>(&Pad);
        Parts->CreationMethod=EComponentCreationMethod::UserConstructionScript;
        Parts->ComponentTags.Add(TEXT("GroundFlora"));
        Parts->ComponentTags.Add(Key);
        Parts->SetupAttachment(Pad.GetRootComponent());
        Parts->SetMobility(EComponentMobility::Static);
        Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Parts->SetGenerateOverlapEvents(false);
        Parts->SetCanEverAffectNavigation(false);
        Parts->SetHiddenInSceneCapture(true);
        Parts->InstancingRandomSeed=int32((uint32(Pad.ScenerySeed)+uint32(I)*11779u)|1u);
        Parts->SetForceDisableNanite(!(Source && Model->HasValidNaniteData()));
        Parts->SetStaticMesh(Model);
        Parts->SetMaterial(0,Mat);
        Parts->SetEvaluateWorldPositionOffset(true);
        Parts->SetWorldPositionOffsetDisableDistance(0);
        Parts->SetCastShadow(false);
        Parts->SetBoundsScale(1.32f);
        Parts->SetCullDistances(0,0);
        Parts->SetNumCustomDataFloats(Parameters);
        Parts->bAutoRebuildTreeOnInstanceChanges=false;
        Parts->AddInstances(Batch.Poses,false,false,false);
        const int32 Number=Parts->GetInstanceCount();
        // HISM declares only the single-instance overload. Fill the
        // base component's contiguous stream before building its tree.
        UInstancedStaticMeshComponent* Stream=Parts;
        const bool Valid=Number==Batch.Poses.Num() && Stream->SetCustomData(0,Number-1,Batch.Custom,false);
        if(!ensure(Valid))
        {
            ++Missing;
            Parts->DestroyComponent();
            continue;
        }
        Parts->bAutoRebuildTreeOnInstanceChanges=true;
        Parts->BuildTreeIfOutdated(false,true);
        Parts->RegisterComponent();
        Count+=Number;
        Groups.Add(Parts);
        Batch=FPlantBatch{};
    }
    RivScenery::FBreeze Breeze;
    int32 Accents=0;
    for(int32 I=0;I<Survey.Stands.Num();++I)
    {
        auto& Batch=Survey.Stands[I];
        if(!Batch.Num()) continue;
        auto* Group=RivScenery::Place(Pad,RivWay::Prefab(I),Batch);
        if(!Group) { ++Missing; continue; }
        Group->ComponentTags.Add(TEXT("Wildland"));
        Breeze.Bind(Group,WindStrength);
        Stands.Add(Group);
        Accents+=Batch.Num();
        Batch.Empty();
    }
    UE_LOG(LogTemp,Display,TEXT("RivWay understory | types=%d plots=%d knots=%d missing=%d survey=%.2f register=%.2f accents=%d"),
        Groups.Num(),Count,Pegs,Missing,Planted-Start,FPlatformTime::Seconds()-Planted,Accents);
}

void FRivPlantedLand::Set(ARivPad& Pad,int Level,float WindStrength)
{
    const bool Draw=RivWay::Graphics::GroundCover(Level);
    const bool Source=Draw && UseNanite(GMaxRHIShaderPlatform);
    if(Draw && !Groups.Num()) Build(Pad,WindStrength,Source);
    for(const auto& Item:Groups)
    {
        auto* Parts=Item.Get();
        if(!Parts) continue;
        const bool Full=Source && Parts->GetStaticMesh() && Parts->GetStaticMesh()->HasValidNaniteData();
        Parts->SetVisibility(Draw);
        if(Draw && Parts->IsForceDisableNanite()==Full) Parts->SetForceDisableNanite(!Full);
    }
}
