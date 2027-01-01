#include "PadGameMode.h"
#include "Terrain.h"
#include "HorizonMesh.h"
#include "RivHorizon.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/App.h"
#include "Breakers.h"
#include "TunnelGeometry.h"
#include "OuterSlope.h"
#include "Pavement.h"
#include "RoadPaint.h"
#include "RivSurfaceTile.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
// Use the same sampling radius for survey pegs, refined vertices and
// the outer edge of a road cut. A change of tessellation must never
// show up as little diamonds in a grazing light.
struct FSoilLight
{
    FVector Up;
    double Basin;
    static FSoilLight Sample(RivWay::Point P,double Z)
    {
        using namespace RivWay;
        constexpr double R=Grid*.5;
        const double N=Ground({P.x,P.y+R}),S=Ground({P.x,P.y-R});
        const double E=Ground({P.x+R,P.y}),W=Ground({P.x-R,P.y});
        return {FVector(W-E,S-N,2.*R).GetSafeNormal(),
                FMath::Clamp((N+S+E+W-4.*Z)/(4.*R),-1.,1.)};
    }
    FColor Tint(RivWay::Point P,double Z) const
    {
        const uint32 RGB=RivWay::TerrainColor(P,Z,Up.Size2D());
        const uint8 Sky=uint8(255.-116.*RivWay::Smooth((Basin+.04)*1.52));
        return FColor(RGB>>16,(RGB>>8)&255,RGB&255,Sky);
    }
};

struct FIslandSection
{
    TArray<FVector> Positions,Normals;
    TArray<int32> Indices;
    TArray<FVector2D> Coordinates,Widths,Shoulders,Local;
    TArray<FProcMeshTangent> Frames;
    TArray<FColor> Tints;

    // Share the exact same vertices on the batter, the curved crest
    // and the outside fill. Neighbouring cross sections meet even where
    // their subdivisions or materials differ.
    TMap<FIntVector,int32> Knots;
    int32 Knot(FVector P,double Gravel=0.,double Cut=0.)
    {
        const auto Key=FIntVector(FMath::RoundToInt(P.X*10000.),FMath::RoundToInt(P.Y*10000.),
                                  FMath::RoundToInt(P.Z*10000.));
        if(const auto* Id=Knots.Find(Key)) return *Id;
        const int32 I=Positions.Add(P*100.);
        Knots.Add(Key,I);
        Widths.Emplace(Gravel,Cut);
        Normals.Add(FVector::ZeroVector);
        return I;
    }
    void Face(int32 A,int32 B,int32 C,int Side)
    {
        if(A==B || A==C || B==C) return;
        if(Side<0) Swap(B,C);
        const auto N=((Positions[C]-Positions[A])^(Positions[B]-Positions[A])).GetSafeNormal();
        if(N.IsNearlyZero()) return;
        Indices.Append({A,B,C});
        Normals[A]+=N;
        Normals[B]+=N;
        Normals[C]+=N;
    }
    void Finish()
    {
        if(!Knots.Num()) return;
        using namespace RivWay;
        Tints.Reserve(Normals.Num());
        Coordinates.Reserve(Normals.Num());
        for(int32 I=0;I<Normals.Num();++I)
        {
            const FVector V=Positions[I]*.01;
            const Point P{V.X,V.Y};
            FSoilLight Soil{Normals[I].GetSafeNormal(1.e-8,FVector::UpVector),0.};
            double Rain=0.;
            if(Widths[I].Y<1.)
            {
                const double SurfaceZ=Ground(P);
                const double Link=(1.-Widths[I].Y)*Smooth(1.-FMath::Abs(V.Z-SurfaceZ)/3.14);
                if(Link>0.)
                {
                    const auto Around=FSoilLight::Sample(P,SurfaceZ);
                    Soil.Up=FMath::Lerp(Soil.Up,Around.Up,Link).GetSafeNormal(1.e-8,Around.Up);
                    Soil.Basin=Around.Basin*Link;
                    const double X=P.x/Grid,Y=P.y/Grid;
                    const int A=int(std::floor(X)),B=int(std::floor(Y));
                    Rain=Link*FMath::BiLerp(Runoff(A,B),Runoff(A+1,B),Runoff(A,B+1),Runoff(A+1,B+1),X-A,Y-B);
                }
            }
            Normals[I]=Soil.Up;
            Tints.Add(Soil.Tint(P,V.Z));
            Coordinates.Emplace(Rain,Soil.Basin);
        }
        Knots.Empty();
    }
    void Triangle(FVector A,FVector B,FVector C)
    {
        const int32 I=Positions.Num();
        const FVector N=((C-A)^(B-A)).GetSafeNormal();
        Positions.Append({A*100,B*100,C*100});
        Normals.Append({N,N,N});
        Indices.Append({I,I+1,I+2});
    }
    void Paved(RivWay::Pavement::Vertex A,RivWay::Pavement::Vertex B,RivWay::Pavement::Vertex C)
    {
        Triangle({A.p.x,A.p.y,A.z},{B.p.x,B.p.y,B.z},{C.p.x,C.p.y,C.z});
    }
    void Ink(const RivWay::RoadPaint::Ink& Mark,RivWay::Point Dir)
    {
        Coordinates.Add({Mark.uv.x,Mark.uv.y});
        Widths.Add({Mark.widths.x,Mark.widths.y});
        Shoulders.Add({Mark.shoulders.x,Mark.shoulders.y});
        Local.Add({Mark.local.x,Mark.local.y});
        Tints.Add(FColor(uint8(Mark.pattern),uint8(Mark.detail),uint8(Mark.flags),255));
        // +U points to the right and +V follows the surveyed route.
        const FVector Along(-Dir.y,Dir.x,0.);
        const auto& N=Normals[Frames.Num()];
        Frames.Add(FProcMeshTangent((Along-(Along|N)*N).GetSafeNormal(),true));
    }
    void Strip(FVector A,FVector B,FVector C,FVector D)
    {
        Triangle(A,B,C);
        Triangle(A,C,D);
    }
};

