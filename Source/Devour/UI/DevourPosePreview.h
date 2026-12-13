#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/DevourFormComponent.h"
#include "DevourPosePreview.generated.h"

class ADevourCharacter;
class UPointLightComponent;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UTexture2D;
class UTextureRenderTarget2D;
class URetargetComponent;

// a stand-in for the player, far above the level with its own lights, that holds an order's weapon and gets photographed.
// everything is driven by hand because the game is paused while the card is up
UCLASS(NotPlaceable, Transient)
class ADevourPosePreview : public AActor
{
	GENERATED_BODY()

public:

	ADevourPosePreview();

	static constexpr int32 Width = 640;
	static constexpr int32 Height = 800;

	/** null without a player mesh to copy */
	static ADevourPosePreview* Spawn(ADevourCharacter* Player);

	/** takes up the order's weapon and pose. call Capture for the picture */
	void Pose(EDevourForm Form);

	/** photographs the current pose. safe to repeat, the first shot can come out with blurry textures */
	UTexture2D* Capture();

private:

	void Setup(ADevourCharacter* InPlayer);
	void ClearWeapon();

	UPROPERTY(Transient)
	TObjectPtr<ADevourCharacter> Player;

	/** the mannequin that plays the animation */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Source;

	/** what the camera sees, the knight when the player wears it */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(Transient)
	TObjectPtr<URetargetComponent> Retarget;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneCaptureComponent2D> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Target;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Picture;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Weapon;
};
