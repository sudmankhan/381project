#include "DevourVFXComponent.h"
#include "DevourHealthComponent.h"
#include "DevourCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

UDevourVFXComponent::UDevourVFXComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Devour(TEXT("/Game/Free_Spells/VFX_Niagara/NS_Free_Spells_LevelUp"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Heal(TEXT("/Game/Free_Spells/VFX_Niagara/NS_Free_Spells_Buff_Healing"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Explosion(TEXT("/Game/Free_Spells/VFX_Niagara/NS_Free_Spells_Explosion"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Fire(TEXT("/Game/Free_Spells/VFX_Niagara/NS_Free_Spells_Aura_Fire"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Air(TEXT("/Game/Free_Spells/VFX_Niagara/NS_Free_Spells_Aura_Air"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Lightning(TEXT("/Game/Free_Spells/VFX_Niagara/NS_Free_Spells_Aura_Lightning"));
	DevourEffect = Devour.Object;
	HealingEffect = Heal.Object;
	QuakeExplosion = Explosion.Object;
	QuakeChargeAura = Lightning.Object;
	BuffAuras.Add(EDevourAberration::Cleave, Fire.Object);
	BuffAuras.Add(EDevourAberration::Feast, Air.Object);
}

void UDevourVFXComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UDevourHealthComponent* Health = GetOwner()->FindComponentByClass<UDevourHealthComponent>())
	{
		Health->OnHealed.AddUniqueDynamic(this, &UDevourVFXComponent::Healed);
		Health->OnDeath.AddUniqueDynamic(this, &UDevourVFXComponent::Died);
	}
	if (UDevourAberrationComponent* Powers = GetOwner()->FindComponentByClass<UDevourAberrationComponent>())
	{
		Powers->OnActivated.AddUniqueDynamic(this, &UDevourVFXComponent::Activated);
		Powers->OnEnded.AddUniqueDynamic(this, &UDevourVFXComponent::Ended);
		Powers->OnQuakeResolved.AddUniqueDynamic(this, &UDevourVFXComponent::QuakeResolved);
	}
}

bool UDevourVFXComponent::CanPlay() const
{
	if (!IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed() || !GetWorld() || GetWorld()->bIsTearingDown || GetNetMode() == NM_DedicatedServer) return false;
	const UDevourHealthComponent* Health = GetOwner()->FindComponentByClass<UDevourHealthComponent>();
	return !Health || !Health->IsDead();
}

UNiagaraComponent* UDevourVFXComponent::Attach(UNiagaraSystem* System, const FVector& Scale)
{
	if (!System || !CanPlay()) return nullptr;
	FVector Offset = FVector::ZeroVector;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner())) Offset.Z = -Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return UNiagaraFunctionLibrary::SpawnSystemAttached(System, GetOwner()->GetRootComponent(), NAME_None,
		Offset, FRotator::ZeroRotator, Scale, EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None, true, false);
}

void UDevourVFXComponent::LimitLifetime(UNiagaraComponent* Component, float Seconds)
{
	if (!Component) return;
	Bursts.RemoveAll([](const auto& Entry) { return !Entry.IsValid(); });
	Bursts.Add(Component);
	Component->SetAutoDestroy(true);
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Component,
		[Component]() { Component->DestroyComponent(); }), FMath::Max(Seconds, .1f), false);
}

void UDevourVFXComponent::PlayDevour()
{
	LimitLifetime(Attach(DevourEffect, DevourScale), DevourLifetime);
}

void UDevourVFXComponent::Healed(UDevourHealthComponent*, float, float Delta)
{
	if (Delta <= 0 || !CanPlay() || !HealingEffect) return;
	if (!IsValid(Healing) || Healing->GetAsset() != HealingEffect)
	{
		Stop(Healing);
		Healing = Attach(HealingEffect, HealingScale);
	}
	else Healing->Activate(true);
	GetWorld()->GetTimerManager().SetTimer(HealingTimer, this, &UDevourVFXComponent::StopHealing, FMath::Max(HealingDuration, .1f), false);
}

void UDevourVFXComponent::Stop(UNiagaraComponent* Component)
{
	if (IsValid(Component)) Component->DestroyComponent();
}

void UDevourVFXComponent::StopHealing()
{
	Stop(Healing); Healing = nullptr;
}

void UDevourVFXComponent::Activated(EDevourAberration Power)
{
	if (!CanPlay()) return;
	Stop(Buff); Buff = nullptr; AuraPower = EDevourAberration::None;
	Stop(Charge); Charge = nullptr;
	const UDevourAberrationComponent* Powers = GetOwner()->FindComponentByClass<UDevourAberrationComponent>();
	if (Powers && Powers->GetActiveAberration() == Power)
	{
		if (const auto* System = BuffAuras.Find(Power)) Buff = Attach(System->Get(), AuraScale);
		AuraPower = Power;
	}
	if (Power == EDevourAberration::Quake && Powers && Powers->IsChanneling()) Charge = Attach(QuakeChargeAura, AuraScale);
	if (Buff) Buff->OnSystemFinished.AddUniqueDynamic(this, &UDevourVFXComponent::AuraFinished);
	if (Charge) Charge->OnSystemFinished.AddUniqueDynamic(this, &UDevourVFXComponent::AuraFinished);
}

void UDevourVFXComponent::AuraFinished(UNiagaraComponent* Component)
{
	// Also support finite aura assets: replay them only while their actual buff/charge is running.
	if (!CanPlay()) return;
	const TWeakObjectPtr<UNiagaraComponent> Weak(Component);
	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Weak]()
	{
		if (!Weak.IsValid() || !CanPlay()) return;
		const auto* Powers = GetOwner()->FindComponentByClass<UDevourAberrationComponent>();
		if (!Powers) return;
		if ((Buff == Weak.Get() && AuraPower != EDevourAberration::None && Powers->GetActiveAberration() == AuraPower) ||
			(Charge == Weak.Get() && Powers->IsChanneling())) Weak->Activate(true);
	}));
}

