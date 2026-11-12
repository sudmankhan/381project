#include "DevourDamageNumber.h"
#include "Components/TextRenderComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

ADevourDamageNumber::ADevourDamageNumber()
{
	PrimaryActorTick.bCanEverTick = true;

	Text = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Text"));
	SetRootComponent(Text);
	Text->SetHorizontalAlignment(EHTA_Center);
	Text->SetVerticalAlignment(EVRTA_TextCenter);
	Text->SetWorldSize(34.0f);
	Text->SetCastShadow(false);
	Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InitialLifeSpan = Lifetime;
}

void ADevourDamageNumber::Init(float Amount, const FColor& Color)
{
	Text->SetText(FText::AsNumber(FMath::RoundToInt(Amount)));
	Text->SetTextRenderColor(Color);
}

void ADevourDamageNumber::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	AddActorWorldOffset(FVector(0.0f, 0.0f, RiseSpeed * DeltaSeconds));

	// shrink out instead of fading, the default text material has no alpha
	const float Alpha = FMath::Clamp(Age / Lifetime, 0.0f, 1.0f);
	SetActorScale3D(FVector(FMath::Lerp(1.0f, 0.4f, Alpha)));

	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		// text renders facing +x, so flip it toward the camera
		SetActorRotation(FRotator(0.0f, Camera->GetCameraRotation().Yaw + 180.0f, 0.0f));
	}
}
