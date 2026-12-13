#pragma once

#include "CoreMinimal.h"
#include "Combat/DevourAberrationComponent.h"
#include "Combat/DevourFormComponent.h"

class UHorizontalBox;
class UImage;
class UOverlay;
class UProgressBar;
class UWidgetTree;
class UDevourProgressionComponent;

// what the hud icons and the skills screen both need to know about the four powers, so they can't disagree
namespace DevourSkills
{
	constexpr int32 Num = 4;

	const TCHAR* Name(int32 Index);
	const TCHAR* ShortDescription(int32 Index);
	FLinearColor Color(int32 Index);
	/** the order the power comes from, which is also whose weapon goes with it */
	EDevourForm Form(int32 Index);
	EDevourAberration Power(int32 Index);
	/** INDEX_NONE for the base form */
	int32 IndexOf(EDevourForm InForm);

	struct FState
	{
		bool bUnlocked = false;
		bool bEquipped = false;
		bool bActive = false;
		bool bChanneling = false;
		float Remaining = 0.0f;
		FString Status;
	};
	FState Read(const UDevourAberrationComponent* Aberrations, int32 Index);

	struct FSigil
	{
		UOverlay* Stack = nullptr;
		UImage* Art = nullptr;
		UImage* LockedArt = nullptr;
		UProgressBar* Shade = nullptr;
	};

	/** the color sigil, the grey silhouette, and a cooldown shade cut to the same shape */
	FSigil Sigil(UWidgetTree* Tree, const TCHAR* Prefix, int32 Index, float Size);

	/** colour when it can be used, grey while locked or cooling down */
	void ShowSigil(const FSigil& Sigil, const FState& State, float CooldownFraction);

	void FillPips(UWidgetTree* Tree, UHorizontalBox* Row, int32 Index, const UDevourProgressionComponent* Progression);
}
