#include "DevourSkillInfo.h"
#include "DevourUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Combat/DevourProgressionComponent.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"

namespace
{
	const TCHAR* SkillNames[] = { TEXT("Cleave"), TEXT("Feast"), TEXT("Quake"), TEXT("Carapace") };
	const TCHAR* SkillDescriptions[] = { TEXT("Wide slashes"), TEXT("Dash into atkspd and lifesteal"), TEXT("Heavy ground slam"), TEXT("Knockback wave") };
	const FLinearColor LockedColor(0.3f, 0.28f, 0.25f, 0.9f);
	// lighter than locked, so a power on cooldown still reads as one you own
	const FLinearColor CoolingColor(0.65f, 0.65f, 0.65f, 1.0f);

	// the HUD sized copies made by Tools/Make-HudArt.ps1. the full size sigils have no mips and shimmer this small
	FSlateBrush SigilBrush(int32 Index, bool bWhite, float Size)
	{
		return DevourUI::ImageBrush(*FString::Printf(TEXT("Hud/T_Lore_Sigil_%s%s_Hud"), SkillNames[Index], bWhite ? TEXT("_White") : TEXT("")), FVector2D(Size));
	}
}

const TCHAR* DevourSkills::Name(int32 Index) { return SkillNames[Index]; }

const TCHAR* DevourSkills::ShortDescription(int32 Index) { return SkillDescriptions[Index]; }

FLinearColor DevourSkills::Color(int32 Index)
{
	static const FLinearColor Colors[] = {
		FLinearColor(0.85f, 0.36f, 0.18f), FLinearColor(0.48f, 0.73f, 0.32f),
		FLinearColor(0.72f, 0.49f, 0.22f), FLinearColor(0.36f, 0.61f, 0.77f)
	};
	return Colors[Index];
}

EDevourForm DevourSkills::Form(int32 Index) { return static_cast<EDevourForm>(Index + 1); }

EDevourAberration DevourSkills::Power(int32 Index) { return UDevourProgressionComponent::AberrationForClass(Form(Index)); }

int32 DevourSkills::IndexOf(EDevourForm InForm)
{
	const int32 Index = static_cast<int32>(InForm) - 1;
	return Index >= 0 && Index < Num ? Index : INDEX_NONE;
}

DevourSkills::FState DevourSkills::Read(const UDevourAberrationComponent* Aberrations, int32 Index)
{
	FState State;
	const EDevourAberration Aberration = Power(Index);
	if (Aberrations)
	{
		State.bUnlocked = Aberrations->IsAberrationUnlocked(Aberration);
		State.bEquipped = Aberrations->GetEquipped() == Aberration;
		State.bActive = Aberrations->GetActiveAberration() == Aberration;
		State.bChanneling = Aberration == EDevourAberration::Quake && Aberrations->IsChanneling();
		State.Remaining = Aberrations->GetCooldownRemaining(Aberration);
	}

	State.Status = State.bUnlocked ? FString(TEXT("Learned")) : TEXT("LOCKED - Devour matching elite");
	if (State.bChanneling) State.Status = TEXT("CHANNELING");
	else if (State.bActive) State.Status = TEXT("ACTIVE");
	else if (State.Remaining > 0) State.Status = FString::Printf(TEXT("%sRecovering  %.1fs"), State.bEquipped ? TEXT("[RMB] ") : TEXT(""), State.Remaining);
	else if (State.bEquipped && Aberrations->IsAberrationActive()) State.Status = TEXT("Another power is already active!");
	else if (State.bEquipped) State.Status = TEXT("[RMB] READY");
	return State;
}