void UDevourVFXComponent::Ended(EDevourAberration Power)
{
	if (Power == AuraPower) { Stop(Buff); Buff = nullptr; AuraPower = EDevourAberration::None; }
}

void UDevourVFXComponent::QuakeResolved(int32)
{
	Stop(Charge); Charge = nullptr;
	if (!CanPlay() || !QuakeExplosion) return;
	const auto* Powers = GetOwner()->FindComponentByClass<UDevourAberrationComponent>();
	if (!Powers) return;
	FVector Location = Powers->GetQuakeImpactLocation();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourQuakeVFX), false, GetOwner());
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Location + FVector(0, 0, 100), Location - FVector(0, 0, 500),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params)) Location = Hit.ImpactPoint;
	UNiagaraComponent* Burst = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), QuakeExplosion,
		Location + FVector(0, 0, 2), GetOwner()->GetActorRotation(), ExplosionScale, true, true, ENCPoolMethod::None, false);
	LimitLifetime(Burst, ExplosionLifetime);
}

void UDevourVFXComponent::StopEffects()
{
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(HealingTimer);
	StopHealing(); Stop(Buff); Buff = nullptr; Stop(Charge); Charge = nullptr;
	AuraPower = EDevourAberration::None;
	for (const auto& Burst : Bursts) Stop(Burst.Get());
	Bursts.Reset();
}

void UDevourVFXComponent::Died(UDevourHealthComponent*, AActor*) { StopEffects(); }

void UDevourVFXComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopEffects();
	if (UDevourHealthComponent* Health = GetOwner()->FindComponentByClass<UDevourHealthComponent>())
	{
		Health->OnHealed.RemoveDynamic(this, &UDevourVFXComponent::Healed);
		Health->OnDeath.RemoveDynamic(this, &UDevourVFXComponent::Died);
	}
	if (UDevourAberrationComponent* Powers = GetOwner()->FindComponentByClass<UDevourAberrationComponent>())
	{
		Powers->OnActivated.RemoveDynamic(this, &UDevourVFXComponent::Activated);
		Powers->OnEnded.RemoveDynamic(this, &UDevourVFXComponent::Ended);
		Powers->OnQuakeResolved.RemoveDynamic(this, &UDevourVFXComponent::QuakeResolved);
	}
	Super::EndPlay(Reason);
}
