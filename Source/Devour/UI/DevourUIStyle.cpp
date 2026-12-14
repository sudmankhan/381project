#include "DevourUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/UserWidget.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Brushes/SlateColorBrush.h"
#include "Fonts/CompositeFont.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "Styling/SlateTypes.h"
#include "Styling/CoreStyle.h"

namespace DevourUI
{
	const FLinearColor Bone(0.91f, 0.87f, 0.76f);
	const FLinearColor Muted(0.52f, 0.50f, 0.46f);

	FSlateFontInfo GameFont(float Size)
	{
		// read straight from the ttf, so there's no font asset to import. the folder is staged in DefaultGame.ini
		static const FString Path = FPaths::ProjectContentDir() / TEXT("Devour/UI/Fonts/IMFeENrm28P.ttf");
		static const TSharedPtr<const FCompositeFont> Fell = MakeShared<FStandaloneCompositeFont>(
			TEXT("Regular"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		// fell runs small next to the default at the same size
		return FPaths::FileExists(Path) ? FSlateFontInfo(Fell, FMath::RoundToInt(Size * 1.15f))
			: FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), FMath::RoundToInt(Size));
	}

	void UseStoryFont(UTextBlock* Label)
	{
		if (!Label) return;
		const FSlateFontInfo Old = Label->GetFont();
		const FSlateFontInfo Shared = GameFont(Old.Size);
		FSlateFontInfo Font = Old;
		// Existing headings already use this font. Preserve their size when a whole screen is restyled.
		const bool bAlreadyShared = Old.GetCompositeFont() == Shared.GetCompositeFont();
		Font.FontObject = Shared.FontObject;
		Font.CompositeFont = Shared.CompositeFont;
		Font.TypefaceFontName = Shared.TypefaceFontName;
		if (!bAlreadyShared) Font.Size = Shared.Size;
		Label->SetFont(Font);
	}

	void ApplyGameFont(UWidgetTree* Tree)
	{
		if (!Tree) return;
		Tree->ForEachWidget([](UWidget* Widget)
		{
			if (UTextBlock* Label = Cast<UTextBlock>(Widget)) UseStoryFont(Label);
			if (UUserWidget* Nested = Cast<UUserWidget>(Widget)) ApplyGameFont(Nested->WidgetTree);
		});
	}

	void SetTooltipText(UWidget* Widget, const FText& Text)
	{
		if (!Widget) return;
		UWidgetTree* Tree = Widget->GetTypedOuter<UWidgetTree>();
		if (!Tree) { Widget->SetToolTipText(Text); return; }
		UBorder* Frame = Cast<UBorder>(Widget->GetToolTip());
		UTextBlock* Label = Frame ? Cast<UTextBlock>(Frame->GetContent()) : nullptr;
		if (!Label)
		{
			Frame = Tree->ConstructWidget<UBorder>();
			Frame->SetBrush(FSlateColorBrush(FLinearColor(.02f, .017f, .015f, .98f)));
			Frame->SetPadding(FMargin(14, 10));
			Label = Tree->ConstructWidget<UTextBlock>();
			Label->SetFont(GameFont(12.f));
			Label->SetColorAndOpacity(Bone);
			Label->SetAutoWrapText(true);
			Label->SetWrapTextAt(360.f);
			Frame->SetContent(Label);
			Widget->SetToolTip(Frame);
		}
		Label->SetText(Text);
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
