#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "DevourSkillPreview.generated.h"

class UGameInstance;
class ADevourCharacter;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UTexture2D;

/** A disposable, controller-free arena. Powers run here, never on the player's save or gameplay world. */
UCLASS()
class UDevourSkillPreview : public UObject
{
	GENERATED_BODY()
public:
	bool Start(int32 Skill);
	void Advance(float DeltaSeconds);
	void Stop();
	UTextureRenderTarget2D* GetTarget() const { return Target; }
	ADevourCharacter* GetDemoPlayer() const { return Player; }
	UTexture2D* GetPicture() const { return Picture; }
private:
	void ResetActors();
	void ReadPicture();
	UPROPERTY(Transient) TObjectPtr<UGameInstance> Instance;
	UPROPERTY(Transient) TObjectPtr<ADevourCharacter> Player;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Actors;
	UPROPERTY(Transient) TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Target;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Picture;
	int32 Index = 0;
	float Age = 0;
	float NextAttack = 1.0f;
	float Accumulator = 0;
	bool bActivated = false;
};