DevourSkills::FSigil DevourSkills::Sigil(UWidgetTree* Tree, const TCHAR* Prefix, int32 Index, float Size)
{
	FSigil Result;
	Result.Stack = Tree->ConstructWidget<UOverlay>();
	auto Layer = [&Result](UWidget* Widget)
	{
		UOverlaySlot* Slot = Result.Stack->AddChildToOverlay(Widget);
		Slot->SetHorizontalAlignment(HAlign_Fill);
		Slot->SetVerticalAlignment(VAlign_Fill);
	};
	Result.Art = Tree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("%sArt%d"), Prefix, Index));
	Result.Art->SetBrush(SigilBrush(Index, false, Size));
	Layer(Result.Art);
	Result.LockedArt = Tree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("%sLockedArt%d"), Prefix, Index));
	Result.LockedArt->SetBrush(SigilBrush(Index, true, Size));
	Result.LockedArt->SetColorAndOpacity(LockedColor);
	Result.LockedArt->SetVisibility(ESlateVisibility::Collapsed);
	Layer(Result.LockedArt);
	Result.Shade = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("%sShade%d"), Prefix, Index));
	FSlateBrush Nothing;
	Nothing.DrawAs = ESlateBrushDrawType::NoDrawType;
	Result.Shade->SetWidgetStyle(FProgressBarStyle().SetBackgroundImage(Nothing).SetFillImage(SigilBrush(Index, false, Size)));
	// masked from the top, so the icon clears from the bottom up as the cooldown drains
	Result.Shade->SetBarFillType(EProgressBarFillType::TopToBottom);
	Result.Shade->SetBarFillStyle(EProgressBarFillStyle::Mask);
	Result.Shade->SetBorderPadding(FVector2D::ZeroVector);
	Result.Shade->SetFillColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));
	Result.Shade->SetPercent(0.0f);
	Layer(Result.Shade);
	return Result;
}

void DevourSkills::ShowSigil(const FSigil& Sigil, const FState& State, float CooldownFraction)
{
	const bool bCooling = State.bUnlocked && State.Remaining > 0.0f;
	const bool bGrey = !State.bUnlocked || bCooling;
	Sigil.Art->SetVisibility(bGrey ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Sigil.LockedArt->SetVisibility(bGrey ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Sigil.LockedArt->SetColorAndOpacity(bCooling ? CoolingColor : LockedColor);
	Sigil.Shade->SetPercent(bCooling ? CooldownFraction : 0.0f);
}

void DevourSkills::FillPips(UWidgetTree* Tree, UHorizontalBox* Row, int32 Index, const UDevourProgressionComponent* Progression)
{
	const int32 MaxRank = Progression ? FMath::Max(0, Progression->GetMaxRank()) : 3;
	const int32 Rank = Progression ? Progression->GetRank(Form(Index)) : 0;
	if (Row->GetChildrenCount() != MaxRank)
	{
		Row->ClearChildren();
		const bool bArt = DevourUI::Texture(TEXT("Hud/T_HUD_Pip_Empty")) != nullptr;
		for (int32 Pip = 0; Pip < MaxRank; ++Pip)
		{
			UBorder* Mark = Tree->ConstructWidget<UBorder>();
			Mark->SetBrush(FSlateColorBrush(FLinearColor::White));
			USizeBox* Box = Tree->ConstructWidget<USizeBox>();
			Box->SetWidthOverride(bArt ? 22 : 24);
			Box->SetHeightOverride(bArt ? 22 : 9);
			Box->AddChild(Mark);
			Row->AddChildToHorizontalBox(Box)->SetPadding(FMargin(0, 0, 5, 0));
		}
	}
	for (int32 Pip = 0; Pip < MaxRank; ++Pip)
	{
		USizeBox* Box = CastChecked<USizeBox>(Row->GetChildAt(Pip));
		UBorder* Mark = CastChecked<UBorder>(Box->GetChildAt(0));
		const bool bFull = Pip < Rank;
		if (UTexture2D* Art = DevourUI::Texture(bFull ? TEXT("Hud/T_HUD_Pip_Full") : TEXT("Hud/T_HUD_Pip_Empty")))
		{
			if (Mark->Background.GetResourceObject() != Art)
			{
				Mark->SetBrushFromTexture(Art);
			}
			Mark->SetBrushColor(bFull ? FLinearColor::White : FLinearColor(0.8f, 0.8f, 0.8f));
		}
		else
		{
			Mark->SetBrushColor(bFull ? Color(Index) : FLinearColor(.15f, .13f, .11f));
		}
	}
	DevourUI::SetTooltipText(Row, FText::FromString(FString::Printf(TEXT("Power rank %d of %d. Devour this family's elites to grow its Aberration."), Rank, MaxRank)));
}
