#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"

namespace DevourPreviewImage
{
	// Keep the UI texture and its GPU allocation stable while updating a captured frame.
	inline void Update(TObjectPtr<UTexture2D>& Picture, const TArray<FColor>& Pixels, int32 Width, int32 Height)
	{
		const bool bNew = !Picture;
		if (bNew) Picture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
		if (!Picture) return;
		const SIZE_T Bytes = Pixels.Num() * sizeof(FColor);
		void* Bulk = Picture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Bulk, Pixels.GetData(), Bytes);
		Picture->GetPlatformData()->Mips[0].BulkData.Unlock();
		if (bNew) Picture->UpdateResource();
		else
		{
			uint8* Frame = static_cast<uint8*>(FMemory::Malloc(Bytes));
			FMemory::Memcpy(Frame, Pixels.GetData(), Bytes);
			FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Width, Height);
			Picture->UpdateTextureRegions(0, 1, Region, Width * sizeof(FColor), sizeof(FColor), Frame,
				[](uint8* Data, const FUpdateTextureRegion2D* Regions) { FMemory::Free(Data); delete Regions; });
		}
	}
}
