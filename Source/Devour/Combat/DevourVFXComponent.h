#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourAberrationComponent.h"
#include "TimerManager.h"
#include "DevourVFXComponent.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UDevourHealthComponent;

/** Player presentation, independent of the equipped weapon and combat damage. */
UCLASS(ClassGroup=(Devour), meta=(BlueprintSpawnableComponent))
class UDevourVFXComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UDevourVFXComponent();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Devour") TObjectPtr<UNiagaraSystem> DevourEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Healing") TObjectPtr<UNiagaraSystem> HealingEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Quake") TObjectPtr<UNiagaraSystem> QuakeExplosion;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Quake") TObjectPtr<UNiagaraSystem> QuakeChargeAura;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Buffs") TMap<EDevourAberration, TObjectPtr<UNiagaraSystem>> BuffAuras;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Devour") FVector DevourScale = FVector::OneVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Healing") FVector HealingScale = FVector::OneVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Buffs") FVector AuraScale = FVector::OneVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Quake") FVector ExplosionScale = FVector::OneVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Healing", meta=(ClampMin=".1", Units="s")) float HealingDuration = 1.5f;
	/** Caps runaway looping burst assets; naturally completed systems clean up earlier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Devour", meta=(ClampMin=".1", Units="s")) float DevourLifetime = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX|Quake", meta=(ClampMin=".1", Units="s")) float ExplosionLifetime = 3.0f;
	UFUNCTION(BlueprintCallable, Category="VFX") void PlayDevour();
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UNiagaraComponent* Attach(UNiagaraSystem* System, const FVector& Scale);
	bool CanPlay() const;
	void StopEffects();
	void StopHealing();
	static void Stop(UNiagaraComponent* Component);
	void LimitLifetime(UNiagaraComponent* Component, float Seconds);
	UFUNCTION() void Healed(UDevourHealthComponent* Health, float NewHealth, float Delta);
	UFUNCTION() void Activated(EDevourAberration Power);
	UFUNCTION() void Ended(EDevourAberration Power);
	UFUNCTION() void QuakeResolved(int32 HitCount);
	UFUNCTION() void Died(UDevourHealthComponent* Health, AActor* Killer);
	UFUNCTION() void AuraFinished(UNiagaraComponent* Component);
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> Healing;
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> Buff;
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> Charge;
	TArray<TWeakObjectPtr<UNiagaraComponent>> Bursts;
	EDevourAberration AuraPower = EDevourAberration::None;
	FTimerHandle HealingTimer;
};
