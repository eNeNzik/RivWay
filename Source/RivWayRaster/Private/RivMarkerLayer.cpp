#include "RivMarkerLayer.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "GlobalShader.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIStaticStates.h"
#include "SceneViewExtension.h"
#include "ScreenPass.h"
#include "ShaderParameterStruct.h"
#include "TextureResource.h"

IMPLEMENT_MODULE(FDefaultModuleImpl,RivWayRaster)

namespace
{
class FRivSignPS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FRivSignPS);
    SHADER_USE_PARAMETER_STRUCT(FRivSignPS,FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
        SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters,View)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D,SceneZ)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D,SignImage)
        SHADER_PARAMETER_SAMPLER(SamplerState,SignSampler)
        SHADER_PARAMETER(FVector4f,ScreenOrigin)
        SHADER_PARAMETER(FVector4f,Anchor)
        SHADER_PARAMETER(FVector4f,AxisU)
        SHADER_PARAMETER(FVector4f,AxisV)
        SHADER_PARAMETER(FVector4f,Palette)
        SHADER_PARAMETER(FVector4f,Metrics)
        SHADER_PARAMETER(FVector2f,DepthShift)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform,ERHIFeatureLevel::SM5);
    }
};
IMPLEMENT_GLOBAL_SHADER(FRivSignPS,"/Project/Private/RivMarker.usf","MainPS",SF_Pixel);

using ESign=FRivMarker::EStyle;
struct FCard
{
    FRivMarker Sign;
    FTextureRHIRef Texture;
};
struct FInk
{
    TArray<FCard> Cards;
    uint32 Frame=0;
};

struct FProjected
{
    FVector4f Anchor,X,Y;
    FIntRect Bounds;
    double Depth=0;
    const FCard* Card=nullptr;
};

// The centre and the two tangents describe an exact perspective quad.
// Its local origin, not a rounded pixel, is stationary in world space.
bool Project(const FCard& Card,const FSceneView& View,const FMatrix& VP,const FIntRect& Rect,FProjected& Out)
{
    const auto& Sign=Card.Sign;
    const auto& Centre=Sign.Position;
    const FVector4 Clip=VP.TransformFVector4(FVector4(Centre,1.));
    if(Clip.W<60. || Clip.Z<0. || Clip.Z>Clip.W) return false;
    const FVector2D Half(Rect.Width()*.5,Rect.Height()*.5);
    const double Scale=FMath::Min(Rect.Width()/1280.,Rect.Height()/720.);
    const FVector2D Ndc(Clip.X/Clip.W,Clip.Y/Clip.W);
    FVector2D Pixel(Rect.Min.X+Half.X*(1.+Ndc.X),Rect.Min.Y+Half.Y*(1.-Ndc.Y));
    const double Z=Clip.Z/Clip.W;
    const bool Gate=Sign.Style==ESign::Gate;
    if(Gate || Sign.Style==ESign::Event)
    {
        const FRotationMatrix Facing((Centre-View.ViewMatrices.GetViewOrigin()).Rotation());
        const auto Tangent=[&](const FVector& Axis)
        {
            const auto D=VP.TransformFVector4(FVector4(Axis,0.));
            return FVector4f(Half.X*(D.X-Ndc.X*D.W)/Clip.W,-Half.Y*(D.Y-Ndc.Y*D.W)/Clip.W,
                (D.Z-Z*D.W)/Clip.W,D.W/Clip.W);
        };
        Out.X=Tangent(Facing.GetUnitAxis(EAxis::Y)*Sign.Dimensions.X);
        Out.Y=Tangent(-Facing.GetUnitAxis(EAxis::Z)*Sign.Dimensions.Y);
        // Establish a readable lower size on long straights. Keep the
        // physical size in tunnels. The beam itself remains depth-tested.
        if(Out.Y.Y<.01f) return false;
        const double Floor=Sign.bKeepClear ? 0. : (Gate ? 23. : 35.)*Scale;
        const double Height=FMath::Clamp(double(Out.Y.Y),Floor,(Gate ? 61. : 98.)*Scale);
        const float Factor=float(Height/Out.Y.Y);
        Out.X*=Factor;
        Out.Y*=Factor;
    }
    else
    {
        const double RelativeY=(Pixel.Y-Rect.Min.Y-Half.Y)/Scale+360.;
        const double RelativeX=(Pixel.X-Rect.Min.X-Half.X)/Scale;
        if(Sign.Style==ESign::Traffic && RelativeY<115.) return false;
        if(Sign.bKeepClear && FMath::Abs(RelativeX)<204. && RelativeY>105. && RelativeY<280.) return false;
        Pixel.Y+=Sign.VerticalOffset*Scale;
        Out.X=FVector4f(Sign.Dimensions.X*Scale,0,0,0);
        Out.Y=FVector4f(0,Sign.Dimensions.Y*Scale,0,0);
    }
    const double MinW=1.-.5*(FMath::Abs(Out.X.W)+FMath::Abs(Out.Y.W));
    if(MinW<.05) return false;
    const double DX=.5*(FMath::Abs(Out.X.X)+FMath::Abs(Out.Y.X))/MinW+1.;
    const double DY=.5*(FMath::Abs(Out.X.Y)+FMath::Abs(Out.Y.Y))/MinW+1.;
    if(Pixel.X+DX<=Rect.Min.X || Pixel.Y+DY<=Rect.Min.Y ||
       Pixel.X-DX>=Rect.Max.X || Pixel.Y-DY>=Rect.Max.Y) return false;
    Out.Bounds=FIntRect(FMath::FloorToInt(Pixel.X-DX),FMath::FloorToInt(Pixel.Y-DY),
                        FMath::CeilToInt(Pixel.X+DX),FMath::CeilToInt(Pixel.Y+DY));
    Out.Bounds.Clip(Rect);
    Out.Anchor=FVector4f(Pixel.X,Pixel.Y,Z,Sign.Tint.A);
    Out.Depth=Clip.W;
    Out.Card=&Card;
    return Out.Bounds.Width()>0 && Out.Bounds.Height()>0;
}

