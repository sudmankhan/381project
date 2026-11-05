#include "DevourMenuPlayerController.h"
#include "DevourMenuWidget.h"
#include "Core/DevourGameInstance.h"
#include "Blueprint/UserWidget.h"
#include "Components/InputComponent.h"

void ADevourMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	Menu = CreateWidget<UDevourMenuWidget>(this, UDevourMenuWidget::StaticClass());
	Menu->AddToViewport();

	// game+ui so the debug key still reaches us while the menu has focus
	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(Menu->TakeWidget());
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	bShowMouseCursor = true;
}

void ADevourMenuPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	InputComponent->BindKey(EKeys::U, IE_Pressed, this, &ADevourMenuPlayerController::UnlockNextLevel);
}

void ADevourMenuPlayerController::UnlockNextLevel()
{
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		GI->UnlockNextLevel();
	}
}