FVector RoadVertex(RivWay::Point P,double Offset=0,bool Main=false)
{
    return {P.x,P.y,RivWay::Surface(P,Main)+Offset};
}

// The lining follows the centreline. The ground above it samples the same
// ridge as the terrain tiles and sinks into those tiles along both flanks.
void TunnelSegment(TMap<uint32,FIslandSection>& Sections,const RivWay::Segment& S,
                   bool First,bool Last,int Index)
{
    using namespace RivWay;
    using namespace Bores;
    constexpr uint32 CutKey=0x4000000;
    RingSample A[Slices+1],B[Slices+1];
    for(int I=0;I<=Slices;++I)
    {
        A[I]=SurveyRing(S,false,First,I);
        B[I]=SurveyRing(S,true,Last,I);
    }
    auto Spot=[](Structures::Socket V)->FVector { return {V.p.x,V.p.y,V.z}; };
    auto Panel=[&](FVector P,FVector Q,FVector R,FVector T,uint32 Color)
    {
        auto& Mesh=Sections.FindOrAdd(Color);
        // Towards the lane on the inside, out of the cut on the
        // approach. Two-sided rendering alone would reverse the lighting.
        Mesh.Strip(P,T,R,Q);
    };
    for(int I=0;I<Slices;++I)
    {
        const bool Foot=I==0 || I==Slices-1;
        const uint32 Lining=Index%4==0 ? 0x464d52 : (Foot ? 0x878684 : 0x333a42);
        Panel(Spot(A[I].inner),Spot(B[I].inner),Spot(B[I+1].inner),Spot(A[I+1].inner),Lining);
        const auto Start=Spot(A[I].outer),End=Spot(B[I].outer);
        const auto Left=Spot(A[I+1].outer),Right=Spot(B[I+1].outer);
        // Keep this mantle in one shared, smoothly shaded section.
        // A distinct paint instance for every slope would create a
        // patchwork of flat-coloured panels across each tunnel.
        auto& Cap=Sections.FindOrAdd(0x1000000);
        const int32 CA=Cap.Knot(Start),CB=Cap.Knot(End),CC=Cap.Knot(Right),CD=Cap.Knot(Left);
        Cap.Face(CA,CB,CC,1);
        Cap.Face(CA,CC,CD,1);
        auto Mouth=[&](const RingSample* Ring,bool Reverse)
        {
            const int U=I+int(Reverse),V=I+int(!Reverse);
            for(int K=0;K<Steps;++K)
            {
                const auto P=Spot(Ring[U].face[K]),Q=Spot(Ring[V].face[K]);
                const auto R=Spot(Ring[V].face[K+1]),T=Spot(Ring[U].face[K+1]);
                const uint32 Color=S.tunnel()==3 ? 0xb0724d : S.tunnel()==2 ?
                    0xa35f46 : (S.tunnel()==5 || S.tunnel()==4) ? 0x73767c : 0x717373;
                Panel(P,Q,R,T,K==0 ? 0x817e73 : (Color|CutKey));
            }
        };
        if(First) Mouth(A,false);
        if(Last) Mouth(B,true);
    }
}
}

