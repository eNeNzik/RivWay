#include "PadGameMode.h"
#include "Terrain.h"
#include "OuterSlope.h"
#include "Pavement.h"
#include "RoadPaint.h"
#include "RivSurfaceTile.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
struct FIslandSection
{
    TArray<FVector> Positions,Normals;
    TArray<int32> Indices;
    TArray<FVector2D> Coordinates,Widths,Shoulders,Local;
    TArray<FProcMeshTangent> Frames;
    TArray<FColor> Tints;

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

// Fine rocks meet the shoulder exactly, then run back into the coarse
// terrain. Shared join vectors give consecutive cuts the same profile.
void PassShoulder(TMap<uint32,FIslandSection>& Sections,const RivWay::Segment& S,
                  int Side,FVector VergeA,FVector VergeB)
{
    using namespace RivWay;
    auto Profile=[Side](Point P,Point Join,double Width,FVector* V)
    {
        const Point Out=Join*Side;
        const double Face=PassFace(P);
        const double Uphill=Smooth((HillsideGradient(P).dot(Out)+.045)/.16);
        const double Strata=std::sin(P.x/39+P.y/54)+.45*std::cos(P.y/18-P.x/10);
        const double Height=Face*Uphill*(29+7*Strata);
        auto Crag=[&](double Reach,double Rise)
        {
            const Point Q=P+Out*(Width+3.5+Reach);
            const double Clear=Smooth((Nearest(Q).distance-14)/10);
            return RoadVertex(Q,-3+(Rise+3)*Clear);
        };
        V[1]=Crag(5+Strata,Height*.44-2);
        V[2]=Crag(14-Strata,Height*.72-2);
        V[3]=Crag(25+2*Strata,Height-3);
        const Point Toe=P+Out*69;
        V[4]=FVector(Toe.x,Toe.y,FMath::Min(Ground(Toe),Elevation(Toe))-7);
    };
    FVector A[5],B[5];
    A[0]=VergeA;
    B[0]=VergeB;
    Profile(S.a,S.leftJoin,S.startWidth,A);
    Profile(S.b,S.rightJoin,S.endWidth,B);
    constexpr uint32 Colors[]={0x505863,0x69727a,0x586470,0x788392};
    for(int I=0;I<4;++I)
    {
        auto& Rock=Sections.FindOrAdd(Colors[I]);
        if(Side>0) Rock.Strip(A[I],A[I+1],B[I+1],B[I]);
        else Rock.Strip(B[I],B[I+1],A[I+1],A[I]);
    }
}

// The lining follows the centreline. The ground above it samples the same
// ridge as the terrain tiles and sinks into those tiles along both flanks.
void TunnelSegment(TMap<uint32,FIslandSection>& Sections,const RivWay::Segment& S,
                   bool First,bool Last,int Index)
{
    using namespace RivWay;
    constexpr int Slices=24;
    FVector A[Slices+1],B[Slices+1],RockA[Slices+1],RockB[Slices+1];
    auto Profile=[](Point P,Point Join,double Width,int I,FVector& Inner,FVector& Outer)
    {
        const double T=Pi*I/Slices;
        const double Across=std::cos(T);
        const double Arch=std::sin(T);
        const Point Wall=P+Join*(Across*(Width+1.4));
        const double Z=I==0 || I==Slices ? -3 : 3.9+5.6*Arch;
        Inner=RoadVertex(Wall,Z);

        const double U=1-2.*I/Slices;
        const Point Cap=P+Join*(U*TunnelRadius(P));
        const double Bed=FMath::Min(Ground(Cap),Elevation(Cap))-8;
        const double Blend=Smooth((1-std::abs(U))*2.4);
        Outer=FVector(Cap.x,Cap.y,FMath::Lerp(Bed,TunnelCrest(Cap),Blend));
    };
    for(int I=0;I<=Slices;++I)
    {
        Profile(S.a,S.leftJoin,S.startWidth,I,A[I],RockA[I]);
        Profile(S.b,S.rightJoin,S.endWidth,I,B[I],RockB[I]);
    }
    auto Panel=[&](FVector P,FVector Q,FVector R,FVector T,uint32 Color)
    {
        auto& Mesh=Sections.FindOrAdd(Color);
        Mesh.Strip(P,Q,R,T);
    };
    for(int I=0;I<Slices;++I)
    {
        const bool Foot=I==0 || I==Slices-1;
        const uint32 Lining=Index%4==0 ? 0x464d52 : (Foot ? 0x878684 : 0x333a42);
        Panel(A[I],B[I],B[I+1],A[I+1],Lining);
        const FVector Centre=(RockA[I]+RockA[I+1]+RockB[I+1]+RockB[I])*.25;
        const auto Normal=((RockA[I+1]-RockA[I])^(RockB[I]-RockA[I])).GetSafeNormal();
        const uint32 Soil=TerrainColor({Centre.X,Centre.Y},Centre.Z,Normal.Size2D());
        Panel(RockA[I],RockA[I+1],RockB[I+1],RockB[I],Soil);
        auto Mouth=[&](FVector* Wall,FVector* Rock,Point Outward)
        {
            // Recess the face into the hillside. A concrete lip separates
            // the arch from the sloping cut on either side of the entrance.
            const FVector Forward(Outward.x,Outward.y,0);
            const FVector L=Wall[I]+(Rock[I]-Wall[I]).GetSafeNormal()*1.2+Forward;
            const FVector R=Wall[I+1]+(Rock[I+1]-Wall[I+1]).GetSafeNormal()*1.2+Forward;
            Panel(Wall[I],Wall[I+1],R,L,0xb4b0a6);
            auto Bank=[&](FVector Lip,int Slice)
            {
                const double Side=FMath::Abs(2.*Slice/Slices-1);
                const double Offset=Side*Side*(13+2*std::cos(Slice*3.2));
                return FMath::Lerp(Lip,Rock[Slice],.55)+Forward*Offset;
            };
            const FVector Left=Bank(L,I),Right=Bank(R,I+1);
            Panel(L,R,Right,Left,0x726d61);
            Panel(Left,Right,Rock[I+1],Rock[I],Soil);
        };
        if(First) Mouth(A,RockA,S.dir*(-1));
        if(Last) Mouth(B,RockB,S.dir);
    }
}
}