class FRivLayer final : public FWorldSceneViewExtension,public IRivMarkerLayer
{
    TSharedRef<FInk,ESPMode::ThreadSafe> Ink=MakeShared<FInk,ESPMode::ThreadSafe>();
    bool bWasEmpty=true;
    bool bAudit=FParse::Param(FCommandLine::Get(),TEXT("RivWayMarkerAudit"));

public:
    FRivLayer(const FAutoRegister& Auto,UWorld* World):FWorldSceneViewExtension(Auto,World) {}

    void Submit(TConstArrayView<FRivMarker> Signs) override
    {
        check(IsInGameThread());
        if(Signs.IsEmpty() && bWasEmpty) return;
        bWasEmpty=Signs.IsEmpty();
        struct FPending { FRivMarker Sign; FTextureResource* Resource; };
        TArray<FPending> Next;
        Next.Reserve(Signs.Num());
        for(auto Sign:Signs)
        {
            auto* Resource=Sign.Source ? Sign.Source->GetResource() : nullptr;
            if(!Resource) continue;
            Sign.Source=nullptr;
            Next.Add({Sign,Resource});
        }
        // Update commands and releases share the render queue. Acquire the
        // RHI references here, before any later release of a widget target.
        ENQUEUE_RENDER_COMMAND(RivSignFrame)(
            [Next=MoveTemp(Next),State=Ink,Frame=GFrameNumber](FRHICommandListImmediate&)
            {
                State->Frame=Frame;
                State->Cards.Reset(Next.Num());
                for(const auto& P:Next)
                    if(P.Resource->TextureRHI.IsValid())
                        State->Cards.Add({P.Sign,P.Resource->TextureRHI});
            });
    }

