#pragma once

#include "Engine/Texture2D.h"
#include "Serialization/BulkDataScopedLock.h"
#include "TextureResource.h"

namespace RivTextures
{
// Only for generated single-mip data: screen-sized vector masks and exact
// lookup tables used by the planting shaders. Authored surfaces stream.
inline UTexture2D* Linear(int32 Width,int32 Height,EPixelFormat Format,
                          TConstArrayView64<uint8> Pixels,TextureFilter Filter)
{
    // In UE 5.9 CreateTransient with initial data uploads immediately.
    // Changing the sampler and uploading a second time then flushes the
    // entire render queue. Populate the allocated mip before the first
    // upload instead, particularly when a new icon enters the viewport.
    auto* Image=UTexture2D::CreateTransient(Width,Height,Format);
    if(!Image) return nullptr;
    {
        TBulkDataScopedWriteLock<uint8> Mip(Image->GetPlatformData()->Mips[0].BulkData);
        if(!ensure(Mip.Num()==Pixels.Num() && Mip.GetData())) return nullptr;
        FMemory::Memcpy(Mip.GetData(),Pixels.GetData(),SIZE_T(Pixels.Num()));
    }
    Image->SRGB=false;
    Image->NeverStream=true;
    Image->Filter=Filter;
    Image->AddressX=TA_Clamp;
    Image->AddressY=TA_Clamp;
    Image->UpdateResource();
    return Image;
}
}
