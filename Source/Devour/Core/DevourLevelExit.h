#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevourLevelExit.generated.h"

class ADevourCharacter;
class ACameraActor;
class UBoxComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UDevourExitMarker;

/** Interaction marker placed at an existing door, preserving its meshes. */
UCLASS()
class ADevourLevelExit : public AActor
{
	GENERATED_BODY()
public:
	ADevourLevelExit();
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	int32 TargetLevelIndex = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "50", Units = "cm"))
	float InteractionRange = 300.0f;
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Exit")
	bool bRequireWaveCompletion = true;
	UPROPERTY(EditInstanceOnly, Category = "Exit")
	TArray<TObjectPtr<AActor>> DoorParts;
	UFUNCTION(BlueprintPure, Category = "Exit")
	bool IsInRange(const ADevourCharacter* Player) const;
	UFUNCTION(BlueprintPure, Category = "Exit")
	bool CanInteract(const ADevourCharacter* Player) const;
	UFUNCTION(BlueprintPure, Category = "Exit")
	FText GetInteractionPrompt(const ADevourCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "Exit")
	bool TryInteract(ADevourCharacter* Player);
protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	// the level is over: look at the door, swing it open and leave a light and a marker on it
	enum class EReveal : uint8 { Idle, Waiting, Playing };
	void HandleEncounterCompleted();
	void StartReveal(ADevourCharacter* Player);
	void ReleaseCamera(float BlendTime);
	EReveal Reveal = EReveal::Idle;
	float RevealClock = 0.0f;
	bool bCameraHeld = false;
	// set when the camera can't blend over from the player, it cuts and glides instead
	bool bCameraCut = false;
	FVector GlideFrom = FVector::ZeroVector;
	FVector GlideTo = FVector::ZeroVector;
	FVector GlideLook = FVector::ZeroVector;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
	TArray<FRotator> ClosedRotations;
	TArray<float> SwingYaws;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<float> LightLevels;
	UPROPERTY() TObjectPtr<class UStaticMesh> BackdropMesh;
	UPROPERTY() TObjectPtr<class UMaterialInterface> BackdropMaterial;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> Camera;
	UPROPERTY(Transient) TObjectPtr<UDevourExitMarker> Marker;
	bool IsEncounterComplete() const;
	bool IsTargetValid() const;
	bool bTravelRequested = false;
};