void ARivPad::BuildSurface(UMaterialInterface* Base)
{
    using namespace RivWay;
    YardAtlas.Reset();
    constexpr uint32 GroundKey=0x1000000,PaverKey=0x1000001,GravelKey=0x1000002,BankKey=0x2000000;
    constexpr uint32 ApronKey=BankKey|0x8000000|0xffffff;
    auto* Batter=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_LandMargin.M_LandMargin"));
    auto* SoilMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_BankSoil.M_BankSoil"));
    auto* Paving=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Pavers.M_Pavers"));
    auto* Gravel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Gravel.M_Gravel"));
    const bool WheelPhysics=FParse::Param(FCommandLine::Get(),TEXT("RivWayChaos"));
    auto* AsphaltMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Road.M_Road"));
    auto* Landscape=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Land.M_Land"));
    auto* Rock=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Stone.M_Stone"));
    TMap<uint32,UMaterialInstanceDynamic*> Paint;
    TMap<uint32,FIslandSection> Sections;
    auto Flush=[&](bool Asphalt=false,bool Elevated=false) -> URivSurfaceTile*
    {
        if(!Sections.Num()) return nullptr;
        auto* Tile=NewObject<URivSurfaceTile>(this);
        Tile->CreationMethod=EComponentCreationMethod::UserConstructionScript;
        Tile->SetupAttachment(GetRootComponent());
        Tile->SetMobility(EComponentMobility::Static);
        Tile->SetCanEverAffectNavigation(false);
        Tile->SetCastShadow(Elevated || Sections.Contains(GroundKey));
        // Near-tangent screen-space traces across a sloped 16 m cell
        // can shadow the triangle itself. Terrain keeps its cascaded
        // shadows. Cars and props still cast fine contact shadows on it.
        Tile->SetCastContactShadow(!Sections.Contains(GroundKey));
        auto Physical=[&](uint32 Color) {
            return Asphalt || (WheelPhysics && Color!=ApronKey &&
                (Color==GravelKey || Color==PaverKey || (Color&BankKey)));
        };
        bool Solid=Asphalt;
        for(const auto& Entry:Sections) Solid|=Physical(Entry.Key);
        if(Solid)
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
                auto* Parent=Asphalt ? AsphaltMaterial : Color==GroundKey ? Landscape :
                    Color==PaverKey ? Paving : Color==GravelKey ? Gravel :
                    (Color&BankKey) ? Batter : (Color&0x4000000) ? SoilMat : Rock;
                Mat=UMaterialInstanceDynamic::Create(Parent ? Parent : Base,this);
                const FColor Tint=Color==GroundKey ? FColor::White : FColor((Color>>16)&255,(Color>>8)&255,Color&255);
                Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Tint));
                if(Asphalt) RoadMaterials.Add(Mat);
                else if(Color==GroundKey || (Color&BankKey)) BindYards(Mat);
            }
            auto& Mesh=Entry.Value;
            Mesh.Finish();
            if(Mesh.Indices.IsEmpty()) continue;
            Tile->CreateMeshSection(Index,Mesh.Positions,Mesh.Indices,Mesh.Normals,Mesh.Coordinates,
                Mesh.Widths,Mesh.Shoulders,Mesh.Local,Mesh.Tints,Mesh.Frames,Physical(Color));
            Tile->SetMaterial(Index++,Mat);
        }
        Tile->RegisterComponent();
        Sections.Reset();
        return Tile;
    };

    // The tyre traces use exactly the same sloped triangles that are rendered.
    // Keep the shadow-casting spans separate from ground-level asphalt.
    for(bool Elevated:{false,true})
    {
        int Count=0;
        int Route=-1;
        for(const auto& S:Roads())
        {
            if(HasBridgeDeck(S)!=Elevated) continue;
            // A single triangle collider for the full 17 km island loses
            // precision when cooked. Keep collision and culling local.
            if(Count>=112 || Route!=S.route)
            {
                Flush(true,Elevated);
                Count=0; Route=S.route;
            }
            ++Count;
            auto& Road=Sections.FindOrAdd(0x414950);
            const auto& Lines=RoadPaint::Survey()[&S-Roads().data()];
            const Point Direction=S.sharedDeck() ? Point{1,0} : S.dir;
            const auto A=Lines.At(S,-1,false),B=Lines.At(S,1,false);
            const auto C=Lines.At(S,1,true),D=Lines.At(S,-1,true);
            auto Interpolate=[](RoadPaint::Ink Start,const RoadPaint::Ink& End,double T) {
                if(T<=0.) return Start;
                if(T>=1.) return End;
                Start.uv=Start.uv*(1.-T)+End.uv*T;
                Start.widths=Start.widths*(1.-T)+End.widths*T;
                Start.shoulders=Start.shoulders*(1.-T)+End.shoulders*T;
                Start.local=Start.local*(1.-T)+End.local*T;
                return Start;
            };
            Pavement::Bend(S).Panels([&](auto L,auto R,auto U,auto V,double T0,double T1,double Y0,double Y1)
            {
                Road.Paved(L,R,U);
                Road.Paved(L,U,V);
                const auto M0=Interpolate(A,D,T0),M1=Interpolate(B,C,T0);
                const auto N0=Interpolate(A,D,T1),N1=Interpolate(B,C,T1);
                const auto Left=Interpolate(M0,M1,Y0),Right=Interpolate(M0,M1,Y1);
                const auto NextLeft=Interpolate(N0,N1,Y0),NextRight=Interpolate(N0,N1,Y1);
                for(const auto& Mark:{Left,Right,NextRight,Left,NextRight,NextLeft}) Road.Ink(Mark,Direction);
            });
        }
        Flush(true,Elevated);
        for(const auto& Joint:Intersection::Layout().links)
        {
            if(Joint.bridge!=Elevated) continue;
            Pavement::Corner(Joint,[&](auto A,auto B,auto C)
            {
                auto& Road=Sections.FindOrAdd(0x414950);
                Road.Paved(A,B,C);
                for(auto P:{A.p,B.p,C.p})
                {
                    RoadPaint::Ink Mark{};
                    Mark.uv={P.y-Joint.hub.y,P.x-Joint.hub.x};
                    Road.Ink(Mark,{1,0});
                }
                Flush(true,Elevated);
            });
        }
        // Separate pavement under the repair canopy. Its inner edge shares
        // the existing vertices and the outer edge follows the collision rail.
        if(!Elevated)
        {
            Flush(true,Elevated);
            const Driveway* LastPlot=nullptr;
            for(const auto& S:Roads())
            {
                const auto* Lot=DrivewayAt(S);
                if(!Lot) continue;
                if(Lot!=LastPlot) { Flush(true,Elevated); LastPlot=Lot; }
                Pavement::Entrance(S,[&](auto A,auto B,auto C)
                {
                    auto& Front=Sections.FindOrAdd(0x6b6b64);
                    Front.Paved(A,B,C);
                    for(auto P:{A.p,B.p,C.p}) Front.Ink(RoadPaint::Entrance(*Lot,P),Lot->forward);
                });
            }
            Flush(true,Elevated);
            const ServiceBay* Previous=nullptr;
            for(const auto& S:Roads())
            {
                const auto* Bay=ServiceAt(S);
                if(!Bay) continue;
                if(Previous!=Bay)
                {
                    Flush(true,Elevated);
                    Previous=Bay;
                }
                Pavement::Apron(S,Bay->side,[&](auto A,auto B,auto C)
                {
                    auto& Bays=Sections.FindOrAdd(0x56636b);
                    Bays.Paved(A,B,C);
                    for(auto P:{A.p,B.p,C.p}) Bays.Ink(RoadPaint::Apron(*Bay,P),Bay->forward);
                });
            }
        }
        Flush(true,Elevated);
    }
    // Batch the six bores separately. Only the lining and the crown need
    // to occlude the sun above a tunnel or beyond its entrance.
    const auto& Routes=Roads();
    for(int I=0;I<int(Routes.size());++I)
    {
        const auto& S=Routes[I];
        if(S.tunnel())
        {
            TunnelSegment(Sections,S,I==0 || Routes[I-1].tunnel()!=S.tunnel(),
                I+1==int(Routes.size()) || Routes[I+1].tunnel()!=S.tunnel(),I);
            if(I+1==int(Routes.size()) || Routes[I+1].tunnel()!=S.tunnel()) Flush(false,true);
        }
    }
    int32 SpanCount=0;
    for(const auto& S:Routes)
    {
        // Keep the near shoulders and bridge side faces locally cullable.
        if(SpanCount++%160==0) Flush();
        if(HasBridgeDeck(S))
        {
            const auto A=RoadVertex(S.edge(-1,false),-.015,S.main());
            const auto B=RoadVertex(S.edge(1,false),-.015,S.main());
            const auto C=RoadVertex(S.edge(1,true),-.015,S.main());
            const auto D=RoadVertex(S.edge(-1,true),-.015,S.main());
            const FVector Drop(0,0,1.45);
            auto& Deck=Sections.FindOrAdd(0x98988e);
            if(!S.sharedDeck() || !S.insideEdge(-1)) Deck.Strip(D,D-Drop,A-Drop,A);
            if(!S.sharedDeck() || !S.insideEdge(1)) Deck.Strip(B,B-Drop,C-Drop,C);
            Deck.Strip(D-Drop,C-Drop,B-Drop,A-Drop);
            continue;
        }
        for(int Side:{-1,1})
        {
            const auto& MarginData=EdgeOf(S,Side);
            const Point A=MarginEdge(S,Side,false),B=MarginEdge(S,Side,true);
            const Point OutA=S.leftJoin*Side,OutB=S.rightJoin*Side;
            auto Left=[&](double D) { return RoadVertex(A+OutA*D,MarginData.Bed(0,D),S.main()); };
            auto Right=[&](double D) { return RoadVertex(B+OutB*D,MarginData.Bed(1,D),S.main()); };
            auto Ribbon=[&](uint32 Key,FVector A0,FVector B0,FVector A1,FVector B1)
            {
                auto& Mesh=Sections.FindOrAdd(Key);
                if(!A0.Equals(A1,.00001))
                {
                    if(Side>0) Mesh.Triangle(A0,A1,B1);
                    else Mesh.Triangle(A0,B1,A1);
                }
                if(!B0.Equals(B1,.00001))
                {
                    if(Side>0) Mesh.Triangle(A0,B1,B0);
                    else Mesh.Triangle(A0,B0,B1);
                }
            };
            const FVector V0=Left(0),V1=Right(0),V3=Left(3.5),V2=Right(3.5);
            // Use the native field or sand palette where loose gravel
            // washes out. Both faces of a joint share the same storm
            // deposits, blending into the planted bank at the far edge.
            auto Dust=[&](double Width,Point P) {
                const double Loam=.791+.121*Relief::Noise(P*(1./18.7));
                return 1.-Loam*Smooth((Width-3.31)/6.72);
            };
            const double DustA=MarginData.Loose() ? Dust(MarginData.start,A) : .262;
            const double DustB=MarginData.Loose() ? Dust(MarginData.end,B) : .262;
            if(MarginData.Loose())
            {
                if(DustA<1. || DustB<1.)
                {
                    auto& SurfaceMesh=Sections.FindOrAdd(BankKey|0xffffff);
                    auto Soil=[&](const Pavement::Vertex& V) {
                        const Point Rim=B-A;
                        const double T=Limit((V.p-A).dot(Rim)/Rim.dot(Rim),0.,1.);
                        const double DustRatio=(V.p-A-Rim*T).length()<.0001 ?
                            DustA*(1.-T)+DustB*T : 1.;
                        return SurfaceMesh.Knot({V.p.x,V.p.y,V.z},DustRatio,1.);
                    };
                    Pavement::Shoulder(S,Side,[&](auto L,auto M,auto R)
                    {
                        const int32 I=Soil(L),J=Soil(M),K=Soil(R);
                        SurfaceMesh.Face(I,J,K,1);
                    });
                }
                else Pavement::Shoulder(S,Side,[&](auto L,auto M,auto R)
                {
                    Sections.FindOrAdd(GravelKey).Paved(L,M,R);
                });
            }
            if(MarginData.kind==Margin::Kind::Walk)
            {
                // Paving and curbs follow the same joins as asphalt, even
                // around a bend. Use an integer slab count for flush seams.
                const auto KerbA=RoadVertex(A,.199,S.main()),KerbB=RoadVertex(B,.199,S.main());
                const auto InnerA=RoadVertex(A+OutA*.294,.199,S.main());
                const auto InnerB=RoadVertex(B+OutB*.294,.199,S.main());
                const auto OuterA=RoadVertex(A+OutA*3.25,.196,S.main());
                const auto OuterB=RoadVertex(B+OutB*3.25,.196,S.main());
                Ribbon(0xbcb5aa,V0,V1,KerbA,KerbB);
                Ribbon(0xc8c4b7,KerbA,KerbB,InnerA,InnerB);
                Ribbon(0x83847c,OuterA,OuterB,V3,V2);
                const double Count=FMath::Max(1.,FMath::RoundToDouble(S.length/1.11));
                auto& Slabs=Sections.FindOrAdd(PaverKey);
                if(Side>0)
                {
                    Slabs.Coordinates.Append({{0,0},{0,4},{Count,4},{0,0},{Count,4},{Count,0}});
                    Slabs.Strip(InnerA,OuterA,OuterB,InnerB);
                }
                else
                {
                    Slabs.Coordinates.Append({{Count,0},{Count,4},{0,4},{Count,0},{0,4},{0,0}});
                    Slabs.Strip(InnerB,OuterB,OuterA,InnerA);
                }
                auto& End=Sections.FindOrAdd(0x97958b);
                End.Strip(V0,KerbA,OuterA,V3);
                End.Strip(V2,OuterB,KerbB,V1);
            }
            if(const auto* Gate=TownPlan::Settlements().Access(S,Side))
            {
                const Threshold Ramp(*Gate,S,Side);
                Sections.FindOrAdd(PaverKey);
                auto& Cheek=Sections.FindOrAdd(0x97958b);
                auto& Path=Sections.FindChecked(PaverKey);
                const double Across=Gate->innerWidth>1. ? 6. : 3.;
                auto PointAt=[&](int J,int K)
                {
                    const auto& P=Ramp.rows[J][K];
                    return FVector(P.p.x,P.p.y,P.z);
                };
                const FVector Under(0.,0.,1.45);
                for(int J=0;J<Threshold::Bands;++J)
                {
                    const auto L=PointAt(J,0),R=PointAt(J,1);
                    const auto L1=PointAt(J+1,0),R1=PointAt(J+1,1);
                    const double U=J,V=J+1;
                    Path.Coordinates.Append({{0,U},{0,V},{Across,V},{0,U},{Across,V},{Across,U}});
                    Path.Strip(L,L1,R1,R);
                    Cheek.Strip(L,L-Under,L1-Under,L1);
                    Cheek.Strip(R,R1,R1-Under,R-Under);
                    if(!J) Cheek.Strip(L,R,R-Under,L-Under);
                }
            }
            auto& Fill=Sections.FindOrAdd(BankKey|0xffffff);
            int32 Crest[BankStrip::Maximum+1]{};
            int32 Spans=1;
            if(MarginData.Raised() && MarginData.kind!=Margin::Kind::Walk)
            {
                const BankStrip Strip(S,Side);
                Spans=Strip.count;
                int32 Prior[BankStrip::Steps+1]{};
                for(int J=0;J<=Spans;++J)
                {
                    const auto& Line=Strip.Shape(J);
                    const double Drift=.376*Relief::Noise(Line.row[0].p*(1./5.07));
                    int32 Previous=0,Inner=0;
                    for(int I=0;I<=BankStrip::Steps;++I)
                    {
                        const auto& Node=Line.row[I];
                        const double GravelMix=FMath::Lerp(DustA,DustB,double(J)/Spans)*
                            (1.-Smooth(BankStrip::Widths[I]/(1.17+Drift)));
                        const int32 Index=Fill.Knot({Node.p.x,Node.p.y,Node.z},GravelMix,1.);
                        if(I>0 && J>0)
                        {
                            Fill.Face(Previous,Prior[I],Index,Side);
                            Fill.Face(Previous,Index,Inner,Side);
                        }
                        Previous=Prior[I];
                        Inner=Prior[I]=Index;
                    }
                    Crest[J]=Prior[BankStrip::Steps];
                }
            }
            else
            {
                Crest[0]=Fill.Knot(V3,0.,1.);
                Crest[1]=Fill.Knot(V2,0.,1.);
                if(MarginData.kind!=Margin::Kind::Walk)
                {
                    const auto L=Fill.Knot(V0,DustA,1.);
                    const auto R=Fill.Knot(V1,DustB,1.);
                    Fill.Face(L,Crest[0],Crest[1],Side);
                    Fill.Face(L,Crest[1],R,Side);
                }
            }
            const OuterSlope Slope(S,Side);

            auto Join=[&](OuterSlope::Vertex V,int Row)
            {
                const double F=OuterSlope::Ring[Row];
                return Fill.Knot({V.p.x,V.p.y,V.z},0.,1.-Smooth(F/.61));
            };
            int32 L=Crest[0],R=Crest[Spans];
            for(int Row=1;Row<OuterSlope::Rows;++Row)
            {
                const int32 L1=Join(Slope.left.v[Row],Row),R1=Join(Slope.right.v[Row],Row);
                Fill.Face(L,L1,R1,Side);
                // The inner strip can have more samples than the fill.
                // Split its first triangle along all matching knots.
                if(Row==1)
                {
                    for(int J=0;J<Spans;++J) Fill.Face(Crest[J],R1,Crest[J+1],Side);
                }
                else Fill.Face(L,R1,R,Side);
                L=L1; R=R1;
            }
            // Join the closure to the existing slope vertices, so both
            // halves share lighting and world-space gravel. In the wheel
            // test mode only, keep the visual apron out of the collision
            // mesh. Inserting a section can invalidate Fill, so do it last.
            for(bool End:{false,true}) OuterSlope::EndCap(S,Side,End,[&](OuterSlope::Vertex W,
                OuterSlope::Vertex X,OuterSlope::Vertex Y,OuterSlope::Vertex Z,Point Facing)
            {
                auto& Fan=Sections.FindOrAdd(WheelPhysics ? ApronKey : BankKey|0xffffff);
                auto Knot=[&](OuterSlope::Vertex V)
                {
                    const double Cut=Smooth((V.z-Ground(V.p))*.58);
                    return Fan.Knot({V.p.x,V.p.y,V.z},0.,Cut);
                };
                const int32 P=Knot(W),Q=Knot(X),R0=Knot(Y),T=Knot(Z);
                const auto N=(Fan.Positions[R0]-Fan.Positions[P])^(Fan.Positions[Q]-Fan.Positions[P]);
                const int Sign=N.X*Facing.x+N.Y*Facing.y>0 ? 1 : -1;
                Fan.Face(P,Q,R0,Sign);
                Fan.Face(P,R0,T,Sign);
            });
        }
    }
    Flush();

    // Independent tiles let Unreal cull the distant terrain. Edges share
    // grid coordinates and the diagonal used for placing scenery in Ground().
    // Bake signed depth at each corner of the same triangles used for
    // the bed. No camera-space depth estimate, including at steep shores.
    auto* SurfaceMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Water.M_Water"));
    UMaterialInstanceDynamic* WaterMaterials[2]{};
    constexpr int N=Horizon::Cells;
    FIslandSection Water[3];
    // Project each LOD 0 waterline through its own socket frame. Most
    // triangles see open water. A second projection covers the small
    // craft moored alongside the piles, and both legs of a bridge.
    Breakers::Field Surf;
    Surf.Populate([&](const Placement& P) {
        const FVector Anchor=FVector(P.anchor.x,P.anchor.y,P.base)*100;
        const FVector At=FVector(P.position.x,P.position.y,P.height)*100;
        for(const auto& Box:Clearings)
            if(Box.IsInsideOrOn(Anchor) || Box.IsInsideOrOn(At)) return false;
        return true;
    });
    for(const auto& Extra:ExtraPrefabs) for(const auto& Profile:Breakers::Atlas)
    {
        if(Extra.Prefab!=FName(ANSI_TO_TCHAR(Prefabs[int(Profile.model)].name))) continue;
        const auto P=Extra.Transform.GetLocation()*.01;
        const auto S=Extra.Transform.GetScale3D();
        Surf.Add({Profile.model,{P.X,P.Y},P.Z,FMath::DegreesToRadians(Extra.Transform.Rotator().Yaw),
                  {},S.X,S.Y,S.Z});
    }
    using FCorner=Breakers::Water;
    Breakers::SurfaceIndex Surfaces[3];
    int32 WaterCorners=0,WaterVertices=0;
    auto AddWave=[&](int Body,FCorner A,FCorner B,FCorner C,Breakers::Pair Mask)
    {
        auto& Mesh=Water[Body];
        const auto Position=[](FCorner Q){ return FVector(Q.p.x,Q.p.y,Q.z); };
        const FVector P=Position(A);
        const FVector N=((Position(C)-P)^(Position(B)-P)).GetSafeNormal();
        auto Corner=[&](FCorner Q) {
            return Surfaces[Body].Corner(Q,Mask,[&]() {
                const Point U=Mask.First(Q.p),V=Mask.Second(Q.p);
                Mesh.Coordinates.Emplace(Q.depth,double(Mask.Code()));
                Mesh.Widths.Emplace(U.x,U.y);
                Mesh.Shoulders.Emplace(V.x,V.y);
                Mesh.Normals.Add(N);
                return Mesh.Positions.Add(Position(Q)*100.);
            });
        };
        Mesh.Indices.Append({Corner(A),Corner(B),Corner(C)});
    };
    Breakers::Tile Contact;
    auto Wet=[&](int Body,FVector A,FVector B,FVector C,double ZA,double ZB,double ZC,
                 int IA=-1,int IB=-1,int IC=-1)
    {
        if(FMath::Max3(ZA-A.Z,ZB-B.Z,ZC-C.Z)<=0.) return;
        auto Write=[&](FCorner U,FCorner V,FCorner W,Breakers::Pair Mask){
            AddWave(Body,U,V,W,Mask);
        };
        const FCorner U{{A.X,A.Y},ZA,ZA-A.Z,IA},V{{B.X,B.Y},ZB,ZB-B.Z,IB},W{{C.X,C.Y},ZC,ZC-C.Z,IC};
        if(Contact.close.empty()) Write(U,V,W,{});
        else Contact.Slice(Body,U,V,W,Write);
    };
    auto PublishWater=[&] {
        for(int Body=0;Body<3;++Body)
        {
            auto& Mesh=Water[Body];
            if(Mesh.Positions.IsEmpty()) continue;
            WaterCorners+=Mesh.Indices.Num();
            WaterVertices+=Mesh.Positions.Num();
            Surfaces[Body].index.clear();
            auto* Tile=NewObject<UProceduralMeshComponent>(this);
            Tile->CreationMethod=EComponentCreationMethod::UserConstructionScript;
            Tile->SetupAttachment(GetRootComponent());
            Tile->SetMobility(EComponentMobility::Static);
            Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Tile->SetCanEverAffectNavigation(false);
            Tile->SetCastShadow(false);
            Tile->SetCastContactShadow(false);
            Tile->SetHiddenInSceneCapture(true);
            Tile->ComponentTags.Add(Body==0 ? FName(TEXT("Ocean")) : Body==1 ? FName(TEXT("Lake")) : FName(TEXT("River")));
            Tile->CreateMeshSection(0,Mesh.Positions,Mesh.Indices,Mesh.Normals,Mesh.Coordinates,
                Mesh.Widths,Mesh.Shoulders,{},{},{},false);
            // One capture projects through both halves of the tidal
            // channel. The lake remains independent at its own elevation.
            const int Basin=Body==1 ? 1 : 0;
            if(!WaterMaterials[Basin])
            {
                WaterMaterials[Basin]=UMaterialInstanceDynamic::Create(SurfaceMat ? SurfaceMat : Base,this);
                SeaMaterials.Add(WaterMaterials[Basin]);
                WaterMaterials[Basin]->SetScalarParameterValue(TEXT("Body"),float(Basin));
                WaterMaterials[Basin]->SetScalarParameterValue(TEXT("TideHeight"),float(SeaLevel*100.));
            }
            Tile->SetMaterial(0,WaterMaterials[Basin]);
            Tile->RegisterComponent();
            Mesh=FIslandSection{};
        }
    };
    // Extend the sea to the horizon without duplicating the coastal grid.
    auto Shelf=[&](double X0,double Y0,double X1,double Y1)
    {
        auto& Wave=Water[0];
        Wave.Strip({X0,Y0,SeaLevel},{X0,Y1,SeaLevel},{X1,Y1,SeaLevel},{X1,Y0,SeaLevel});
        for(int I=0;I<6;++I)
        {
            Wave.Coordinates.Emplace(20.,0.);
            Wave.Widths.Emplace(0.,0.);
            Wave.Shoulders.Emplace(0.,0.);
        }
    };
    constexpr double Extent=2*N*Grid;
    Shelf(-52000.,-52000.,52000.,-5*Extent);
    Shelf(-52000.,2*Extent,52000.,52000.);
    Shelf(-52000.,-5*Extent,-5*Extent,2*Extent);
    Shelf(5*Extent,-5*Extent,52000.,2*Extent);
    PublishWater();
    // Coarse neighbouring patches share a single material and primitive.
    // Only create a parent when coalescing actual triangles saves work.
    const bool Hierarchy=FApp::CanEverRender() && GetWorld() && GetWorld()->IsGameWorld() &&
                         !FParse::Param(FCommandLine::Get(),TEXT("RivWayNoTerrainHLOD"));
    FIslandSection ParentMesh;
    TArray<URivSurfaceTile*> MemberTiles;
    int32 SourceTriangles=0,Proxies=0,Members=0,FullFaces=0,ProxyFaces=0;
    auto PublishParent=[&]()
    {
        if(Horizon::Economical(MemberTiles.Num(),SourceTriangles,ParentMesh.Indices.Num()/3))
        {
            if(auto* Parent=RivHorizonMesh(*this,Paint.FindChecked(GroundKey),ParentMesh.Positions,
                                          ParentMesh.Indices,ParentMesh.Normals,ParentMesh.Coordinates,ParentMesh.Tints))
            {
                for(auto* Child:MemberTiles) Child->SetLODParentPrimitive(Parent);
                ++Proxies;
                Members+=MemberTiles.Num();
                FullFaces+=SourceTriangles;
                ProxyFaces+=ParentMesh.Indices.Num()/3;
            }
        }
        SourceTriangles=0;
        ParentMesh=FIslandSection{};
        MemberTiles.Reset();
    };
    for(int TY=-10;TY<=3;TY++)
    for(int TX=-10;TX<=9;TX++)
    {
        if(TX%2==0) PublishParent();
        bool OpenSea=true;
        for(int J=-1;OpenSea && J<=N+1;++J)
        for(int I=-1;I<=N+1;++I)
            if(TerrainSample(TX*N+I,TY*N+J)>SeaLevel-19.99) { OpenSea=false; break; }
        const Point Low{TX*N*Grid,TY*N*Grid};
        Contact=Surf.Query(Low,N*Grid);
        if(OpenSea)
        {
            auto Deep=[&](FCorner A,FCorner B,FCorner C,Breakers::Pair Mask){
                AddWave(0,A,B,C,Mask);
            };
            Contact.Shelf(Low,N*Grid,Deep);
            PublishWater();
            continue;
        }
        // Survey pegs stay on the 16 m grid. A compact per-tile index
        // cache shares all new samples at 8 m and 4 m, including corners
        // with a more finely divided neighbour. Build normals from the
        // same height function on either side of a streamed tile edge.
        auto& Soil=Sections.FindOrAdd(GroundKey);
        constexpr int Stride=Horizon::Pitch;
        TArray<Horizon::Span> Spans;
        Spans.SetNum(N*N);
        TArray<int32> Lattice;
        Lattice.Init(INDEX_NONE,Stride*Stride);
        Soil.Positions.Reserve((N+1)*(N+1));
        Soil.Normals.Reserve((N+1)*(N+1));
        Soil.Coordinates.Reserve((N+1)*(N+1));
        Soil.Tints.Reserve((N+1)*(N+1));
        Soil.Indices.Reserve(6*N*N);
        auto Vertex=[&](int I,int J,const Relief::Cell& Cell,int Site)
        {
            const int U=Site%5,V=Site/5;
            int32& Index=Lattice[(J*4+V)*Stride+I*4+U];
            if(Index!=INDEX_NONE) return Index;
            const Point P=Cell.Position(Site);
            const double H=Cell.Height(Site);
            const auto Lighting=FSoilLight::Sample(P,H);
            Index=Soil.Positions.Emplace(P.x*100.,P.y*100.,H*100.);
            Soil.Normals.Add(Lighting.Up);
            Soil.Tints.Add(Lighting.Tint(P,H));
            Soil.Coordinates.Emplace(Cell.Drainage(Site),Lighting.Basin);
            return Index;
        };
        for(int J=0;J<N;++J)
        for(int I=0;I<N;++I)
        {
            const Relief::Cell Cell(TX*N+I,TY*N+J);
            const auto Centre=Cell.Position(12);
            const bool LakeBed=LakeDistance(Centre)<LakeRadius+136.;
            const bool Stream=RiverDistance(Centre)<174.;
            auto& Span=Spans[J*N+I];
            Span.begin=Soil.Indices.Num();
            Span.keep=LakeBed || Stream;
            Cell.Shape().Each([&](Relief::Face Face)
            {
                const int A=Vertex(I,J,Cell,Face.a);
                const int B=Vertex(I,J,Cell,Face.b);
                const int C=Vertex(I,J,Cell,Face.c);
                const FVector P=Soil.Positions[A]*.01,Q=Soil.Positions[B]*.01,R=Soil.Positions[C]*.01;
                if(FMath::Min3(P.Z,Q.Z,R.Z)<SeaLevel+1.2) Span.keep=true;
                const bool Seabed=FMath::Max3(P.Z,Q.Z,R.Z)<SeaLevel;
                if(!Seabed) Soil.Indices.Append({A,B,C});
                const Point Mid{(P.X+Q.X+R.X)/3.,(P.Y+Q.Y+R.Y)/3.};
                if(!Seabed && LakeBed && LakeDistance(Mid)<LakeRadius+120.)
                    Wet(1,P,Q,R,LakeLevel,LakeLevel,LakeLevel,A,B,C);
                if(Stream && RiverDistance(Mid)<162.)
                {
                    auto Flow=[](FVector V) { return RiverLevel({V.X,V.Y}); };
                    // The last reach is cut below mean tide. The descending
                    // surface continues across submerged triangles until
                    // it meets the sea, even when all three corners are wet.
                    const double FA=Flow(P),FB=Flow(Q),FC=Flow(R);
                    if(FMath::Max3(FA,FB,FC)>SeaLevel)
                    {
                        Wet(2,P,Q,R,FA,FB,FC);
                        return;
                    }
                }
                // The final river triangles already reach mean tide.
                // A second plane below them would fight at shared edges.
                Wet(0,P,Q,R,SeaLevel,SeaLevel,SeaLevel,A,B,C);
            });
            Span.end=Soil.Indices.Num();
        }
        const bool Merge=Hierarchy && !Soil.Indices.IsEmpty();
        if(Merge)
        {
            TArray<int32> Compact;
            Compact.Init(INDEX_NONE,Soil.Positions.Num());
            auto Retain=[&](int Original)
            {
                int32& Index=Compact[Original];
                if(Index==INDEX_NONE)
                {
                    Index=ParentMesh.Positions.Add(Soil.Positions[Original]);
                    ParentMesh.Normals.Add(Soil.Normals[Original]);
                    ParentMesh.Coordinates.Add(Soil.Coordinates[Original]);
                    ParentMesh.Tints.Add(Soil.Tints[Original]);
                }
                return Index;
            };
            Horizon::Reduce(Lattice.GetData(),Spans.GetData(),Soil.Indices.GetData(),
                [&](int Id){ return Soil.Positions[Id].Z*.01; },
                [&](int A,int B,int C){ ParentMesh.Indices.Append({Retain(A),Retain(B),Retain(C)}); });
            SourceTriangles+=Soil.Indices.Num()/3;
        }
        if(Soil.Indices.IsEmpty()) Sections.Remove(GroundKey);
        PublishWater();
        auto* Child=Flush();
        if(Merge && Child) MemberTiles.Add(Child);
    }
    PublishParent();
    UE_LOG(LogTemp,Display,TEXT("RivWay water mesh | corners=%d vertices=%d savedCPUVertexMiB=%.2f"),
           WaterCorners,WaterVertices,(WaterCorners-WaterVertices)*double(sizeof(FProcMeshVertex))/1048576.);
    UE_LOG(LogTemp,Display,TEXT("RivWay terrain HLOD | parents=%d children=%d source=%d distant=%d"),
           Proxies,Members,FullFaces,ProxyFaces);
}
