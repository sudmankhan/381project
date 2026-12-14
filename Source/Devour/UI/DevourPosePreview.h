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
class UAnimSequence;

/** Menu-only settings; changing these never changes the gameplay attack combo. */
USTRUCT(BlueprintType)
struct FDevourMenuPose
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pose") TObjectPtr<UAnimSequence> Animation;
	/** Used when Animation is empty. Zero selects the first gameplay attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pose", meta=(ClampMin="0")) int32 AttackIndex = 0;
	/** Normalized position: 0=start, 0.5=middle, 1=end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pose", meta=(ClampMin="0", ClampMax="1", UIMin="0", UIMax="1")) float PosePosition = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pose", meta=(Units="deg")) float StartingYaw = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="100", Units="cm")) float CameraDistance = 500;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(Units="cm")) float CameraHeight = 100;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Text") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Text", meta=(MultiLine=true)) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") FLinearColor AccentColor = FLinearColor::White;
};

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
	/** Also works in a menu-only map, using the player's authored Blueprint defaults. */
	static ADevourPosePreview* SpawnForMenu(UWorld* World, ADevourCharacter* Player = nullptr);
	void Rotate(float DeltaYaw);
	void Render();
	UTextureRenderTarget2D* GetTarget() const { return Target; }
	float GetPreviewYaw() const;

	/** takes up the order's weapon and pose. call Capture for the picture */
	void Pose(EDevourForm Form);
	void PoseCustom(EDevourForm Form, const FDevourMenuPose& Settings);

	/** photographs the current pose. safe to repeat, the first shot can come out with blurry textures */
	UTexture2D* Capture();

private:

	void Setup(ADevourCharacter* InPlayer);
	void ClearWeapon();
	void ApplyPose(EDevourForm Form, const FDevourMenuPose* Settings);
	bool bMenuFraming = false;
	float FrameDistance = 500.0f;
	float FrameHeight = 100.0f;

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
