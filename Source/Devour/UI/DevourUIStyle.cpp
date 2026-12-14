#include "DevourUIStyle.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Fonts/CompositeFont.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "Styling/SlateTypes.h"

namespace DevourUI
{
	const FLinearColor Bone(0.91f, 0.87f, 0.76f);
	const FLinearColor Muted(0.52f, 0.50f, 0.46f);

	void UseStoryFont(UTextBlock* Label)
	{
		// read straight from the ttf, so there's no font asset to import. the folder is staged in DefaultGame.ini
		static const FString Path = FPaths::ProjectContentDir() / TEXT("Devour/UI/Fonts/IMFeENrm28P.ttf");
		static const TSharedPtr<const FCompositeFont> Fell = MakeShared<FStandaloneCompositeFont>(
			TEXT("Regular"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		if (!Label || !FPaths::FileExists(Path)) return;

		const FSlateFontInfo Old = Label->GetFont();
		// fell runs small next to the default at the same size
		FSlateFontInfo Font(Fell, FMath::RoundToInt(Old.Size * 1.15f));
		Font.LetterSpacing = Old.LetterSpacing;
		Label->SetFont(Font);
	}

	UTexture2D* Texture(const TCHAR* Name)
	{
		// Name may carry a subfolder, the asset itself is named after the last part
		const FString Relative(Name);
		const FString Path = FString::Printf(TEXT("/Game/Devour/UI/Textures/%s.%s"), *Relative, *FPaths::GetCleanFilename(Relative));
		return LoadObject<UTexture2D>(nullptr, *Path);
	}

	FSlateBrush ImageBrush(const TCHAR* Name, const FVector2D& Size)
	{
		FSlateBrush Brush;
		if (UTexture2D* Found = Texture(Name))
		{
			Brush.SetResourceObject(Found);
			Brush.ImageSize = Size;
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		return Brush;
	}

	FSlateBrush BoxBrush(const TCHAR* Name, const FMargin& Margin)
	{
		FSlateBrush Brush;
		if (UTexture2D* Found = Texture(*FString::Printf(TEXT("Slices/%s_9s"), Name)))
		{
			Brush.SetResourceObject(Found);
			Brush.ImageSize = FVector2D(Found->GetSizeX(), Found->GetSizeY());
			Brush.DrawAs = ESlateBrushDrawType::Box;
			Brush.Margin = Margin;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		return Brush;
	}

	namespace
	{
		void Apply(UButton* Button, const FSlateBrush& Normal, const FSlateBrush& Hovered, const FSlateBrush& Pressed, const FSlateBrush& Disabled)
		{
			FButtonStyle Style = Button->GetStyle();
			Style.SetNormal(Normal);
			Style.SetHovered(Hovered);
			Style.SetPressed(Pressed);
			Style.SetDisabled(Disabled);
			Style.SetNormalPadding(FMargin(0.0f));
			Style.SetPressedPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
			Button->SetStyle(Style);
		}
	}

	void StyleTextButton(UButton* Button)
	{
		if (!Button)
		{
			return;
		}
		const FSlateNoResource Nothing;
		const FSlateRoundedBoxBrush Hovered(FLinearColor(0.16f, 0.005f, 0.005f, 0.55f), 2.0f);
		const FSlateRoundedBoxBrush Pressed(FLinearColor(0.09f, 0.0f, 0.0f, 0.7f), 2.0f);
		Apply(Button, Nothing, Hovered, Pressed, Nothing);

		FButtonStyle Style = Button->GetStyle();
		Style.SetNormalForeground(FSlateColor(Muted));
		Style.SetHoveredForeground(FSlateColor(Bone));
		Style.SetPressedForeground(FSlateColor(Bone));
		Style.SetDisabledForeground(FSlateColor(Muted));
		Button->SetStyle(Style);
	}

	void StyleButton(UButton* Button)
	{
		if (!Button || !Texture(TEXT("T_Btn_Normal")))
		{
			return;
		}
		const FMargin Slice(0.08f, 0.24f);
		Apply(Button,
			BoxBrush(TEXT("T_Btn_Normal"), Slice),
			BoxBrush(TEXT("T_Btn_Hover"), Slice),
			BoxBrush(TEXT("T_Btn_Pressed"), Slice),
			BoxBrush(TEXT("T_Btn_Disabled"), Slice));
	}

	void StyleLevelButton(UButton* Button)
	{
		if (!Button || !Texture(TEXT("T_LevelCard_Open")))
		{
			return;
		}
		const FMargin Slice(0.11f, 0.26f);
		const FSlateBrush Open = BoxBrush(TEXT("T_LevelCard_Open"), Slice);
		FSlateBrush Hovered = Open;
		Hovered.TintColor = FSlateColor(FLinearColor(1.7f, 1.35f, 1.15f));
		FSlateBrush Pressed = Open;
		Pressed.TintColor = FSlateColor(FLinearColor(0.7f, 0.65f, 0.6f));
		Apply(Button, Open, Hovered, Pressed, BoxBrush(TEXT("T_LevelCard_Locked"), Slice));
	}
}
