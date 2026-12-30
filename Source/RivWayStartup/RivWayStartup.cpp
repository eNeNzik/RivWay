#include "NightDrive.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/App.h"
#include "Modules/ModuleManager.h"
#include "PreLoadScreenBase.h"
#include "PreLoadScreenManager.h"

#if !UE_BUILD_SHIPPING
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Rendering/SlateRenderer.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "Slate/SlateViewportProvider.h"
#endif

namespace RivWayStartup
{
// The manager owns this screen, runs Slate on its loading thread and stops it
// after the initial map's BeginPlay. Never hold up the garage for a timer.
class FStartupScreen final : public FPreLoadScreenBase
{
    TSharedRef<SNightDrive> Panel=SNew(SNightDrive);
public:
    virtual TSharedPtr<SWidget> GetWidget() override { return Panel; }
    virtual const TSharedPtr<const SWidget> GetWidget() const override { return Panel; }

#if !UE_BUILD_SHIPPING
    // The regular in-game screenshot path starts after this screen is gone.
    FDelegateHandle Capture;
    int32 Frames=0;
    struct FSnapshot
    {
        FIntPoint Size{};
        TArray<FColor> Pixels;
    } Shots[2];
    virtual void OnPlay(TWeakPtr<SWindow> TargetWindow) override
    {
        FPreLoadScreenBase::OnPlay(TargetWindow);
        if(!FParse::Param(FCommandLine::Get(),TEXT("RivWayStartupCapture"))) return;
        Capture=FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddLambda(
            [this](SWindow& Window,ISlateViewportProvider& Viewport)
            {
                if(OwningWindow.Pin().Get()!=&Window) return;
                ++Frames;
                if(Frames!=8 && Frames!=52) return;
                FRHITexture* Texture=Viewport.GetBackBufferResource();
                if(!Texture) return;
                FSnapshot& Shot=Shots[Frames==8 ? 0 : 1];
                Shot.Size=Texture->GetSizeXY();
                FRHICommandListImmediate::Get().ReadSurfaceData(Texture,FIntRect(FIntPoint::ZeroValue,Shot.Size),
                                                               Shot.Pixels,FReadSurfaceDataFlags());
            });
    }

    virtual void OnStop() override
    {
        if(!Capture.IsValid()) return;
        FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().Remove(Capture);
        FlushRenderingCommands();
        for(int32 I=0; I<2; ++I)
        {
            FSnapshot& Shot=Shots[I];
            if(Shot.Pixels.IsEmpty() || Shot.Pixels.Num()!=Shot.Size.X*Shot.Size.Y) continue;
            for(FColor& Pixel : Shot.Pixels) Pixel.A=255;
            TArray64<uint8> PNG;
            FImageUtils::PNGCompressImageArray(Shot.Size.X,Shot.Size.Y,Shot.Pixels,PNG);
            FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Startup-%d.png"),I)));
        }
        UE_LOG(LogTemp,Display,TEXT("RivWay startup animation | frames=%d"),Frames);
    }
#endif
};
}

class FRivWayStartupModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        if(!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) return;
        if(FPreLoadScreenManager* Manager=FPreLoadScreenManager::Get())
            Manager->RegisterPreLoadScreen(MakeShared<RivWayStartup::FStartupScreen>());
    }
};

IMPLEMENT_MODULE(FRivWayStartupModule,RivWayStartup)