    void SubscribeToPostProcessingPass(EPostProcessingPass Pass,const FSceneView& View,
                                      FPostProcessingPassDelegateArray& Callbacks,bool bEnabled) override
    {
        if(Pass==EPostProcessingPass::Tonemap && bEnabled && !View.bIsSceneCapture &&
           !View.bIsReflectionCapture && !View.bIsPlanarReflection && !Ink->Cards.IsEmpty())
            Callbacks.Add(FPostProcessingPassDelegate::CreateRaw(this,&FRivLayer::Paint));
    }

    FScreenPassTexture Paint(FRDGBuilder& Graph,const FSceneView& View,const FPostProcessMaterialInputs& Inputs)
    {
        const auto Target=Inputs.ReturnUntouchedSceneColorForPostProcessing(Graph);
        const auto* Scene=Inputs.SceneTextures.SceneTextures.GetUniformBuffer();
        if(!Scene || !Target.IsValid() || !Scene->GetContents()->SceneDepthTexture) return Target;
        const auto& Rect=Target.ViewRect;
        const FMatrix VP=View.ViewMatrices.GetWorldToView()*View.ViewMatrices.GetViewToClipNoAA();
        TArray<FProjected,TInlineAllocator<24>> Visible;
        for(const auto& Card:Ink->Cards)
        {
            FProjected P;
            if(Project(Card,View,VP,Rect,P)) Visible.Add(P);
        }
        // Painter's order between cards, actual scene depth for every pixel.
        Visible.Sort([](const FProjected& A,const FProjected& B){ return A.Depth>B.Depth; });
        const auto Jitter=View.ViewMatrices.GetTemporalAAJitter();
        const auto* Map=GetGlobalShaderMap(View.GetFeatureLevel());
        const TShaderMapRef<FRivSignPS> Shader(Map);
        for(const FProjected& P:Visible)
        {
            const auto& Sign=P.Card->Sign;
            auto* Params=Graph.AllocParameters<FRivSignPS::FParameters>();
            Params->View=View.ViewUniformBuffer;
            Params->SceneZ=Scene->GetContents()->SceneDepthTexture;
            Params->SignImage=RegisterExternalTexture(Graph,P.Card->Texture,TEXT("RivSign"));
            Params->SignSampler=TStaticSamplerState<SF_Bilinear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
            Params->ScreenOrigin=FVector4f(Rect.Min.X,Rect.Min.Y,1.f/Rect.Width(),1.f/Rect.Height());
            Params->Anchor=P.Anchor;
            Params->AxisU=P.X;
            Params->AxisV=P.Y;
            Params->DepthShift=FVector2f(.5*Jitter.X,-.5*Jitter.Y);
            const auto SRGB=Sign.Tint.ToFColorSRGB();
            Params->Palette=FVector4f(SRGB.R/255.f,SRGB.G/255.f,SRGB.B/255.f,1.f);
            Params->Metrics=FVector4f(float(Sign.Style),Sign.Level,Sign.Dimensions.X,Sign.Dimensions.Y);
            Params->RenderTargets[0]=FRenderTargetBinding(Target.Texture,ERenderTargetLoadAction::ELoad);
            FPixelShaderUtils::AddFullscreenPass(Graph,Map,RDG_EVENT_NAME("RivWay Markers"),Shader,
                Params,P.Bounds,TStaticBlendState<CW_RGB,BO_Add,BF_One,BF_InverseSourceAlpha>::GetRHI());
            if(bAudit)
                UE_LOG(LogTemp,Display,TEXT("RivWay marker frame=%u style=%d native=%dx%d x=%.3f y=%.3f w=%.3f h=%.3f dist=%.3f"),
                    Ink->Frame,int(Sign.Style),Rect.Width(),Rect.Height(),
                    P.Anchor.X,P.Anchor.Y,P.X.X,P.Y.Y,P.Depth*.01);
        }
        return Target;
    }
};
}

TSharedPtr<IRivMarkerLayer> IRivMarkerLayer::Create(UWorld* World)
{
    if(!World || !FApp::CanEverRender() || GMaxRHIFeatureLevel<ERHIFeatureLevel::SM5) return nullptr;
    TSharedPtr<FRivLayer> Extension=FSceneViewExtensions::NewExtension<FRivLayer>(World);
    return Extension;
}
