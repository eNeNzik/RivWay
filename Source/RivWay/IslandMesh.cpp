#include "PadGameMode.h"
#include "Terrain.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
struct FIslandSection
{
    TArray<FVector> Positions,Normals;
    TArray<int32> Indices;

    void Triangle(FVector A,FVector B,FVector C)
    {
        const int32 I=Positions.Num();
        const FVector N=((C-A)^(B-A)).GetSafeNormal();
        Positions.Append({A*100,B*100,C*100});
        Normals.Append({N,N,N});
        Indices.Append({I,I+1,I+2});
    }
    void Strip(FVector A,FVector B,FVector C,FVector D)
    {
        Triangle(A,B,C);
        Triangle(A,C,D);
    }
};

FVector RoadVertex(RivWay::Point P,double Offset=0)
{
    return {P.x,P.y,RivWay::Elevation(P)+Offset};
}
}

void ARivPad::BuildSurface(UMaterialInterface* Base)
{
    using namespace RivWay;
    TMap<uint32,UMaterialInstanceDynamic*> Paint;
    TMap<uint32,FIslandSection> Sections;
    auto Flush=[&](bool Asphalt=false)
    {
        if(!Sections.Num()) return;
        auto* Tile=NewObject<UProceduralMeshComponent>(this);
        Tile->CreationMethod=EComponentCreationMethod::UserConstructionScript;
        Tile->SetupAttachment(GetRootComponent());
        Tile->SetMobility(EComponentMobility::Static);
        Tile->SetCanEverAffectNavigation(false);
        Tile->SetCastShadow(false);
        if(Asphalt)
        {
            Tile->bUseComplexAsSimpleCollision=true;
            Tile->SetCollisionProfileName(TEXT("BlockAll"));
        }
        else Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        int32 Index=0;
        for(auto& Entry:Sections)
        {
            const auto Color=Entry.Key;
            auto*& Mat=Paint.FindOrAdd(Color);
            if(!Mat)
            {
                Mat=UMaterialInstanceDynamic::Create(Base,this);
                Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(Color>>16,(Color>>8)&255,Color&255)));
            }
            const auto& Mesh=Entry.Value;
            Tile->CreateMeshSection(Index,Mesh.Positions,Mesh.Indices,Mesh.Normals,{},{},{},Asphalt);
            Tile->SetMaterial(Index++,Mat);
        }
        Tile->RegisterComponent();
        Sections.Reset();
    };

    // The tyre traces use exactly the same sloped triangles that are rendered.
    auto& Road=Sections.FindOrAdd(0x414950);
    for(const auto& S:Roads())
    {
        Road.Strip(RoadVertex(S.a-S.leftJoin*S.startWidth),RoadVertex(S.a+S.leftJoin*S.startWidth),
                   RoadVertex(S.b+S.rightJoin*S.endWidth),RoadVertex(S.b-S.rightJoin*S.endWidth));
    }
    Flush(true);
    for(const auto& S:Roads())
    {
        for(int Side:{-1,1})
        {
            const Point A=S.a+S.leftJoin*(S.startWidth*Side),B=S.b+S.rightJoin*(S.endWidth*Side);
            const Point C=S.b+S.rightJoin*((S.endWidth+3.5)*Side),D=S.a+S.leftJoin*((S.startWidth+3.5)*Side);
            const FVector V0=RoadVertex(A,-.045),V1=RoadVertex(B,-.045);
            const FVector V2=RoadVertex(C,-.55),V3=RoadVertex(D,-.55);
            const bool Coast=S.route==0 && Side>0;
            const double Drop=Coast ? 850. : 4.;
            auto& Verge=Sections.FindOrAdd(Coast ? 0x776e60 : 0x7b7955);
            if(Side>0) Verge.Strip(V0,V3,V2,V1);
            else Verge.Strip(V1,V2,V3,V0);
            // Retaining slope hides the gap between the fine road and the coarser ground.
            FVector LowerA=RoadVertex(S.a+S.leftJoin*(17.*Side),-Drop);
            FVector LowerB=RoadVertex(S.b+S.rightJoin*(17.*Side),-Drop);
            if(Side>0) Verge.Strip(V3,LowerA,LowerB,V2);
            else Verge.Strip(V2,LowerB,LowerA,V3);
        }
    }
    Flush();

    // Independent tiles let Unreal cull the distant terrain. Edges share
    // grid coordinates and the diagonal used for placing scenery in Ground().
    constexpr int N=64;
    TArray<FVector> Points;
    Points.SetNumUninitialized((N+1)*(N+1));
    for(int TY=-9;TY<=0;TY++)
    for(int TX=-5;TX<=4;TX++)
    {
        for(int J=0;J<=N;J++)
        for(int I=0;I<=N;I++)
        {
            const Point P{(TX*N+I)*Grid,(TY*N+J)*Grid};
            Points[J*(N+1)+I]=FVector(P.x,P.y,TerrainVertex(P));
        }
        auto Face=[&](FVector A,FVector B,FVector C)
        {
            if(FMath::Max3(A.Z,B.Z,C.Z)<SeaLevel) return;
            const FVector Centre=(A+B+C)/3;
            const FVector Normal=((C-A)^(B-A)).GetSafeNormal();
            const auto Color=TerrainColor({Centre.X,Centre.Y},Centre.Z,Normal.Size2D());
            Sections.FindOrAdd(Color).Triangle(A,B,C);
        };
        for(int J=0;J<N;J++)
        for(int I=0;I<N;I++)
        {
            const int K=J*(N+1)+I;
            Face(Points[K],Points[K+N+1],Points[K+N+2]);
            Face(Points[K],Points[K+N+2],Points[K+1]);
        }
        Flush();
    }
}
