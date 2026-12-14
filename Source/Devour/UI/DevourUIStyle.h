#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"

class UButton;
class UTextBlock;
class UTexture2D;

// the UI art in /Game/Devour/UI/Textures, turned into brushes. every call copes with a missing texture,
// so a widget keeps its plain look instead of drawing white boxes
namespace DevourUI
{
	extern const FLinearColor Bone;
	extern const FLinearColor Muted;

	/** swaps a label to the old print serif, keeping its size and spacing. for titles, banners, story and buttons, not numbers */
	void UseStoryFont(UTextBlock* Label);

	UTexture2D* Texture(const TCHAR* Name);

	/** the whole texture at the given size. draws nothing if the texture is missing */
	FSlateBrush ImageBrush(const TCHAR* Name, const FVector2D& Size);

	/** 9-slice, from the screen-sized copy in Textures/Slices. Margin is the fixed border as a fraction of the texture.
	    slate draws the border at that fraction of the texture's own pixels, which is why the full-size art can't be used */
	FSlateBrush BoxBrush(const TCHAR* Name, const FMargin& Margin);

	/** bare words with no frame, dim until hovered, with a faint blood red wash behind */
	void StyleTextButton(UButton* Button);

	/** the stone button with its normal, hover, pressed and disabled art */
	void StyleButton(UButton* Button);

	/** a level-select slot: open art when enabled, chained art when disabled */
	void StyleLevelButton(UButton* Button);
}
