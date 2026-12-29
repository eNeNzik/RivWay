#include "InterfaceArt.h"
#include "WorkshopArt.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

THIRD_PARTY_INCLUDES_START
#include <nanosvg.h>
#include <nanosvgrast.h>
THIRD_PARTY_INCLUDES_END

// The cache belongs to the game, including in PIE. Neither a low resolution
// sprite sheet nor the world render percentage determines the HUD resolution.
struct FRivSymbols
{
    TMap<uint64,TStrongObjectPtr<UTexture2D>> Masks;
    NSVGrasterizer* Raster=nsvgCreateRasterizer();
    ~FRivSymbols() { nsvgDeleteRasterizer(Raster); }

    UTexture2D* Get(int Kind,int W,int H)
    {
        const uint64 Key=(uint64(Kind)<<40)|(uint64(W)<<20)|uint64(H);
        if(const auto* Cached=Masks.Find(Key)) return Cached->Get();
        if(!Raster) return nullptr;
        FAnsiString Xml;
        if(Kind>=RivHUD::BadgeCount)
        {
            Xml="<svg width=\"320\" height=\"132\" viewBox=\"0 0 320 132\"><g fill=\"white\">";
            Xml+=RivHUD::Art::Blueprint(Kind-RivHUD::BadgeCount);
        }
        else
        {
            const char* Mark=RivHUD::Art::BadgePath(Kind);
            if(!Mark) return nullptr;
            Xml="<svg width=\"48\" height=\"48\" viewBox=\"0 0 48 48\"><g fill=\"white\">";
            Xml+=Mark;
        }
        Xml+="</g></svg>";
        auto* Drawing=nsvgParse(Xml.GetCharArray().GetData(),"px",96);
        if(!Drawing || !Drawing->shapes)
        {
            if(Drawing) nsvgDelete(Drawing);
            UE_LOG(LogTemp,Error,TEXT("RivWay failed to parse symbol %d"),Kind);
            return nullptr;
        }

        // Integrate each pixel at its real output size. Alpha is coverage in
        // linear space. A white transparent texel avoids dark bilinear fringes.
        const int Samples=W<180 ? 4 : W<480 ? 3 : 2;
        const int Pitch=W*Samples;
        TArray<uint8> Raw,Mask;
        Raw.SetNumUninitialized(Pitch*H*Samples*4);
        nsvgRasterizeFull(Raster,Drawing,0,0,Pitch/Drawing->width,H*Samples/Drawing->height,
            Raw.GetData(),Pitch,H*Samples,Pitch*4);
        nsvgDelete(Drawing);
        Mask.Init(255,W*H*4);
        int Covered=0,Edge=0;
        const int Divisor=255*Samples*Samples;
        for(int Row=0;Row<H;++Row)
            for(int Col=0;Col<W;++Col)
            {
                int V=0;
                for(int Y=0;Y<Samples;++Y)
                {
                    auto* From=&Raw[4*((Row*Samples+Y)*Pitch+Col*Samples)];
                    for(int X=0;X<Samples;++X,From+=4) V+=From[3]*From[0];
                }
                const int A=(V+Divisor/2)/Divisor;
                Mask[(Row*W+Col)*4+3]=uint8(A);
                Covered+=int(A>40);
                Edge+=int(A>2 && A<253);
            }
        if(!Covered)
        {
            UE_LOG(LogTemp,Error,TEXT("RivWay blank UI symbol %d %dx%d"),Kind,W,H);
            return nullptr;
        }
        if(!Edge && W>20)
            UE_LOG(LogTemp,Verbose,TEXT("RivWay pixel-aligned symbol %d at %d"),Kind,W);
        UTexture2D* Texture=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8,NAME_None,MakeArrayView(Mask));
        if(!Texture) return nullptr;
        Texture->NeverStream=true;
        Texture->SRGB=false;
        Texture->Filter=TF_Bilinear;
        Texture->AddressX=TA_Clamp;
        Texture->AddressY=TA_Clamp;
        Texture->UpdateResource();
        // Bound memory across repeated live viewport resizes.
        if(Masks.Num()>=320) Masks.Reset();
        Masks.Emplace(Key,TStrongObjectPtr<UTexture2D>(Texture));
        return Texture;
    }
};

namespace RivHUD
{
UTexture2D* WorldSymbol(FRivGame& Game,int Kind)
{
    if(!Game.Symbols) Game.Symbols=MakeShared<FRivSymbols>();
    return Game.Symbols->Get(Kind,128,128);
}

void Dash::Graphic(int Kind,double X,double Y,double Width,double Height,Color Tint,double Angle)
{
    if(Tint.A<=.001f || Width<=0 || Height<=0 || Kind<0) return;
    if(!G.Symbols) G.Symbols=MakeShared<FRivSymbols>();
    const int W=FMath::Clamp(FMath::RoundToInt(Width*K),3,1536);
    const int Ht=FMath::Clamp(FMath::RoundToInt(Height*K),3,768);
    auto* Texture=G.Symbols->Get(Kind,W,Ht);
    if(!Texture) { G.bCheckOK=false; return; }
    Vec At=Screen(X,Y)-Vec(W*.5,Ht*.5);
    // On a moving map preserve subpixel motion. Stationary controls line up
    // with physical pixels so the compositor doesn't filter them twice.
    if(G.Page!=Page::Map && G.Page!=Page::Road && FMath::Abs(G.Slide)<.003 && G.PageAge>.45)
        At=Vec(FMath::RoundToDouble(At.X),FMath::RoundToDouble(At.Y));
    H.DrawTexture(Texture,At.X,At.Y,W,Ht,0,0,1,1,Tint,BLEND_Translucent,1.f,false,Angle,Vec(.5,.5));
}
void Dash::Proof()
{
    Fill(Color(.014f,.021f,.032f));
    if(G.ProofSheet==2)
    {
        for(int I=0;I<RivWay::StatCount;++I)
            Graphic(BadgeCount+I,354+572*(I%2),128+232*(I/2),466,192,White);
        return;
    }
    for(int I=0;I<BadgeCount;++I)
    {
        constexpr int Columns=(BadgeCount+4)/5;
        const double X=(I%Columns+.5)*1280./Columns,Y=77+131*(I/Columns);
        Badge(I,X,Y,32,White);
        Badge(I,X-24,Y+56,8,Mint);
        Badge(I,X,Y+56,11,White);
        Badge(I,X+29,Y+56,14,Amber);
    }
}
}
