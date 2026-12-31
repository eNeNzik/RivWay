#include "RivPlantedLand.h"
#include "PadGameMode.h"
#include "Graphics.h"
#include "Wildland.h"
#include "PlantFrame.h"
#include "GroundPlans.h"
#include "Async/ParallelFor.h"
#include "Async/Async.h"
#include "Ridge.h"
#include "RivSceneryGroup.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "RivLinearTexture.h"
#include "CanopyShade.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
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
        auto* Table=RivTextures::Linear(Line,Height,PF_FloatRGBA,Pixels,TF_Nearest);
        Surface.Empty();
        return Table;
    }
};
}

struct FRivCanopy
{
    struct FTile
    {
        RivWay::Canopy::Window Frame{0.,0.};
        TArray<uint8> Pixels;
        int Live=0;
        double Time=0.;
    };
    TSharedRef<RivWay::Canopy::Field> Trees=MakeShared<RivWay::Canopy::Field>();
    TFuture<FTile> Pending;
    RivWay::Canopy::Window Last{0.,0.};
    int Count=-1;
    TWeakObjectPtr<UTexture2D> Map;
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Receivers;
    bool Audit=FParse::Param(FCommandLine::Get(),TEXT("RivWayLightAudit"));
};

void ARivPad::RegisterCrowns(int32 Model,const TArray<FTransform>& Instances)
{
    if(!CanopyField) return;
    const double Radius=RivWay::Botany::Radius(RivWay::Prefab(Model)).leaves;
    if(Radius<=0.) return;
    if(CanopyField->Pending.IsValid()) CanopyField->Pending.Consume();
    for(const auto& Pose:Instances)
    {
        const FVector Scale=Pose.GetScale3D().GetAbs();
        const FVector At=Pose.GetLocation()*.01;
        CanopyField->Trees->Plant(float(At.X),float(At.Y),float(Radius*FMath::Sqrt(Scale.X*Scale.Y)));
    }
}

void ARivPad::UpdateCanopy(const FVector& Eye)
{
    if(!CanopyField) return;
    using namespace RivWay::Canopy;
    auto& Plot=*CanopyField;
    const Window Here(Eye.X*.01,Eye.Y*.01);
    if(Plot.Pending.IsValid() && !Plot.Pending.IsReady()) return;
    if(!Plot.Pending.IsValid())
    {
        if(Here==Plot.Last && Plot.Count==Plot.Trees->count && Plot.Map.IsValid()) return;
        // Only plain spatial bins cross to the worker. The 30 m guard band
        // leaves room for the car to move while a tile is being generated.
        Plot.Pending=Async(EAsyncExecution::ThreadPool,[Trees=Plot.Trees,Here]()
        {
            const double Start=FPlatformTime::Seconds();
            FRivCanopy::FTile Tile;
            Tile.Frame=Here;
            Tile.Pixels.SetNumUninitialized(Size*Size);
            Tile.Live=Trees->Draw(Here,Tile.Pixels.GetData());
            Tile.Time=FPlatformTime::Seconds()-Start;
            return Tile;
        });
        return;
    }
    auto Tile=Plot.Pending.Consume();
    if(FMath::Abs(Tile.Frame.x-Here.x)>Step || FMath::Abs(Tile.Frame.y-Here.y)>Step) return;
    const double Start=FPlatformTime::Seconds();
    auto& Pixels=Tile.Pixels;
    // The render queue owns each upload until the copy finishes. Keep a
    // single transient texture bound to terrain, road cuts and ground cover.
    auto* Texture=Plot.Map.Get();
    if(!Texture)
    {
        Texture=RivTextures::Linear(Size,Size,PF_G8,Pixels,TF_Bilinear);
        if(!Texture) return;
        Plot.Map=Texture;
    }
    else
    {
        static const FUpdateTextureRegion2D Whole(0,0,0,0,Size,Size);
        // UE copies the cleanup callback when it queues the render command.
        // Keep one allocation across those copies so SrcData stays valid.
        const auto Upload=MakeShared<TArray<uint8>,ESPMode::ThreadSafe>(MoveTemp(Pixels));
        Texture->UpdateTextureRegions(0,1,&Whole,Size,1,Upload->GetData(),
            [Upload](uint8* Data,const FUpdateTextureRegion2D*)
            {
                check(Data==Upload->GetData());
                (void)Upload;
            });
    }
    const FLinearColor Projection(float(Tile.Frame.x)*Pitch,float(Tile.Frame.y)*Pitch,1.f/Span);
    for(auto& Weak:Plot.Receivers) if(auto* Material=Weak.Get())
    {
        if(Plot.Count<0) Material->SetTextureParameterValue(TEXT("CrownShade"),Texture);
        Material->SetVectorParameterValue(TEXT("ShadeFrame"),Projection);
    }
    Plot.Count=Plot.Trees->count;
    Plot.Last=Tile.Frame;
    if(Plot.Audit)
        UE_LOG(LogTemp,Display,TEXT("RivWay canopy | total=%d local=%d surfaces=%d worker=%.3f ms=%.3f"),
            Plot.Count,Tile.Live,Plot.Receivers.Num(),Tile.Time*1000.,(FPlatformTime::Seconds()-Start)*1000.);
}

void ARivPad::BindYards(UMaterialInstanceDynamic* Material)
{
    if(FApp::CanEverRender() && !FParse::Param(FCommandLine::Get(),TEXT("RivWayNoCanopyShade")))
    {
        if(!CanopyField) CanopyField=MakeShared<FRivCanopy>();
        CanopyField->Receivers.AddUnique(Material);
        CanopyField->Count=-1;
    }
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
        auto* Atlas=RivTextures::Linear(Ground::Stride,Rows,PF_FloatRGBA,Data,TF_Nearest);
        if(!Atlas) return;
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