void ARivPad::BuildSurface(UMaterialInterface* Base)
{
    using namespace RivWay;
    constexpr uint32 GroundKey=0x1000000,PaverKey=0x1000001,GravelKey=0x1000002,BankKey=0x2000000;
    auto* SoilMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_BankSoil.M_BankSoil"));
    auto* Paving=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Pavers.M_Pavers"));
    auto* Gravel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Gravel.M_Gravel"));
    const bool WheelPhysics=FParse::Param(FCommandLine::Get(),TEXT("RivWayChaos"));
    auto* AsphaltMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Road.M_Road"));
    auto* Landscape=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Land.M_Land"));
    auto* Rock=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Stone.M_Stone"));
    TMap<uint32,UMaterialInstanceDynamic*> Paint;
    TMap<uint32,FIslandSection> Sections;
    auto Flush=[&](bool Asphalt=false,bool Elevated=false)
    {
        if(!Sections.Num()) return;
        auto* Tile=NewObject<URivSurfaceTile>(this);
        Tile->CreationMethod=EComponentCreationMethod::UserConstructionScript;
        Tile->SetupAttachment(GetRootComponent());
        Tile->SetMobility(EComponentMobility::Static);
        Tile->SetCanEverAffectNavigation(false);
        Tile->SetCastShadow(Elevated || Sections.Contains(GroundKey));
        auto Physical=[&](uint32 Color) {
            return Asphalt || (WheelPhysics && (Color==GravelKey || Color==PaverKey || (Color&BankKey)));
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
                    Color==PaverKey ? Paving : Color==GravelKey ? Gravel : (Color&BankKey) ? SoilMat : Rock;
                Mat=UMaterialInstanceDynamic::Create(Parent ? Parent : Base,this);
                const FColor Tint=Color==GroundKey ? FColor::White : FColor((Color>>16)&255,(Color>>8)&255,Color&255);
                Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Tint));
            }
            const auto& Mesh=Entry.Value;
            if(Mesh.Indices.IsEmpty()) continue;
            Tile->CreateMeshSection(Index,Mesh.Positions,Mesh.Indices,Mesh.Normals,Mesh.Coordinates,
                Mesh.Widths,Mesh.Shoulders,Mesh.Local,Mesh.Tints,Mesh.Frames,Physical(Color));
            Tile->SetMaterial(Index++,Mat);
        }
        Tile->RegisterComponent();
        Sections.Reset();
    };

    // The tyre traces use exactly the same sloped triangles that are rendered.
    // Keep the shadow-casting spans separate from ground-level asphalt.
    for(bool Elevated:{false,true})
    {
        int Count=0;
        int Route=-1;
        for(const auto& S:Roads())
        {
            if(S.bridge()!=Elevated) continue;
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
            Pavement::Deck(S,[&](auto A,auto B,auto C){ Road.Paved(A,B,C); });
            const Point Direction=S.sharedDeck() ? Point{1,0} : S.dir;
            const auto A=Lines.At(S,-1,false),B=Lines.At(S,1,false);
            const auto C=Lines.At(S,1,true),D=Lines.At(S,-1,true);
            for(const auto& V:{A,B,C,A,C,D}) Road.Ink(V,Direction);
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
        if(S.bridge())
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
            const bool Coast=S.route==0 && Side>0;
            const uint32 Soil=BankKey|(Coast ? 0x776e60 : 0x7b7955);
            if(MarginData.Loose())
            {
                Pavement::Shoulder(S,Side,[&](auto L,auto M,auto R)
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
            else if(MarginData.Raised())
            {
                const auto Zone=Plan(S.a);
                const bool Dry=Zone.x>513 && Zone.y<468;
                const uint32 Bank=MarginData.kind==Margin::Kind::Cliff ?
                    (Dry ? 0x925743 : 0x6d6a60) : (Dry ? 0x9d754b : 0x696a45);
                const BankStrip Strip(S,Side);
                Strip.Each([&](int,const BankStrip::Section& L,const BankStrip::Section& R)
                {
                    auto Bed=[](BankStrip::Node Node) { return FVector(Node.p.x,Node.p.y,Node.z); };
                    for(int I=0;I<3;++I)
                    {
                        const uint32 Finish=I==2 ? (Dry ? (BankKey|0x896347) : Soil) : (Bank|BankKey);
                        Ribbon(Finish,Bed(L.row[I]),Bed(R.row[I]),Bed(L.row[I+1]),Bed(R.row[I+1]));
                    }
                });
            }
            else Ribbon(Soil,V0,V1,V3,V2);
            if(!OuterSlope::Drawn(S))
            {
                PassShoulder(Sections,S,Side,V3,V2);
                continue;
            }
            const OuterSlope Slope(S,Side);
            for(bool End:{false,true}) OuterSlope::EndCap(S,Side,End,[&](OuterSlope::Vertex W,
                OuterSlope::Vertex X,OuterSlope::Vertex Y,OuterSlope::Vertex Z,Point Facing)
            {
                const auto At=[](OuterSlope::Vertex V){ return FVector(V.p.x,V.p.y,V.z); };
                auto& Face=Sections.FindOrAdd(0x766f5c);
                const auto P=At(W),Q=At(X),R=At(Y),T=At(Z);
                const auto N=(R-P)^(Q-P);
                if(N.X*Facing.x+N.Y*Facing.y>0) Face.Strip(P,Q,R,T);
                else Face.Strip(P,T,R,Q);
            });
            auto Position=[](OuterSlope::Vertex V) { return FVector(V.p.x,V.p.y,V.z); };
            for(int Row=1;Row<OuterSlope::Rows;++Row)
                Ribbon(Soil,Position(Slope.left.v[Row-1]),Position(Slope.right.v[Row-1]),
                            Position(Slope.left.v[Row]),Position(Slope.right.v[Row]));
        }
    }
    Flush();

    // Independent tiles let Unreal cull the distant terrain. Edges share
    // grid coordinates and the diagonal used for placing scenery in Ground().
    // Bake signed depth at each corner of the same triangles used for
    // the bed. No camera-space depth estimate, including at steep shores.
    auto* SurfaceMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Water.M_Water"));
    UMaterialInstanceDynamic* Bodies[3]{};
    constexpr int N=64;
    FIslandSection Water[3];
    auto Wet=[&](int Body,FVector A,FVector B,FVector C,double ZA,double ZB,double ZC)
    {
        if(FMath::Max3(ZA-A.Z,ZB-B.Z,ZC-C.Z)<=0.) return;
        auto& Mesh=Water[Body];
        Mesh.Coordinates.Append({{ZA-A.Z,0},{ZB-B.Z,0},{ZC-C.Z,0}});
        A.Z=ZA; B.Z=ZB; C.Z=ZC;
        Mesh.Triangle(A,B,C);
    };
    auto PublishWater=[&] {
        for(int Body=0;Body<3;++Body)
        {
            auto& Mesh=Water[Body];
            if(Mesh.Positions.IsEmpty()) continue;
            auto* Tile=NewObject<UProceduralMeshComponent>(this);
            Tile->CreationMethod=EComponentCreationMethod::UserConstructionScript;
            Tile->SetupAttachment(GetRootComponent());
            Tile->SetMobility(EComponentMobility::Static);
            Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Tile->SetCanEverAffectNavigation(false);
            Tile->SetCastShadow(false);
            Tile->SetHiddenInSceneCapture(true);
            Tile->ComponentTags.Add(Body==0 ? FName(TEXT("Ocean")) : Body==1 ? FName(TEXT("Lake")) : FName(TEXT("River")));
            Tile->CreateMeshSection(0,Mesh.Positions,Mesh.Indices,Mesh.Normals,Mesh.Coordinates,{},{},false);
            if(!Bodies[Body])
            {
                Bodies[Body]=UMaterialInstanceDynamic::Create(SurfaceMat ? SurfaceMat : Base,this);
                Bodies[Body]->SetScalarParameterValue(TEXT("Body"),float(Body));
            }
            Tile->SetMaterial(0,Bodies[Body]);
            Tile->RegisterComponent();
            Mesh=FIslandSection{};
        }
    };
    // Extend the sea to the horizon without duplicating the coastal grid.
    auto Shelf=[&](double X0,double Y0,double X1,double Y1)
    {
        auto& Wave=Water[0];
        Wave.Strip({X0,Y0,SeaLevel},{X0,Y1,SeaLevel},{X1,Y1,SeaLevel},{X1,Y0,SeaLevel});
        for(int I=0;I<6;++I) Wave.Coordinates.Emplace(20.,0.);
    };
    constexpr double Extent=2*N*Grid;
    Shelf(-52000.,-52000.,52000.,-5*Extent);
    Shelf(-52000.,2*Extent,52000.,52000.);
    Shelf(-52000.,-5*Extent,-5*Extent,2*Extent);
    Shelf(5*Extent,-5*Extent,52000.,2*Extent);
    PublishWater();
    TArray<FVector> Points;
    constexpr int Pitch=N+3;
    Points.SetNumUninitialized(Pitch*Pitch);
    for(int TY=-10;TY<=3;TY++)
    for(int TX=-10;TX<=9;TX++)
    {
        // Overlap by one sample. Normals and soil weights match on both
        // sides of a tile seam, including the steep cut below the summit.
        bool OpenSea=true;
        for(int J=-1;J<=N+1;++J)
        for(int I=-1;I<=N+1;++I)
        {
            const Point P{(TX*N+I)*Grid,(TY*N+J)*Grid};
            const double Bed=TerrainSample(TX*N+I,TY*N+J);
            Points[(J+1)*Pitch+I+1]=FVector(P.x,P.y,Bed);
            OpenSea&=Bed<=SeaLevel-19.99;
        }
        if(OpenSea)
        {
            Shelf(TX*N*Grid,TY*N*Grid,(TX+1)*N*Grid,(TY+1)*N*Grid);
            PublishWater();
            continue;
        }
        // Shared indices replace the old six vertices per cell. The 16 m
        // survey adds four times as many height samples while keeping the
        // visible vertex buffers smaller than the original 32 m tiles.
        auto& Soil=Sections.FindOrAdd(GroundKey);
        const int Stride=N+1;
        Soil.Positions.Reserve(Stride*Stride);
        Soil.Normals.Reserve(Stride*Stride);
        Soil.Coordinates.Reserve(Stride*Stride);
        Soil.Tints.Reserve(Stride*Stride);
        Soil.Indices.Reserve(6*N*N);
        for(int J=0;J<=N;++J)
        for(int I=0;I<=N;++I)
        {
            const int K=(J+1)*Pitch+I+1;
            const FVector P=Points[K];
            const FVector V=((Points[K+1]-Points[K-1])^(Points[K+Pitch]-Points[K-Pitch])).GetSafeNormal();
            const uint32 Tint=TerrainColor({P.X,P.Y},P.Z,V.Size2D());
            Soil.Positions.Add(P*100);
            Soil.Normals.Add(V);
            const double Ridge=(Points[K+1].Z+Points[K-1].Z+Points[K+Pitch].Z+
                                Points[K-Pitch].Z-4.*P.Z)/(4.*Grid);
            const uint8 Visibility=uint8(255.-116.*Smooth((Ridge+.04)*1.52));
            Soil.Coordinates.Emplace(Runoff(TX*N+I,TY*N+J),FMath::Clamp(Ridge,-1.,1.));
            Soil.Tints.Emplace(Tint>>16,(Tint>>8)&255,Tint&255,Visibility);
        }
        auto Face=[&](int U,int V,int W)
        {
            const FVector A=Points[U],B=Points[V],C=Points[W];
            Wet(0,A,B,C,SeaLevel,SeaLevel,SeaLevel);
            if(FMath::Max3(A.Z,B.Z,C.Z)<SeaLevel) return;
            const FVector Centre=(A+B+C)/3;
            auto Index=[](int K) { return (K/Pitch-1)*Stride+(K%Pitch-1); };
            Soil.Indices.Append({Index(U),Index(V),Index(W)});
            if(LakeDistance({Centre.X,Centre.Y})<LakeRadius+120.)
                Wet(1,A,B,C,LakeLevel,LakeLevel,LakeLevel);
            if(RiverDistance({Centre.X,Centre.Y})<162)
            {
                auto Flow=[](FVector V) { return Surface({V.X,V.Y},false)-14.; };
                Wet(2,A,B,C,Flow(A),Flow(B),Flow(C));
            }
        };
        for(int J=0;J<N;J++)
        for(int I=0;I<N;I++)
        {
            const int K=(J+1)*Pitch+I+1;
            Face(K,K+Pitch,K+Pitch+1);
            Face(K,K+Pitch+1,K+1);
        }
        if(Soil.Indices.IsEmpty()) Sections.Remove(GroundKey);
        PublishWater();
        Flush();
    }
}
