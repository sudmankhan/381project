#include "DevourAberrationComponent.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourProgressionComponent.h"
#include "DevourGroundMarker.h"
#include "Core/DevourGameInstance.h"
#include "Audio/DevourAudio.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/RootMotionSource.h"

namespace
{
	FDevourAberrationData MakeAberration(const TCHAR* Name, float Cooldown, float Duration)
	{
		FDevourAberrationData Data;
		Data.DisplayName = FText::FromString(Name);
		Data.Cooldown = Cooldown;
		Data.Duration = Duration;
		return Data;
	}
}

UDevourAberrationComponent::UDevourAberrationComponent()
{
	// only ticks while quake channels
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	// placeholder cooldowns, long on purpose. tune in bp
	//                                                  name       cooldown duration
	Aberrations.Add(EDevourAberration::Cleave,   MakeAberration(TEXT("Cleave"),   20.f, 5.f));
	Aberrations.Add(EDevourAberration::Feast,    MakeAberration(TEXT("Feast"),    20.f, 6.f));
	Aberrations.Add(EDevourAberration::Quake,    MakeAberration(TEXT("Quake"),    15.f, 0.f));
	// instant knockback wave, no active window
	Aberrations.Add(EDevourAberration::Carapace, MakeAberration(TEXT("Carapace"), 6.f, 0.f));
}

void UDevourAberrationComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		for (const EDevourAberration Power : GI->UnlockedAberrations)
		{
			if (Aberrations.Contains(Power)) UnlockedAberrations.Add(Power);
		}
		if (IsAberrationUnlocked(GI->EquippedAberration)) Equipped = GI->EquippedAberration;
	}

	if (const AActor* Owner = GetOwner())
	{
		if (UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>())
		{
			Melee->OnAttackHit.AddDynamic(this, &UDevourAberrationComponent::HandleAttackHit);
		}
	}
}

float UDevourAberrationComponent::GetCooldownRemaining(EDevourAberration Aberration) const
{
	const UWorld* World = GetWorld();
	const double* Ready = ReadyTime.Find(Aberration);
	if (!World || !Ready)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(*Ready - World->GetTimeSeconds()));
}

bool UDevourAberrationComponent::IsAberrationUnlocked(EDevourAberration Aberration) const
{
	return Aberration == EDevourAberration::None || (Aberrations.Contains(Aberration) && UnlockedAberrations.Contains(Aberration));
}

bool UDevourAberrationComponent::UnlockAberration(EDevourAberration Aberration)
{
	if (!Aberrations.Contains(Aberration) || UnlockedAberrations.Contains(Aberration)) return false;
	UnlockedAberrations.Add(Aberration);
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		GI->UnlockedAberrations.Add(Aberration);
	}
	return true;
}

void UDevourAberrationComponent::Equip(EDevourAberration Aberration)
{
	if (!IsAberrationUnlocked(Aberration))
	{
		return;
	}

	if (Aberration != Equipped)
	{
		Equipped = Aberration;
		if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
		{
			GI->EquippedAberration = Equipped;
		}
		if (DevourAudio::Classify(GetOwner()) == DevourAudio::EKind::Player)
		{
			DevourAudio::Play2D(this, DevourAudio::ESound::AberEquip);
		}
		OnEquipped.Broadcast(Equipped);
	}
}

bool UDevourAberrationComponent::TryActivate()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || bActive || bChanneling || !IsAberrationUnlocked(Equipped))
	{
		return false;
	}

	const FDevourAberrationData* Data = GetEquippedData();
	if (!Data || GetCooldownRemaining(Equipped) > 0.0f)
	{
		// pressed too early, a dull click so the player knows it was heard
		if (Data && DevourAudio::Classify(Owner) == DevourAudio::EKind::Player)
		{
			DevourAudio::Play2D(this, DevourAudio::ESound::DevourDenied);
		}
		return false;
	}

	if (const UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>(); Health && Health->IsDead())
	{
		return false;
	}

	// swing and aberration would fight over the same animation slot. carapace is the way out of a crowd,
	// so it wins: it drops the swing instead of waiting for it
	UDevourMeleeComponent* Swing = Owner->FindComponentByClass<UDevourMeleeComponent>();
	if (Swing && Swing->IsAttacking())
	{
		if (Equipped != EDevourAberration::Carapace)
		{
			return false;
		}
		// every other refusal is above this, so a press that does nothing never costs the swing
		Swing->CancelAttack();
	}

	// devoured elites rank up the matching aberration, read once here
	ActiveRank = 0;
	if (const UDevourProgressionComponent* Progression = Owner->FindComponentByClass<UDevourProgressionComponent>())
	{
		ActiveRank = Progression->GetRankForAberration(Equipped);
	}
	float Cooldown = Data->Cooldown;
	float Duration = Data->Duration;
	switch (Equipped)
	{
	case EDevourAberration::Cleave:
		Duration += Cleave.DurationPerRank * ActiveRank;
		break;
	case EDevourAberration::Feast:
		Duration += Feast.DurationPerRank * ActiveRank;
		break;
	case EDevourAberration::Carapace:
		Cooldown = FMath::Max(Cooldown - Carapace.CooldownReductionPerRank * ActiveRank, 0.5f);
		break;
	default:
		break;
	}

	// the effect goes first so a swing that can't start doesn't burn the cooldown
	switch (Equipped)
	{
	case EDevourAberration::Cleave:
		if (!DoCleave())
		{
			return false;
		}
		break;
	case EDevourAberration::Feast:
		DoFeast();
		break;
	case EDevourAberration::Quake:
		DoQuake();
		break;
	case EDevourAberration::Carapace:
		DoCarapace();
		break;
	default:
		break;
	}

	ReadyTime.Add(Equipped, World->GetTimeSeconds() + Cooldown);

	if (Duration > 0.0f)
	{
		bActive = true;
		ActiveAberration = Equipped;
		World->GetTimerManager().SetTimer(ActiveTimer, this, &UDevourAberrationComponent::EndActive, Duration, false);
	}

	ApplyBuffs();
	switch (Equipped)
	{
	case EDevourAberration::Cleave:    DevourAudio::PlayFrom(Owner, DevourAudio::ESound::AberCleave); break;
	case EDevourAberration::Feast:     DevourAudio::PlayFrom(Owner, DevourAudio::ESound::AberFeast); break;
	case EDevourAberration::Quake:     DevourAudio::PlayFrom(Owner, DevourAudio::ESound::AberQuake); break;
	case EDevourAberration::Carapace:  DevourAudio::PlayFrom(Owner, DevourAudio::ESound::AberCarapace); break;
	default: break;
	}
	OnActivated.Broadcast(Equipped);
	return true;
}

void UDevourAberrationComponent::ApplyBuffs()
{
	const AActor* Owner = GetOwner();
	UDevourMeleeComponent* Melee = Owner ? Owner->FindComponentByClass<UDevourMeleeComponent>() : nullptr;
	if (!Melee)
	{
		return;
	}

	// follows the running aberration, not the equipped form. forms are just the weapon it's applied to
	const bool bCleave = bActive && ActiveAberration == EDevourAberration::Cleave;
	const bool bFeast = bActive && ActiveAberration == EDevourAberration::Feast;
	Melee->SetRangeMultiplier(bCleave ? Cleave.RangeBuffMultiplier : 1.0f);
	Melee->SetAttackSpeedMultiplier(bFeast ? Feast.AttackSpeedMultiplier + Feast.AttackSpeedPerRank * ActiveRank : 1.0f);
}

void UDevourAberrationComponent::DoFeast()
{
	// dash the way you're steering, straight back if you're standing still
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	FVector Dir = Character->GetCharacterMovement()->GetLastInputVector().GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = -Character->GetActorForwardVector();
	}

	// root motion move so the distance is exact, a launch gets eaten by friction and varies
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const FVector Start = Character->GetActorLocation();
	TSharedPtr<FRootMotionSource_MoveToForce> Dash = MakeShared<FRootMotionSource_MoveToForce>();
	Dash->InstanceName = TEXT("DevourFeastDash");
	Dash->AccumulateMode = ERootMotionAccumulateMode::Override;
	Dash->Priority = 5;
	Dash->StartLocation = Start;
	Dash->TargetLocation = Start + Dir * Feast.DashDistance;
	Dash->Duration = FMath::Max(Feast.DashDuration, 0.05f);
	Dash->bRestrictSpeedToExpected = false;
	Dash->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Dash->FinishVelocityParams.ClampVelocity = 0.0f;
	Move->ApplyRootMotionSource(Dash);
}

void UDevourAberrationComponent::HandleAttackHit(AActor* Target, FVector ImpactPoint)
{
	if (!bActive || ActiveAberration != EDevourAberration::Feast)
	{
		return;
	}
	if (UDevourHealthComponent* Health = GetOwner()->FindComponentByClass<UDevourHealthComponent>())
	{
		Health->Heal(Feast.LifestealPerHit + Feast.LifestealPerRank * ActiveRank);
	}
}

void UDevourAberrationComponent::DoQuake()
{
	AActor* Owner = GetOwner();

	QuakeLength = Quake.Length + Quake.LengthPerRank * ActiveRank;
	QuakeWidth = Quake.Width + Quake.WidthPerRank * ActiveRank;
	QuakeDamageMult = Quake.DamageMultiplier + Quake.DamagePerRank * ActiveRank;
	QuakeChannelTime = FMath::Max(Quake.ChannelTime - Quake.ChannelReductionPerRank * ActiveRank, 0.5f);

	// box follows the owner and the camera yaw, tick keeps it (and the telegraph) current
	UpdateQuakeBox();
	SetComponentTickEnabled(true);

	if (QuakeMarker.IsValid())
	{
		QuakeMarker->Destroy();
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// marks it as the player's own box, not something to dodge
	Params.Owner = Owner;
	if (ADevourGroundMarker* Marker = GetWorld()->SpawnActor<ADevourGroundMarker>(QuakeOrigin, FRotator::ZeroRotator, Params))
	{
		Marker->Setup(EDevourMarkerShape::Box, FVector2D(QuakeLength, QuakeWidth), FLinearColor(1.0f, 0.55f, 0.1f, 0.2f), FLinearColor(1.0f, 0.1f, 0.05f, 0.6f), QuakeChannelTime);
		PlaceQuakeMarker(Marker);
		QuakeMarker = Marker;
	}

	// can still walk while channeling, just slower
	bChanneling = true;
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		QuakeSavedSpeed = Move->MaxWalkSpeed;
		Move->MaxWalkSpeed = QuakeSavedSpeed * Quake.ChannelMoveSpeedMultiplier;
	}

	GetWorld()->GetTimerManager().SetTimer(QuakeTimer, this, &UDevourAberrationComponent::ResolveQuake, QuakeChannelTime, false);
}

void UDevourAberrationComponent::UpdateQuakeBox()
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	// camera yaw, not actor yaw, since the actor turns toward its walk direction
	float Yaw = Owner->GetActorRotation().Yaw;
	if (const APawn* Pawn = Cast<APawn>(Owner); Pawn && Pawn->GetController())
	{
		Yaw = Pawn->GetController()->GetControlRotation().Yaw;
	}
	QuakeOrigin = Owner->GetActorLocation();
	QuakeRotation = FRotator(0.0f, Yaw, 0.0f).Quaternion();
}

void UDevourAberrationComponent::PlaceQuakeMarker(ADevourGroundMarker* Marker) const
{
	const AActor* Owner = GetOwner();
	if (!Marker || !Owner)
	{
		return;
	}
	// a few cm up so it doesn't z fight the floor
	float HalfHeight = 90.0f;
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	FVector Center = QuakeOrigin + QuakeRotation.GetForwardVector() * QuakeLength * 0.5f;
	Center.Z = QuakeOrigin.Z - HalfHeight + 3.0f;
	Marker->SetPlacement(Center, QuakeRotation.Rotator().Yaw);
}

void UDevourAberrationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bChanneling)
	{
		SetComponentTickEnabled(false);
		return;
	}
	UpdateQuakeBox();
	if (QuakeMarker.IsValid())
	{
		PlaceQuakeMarker(QuakeMarker.Get());
	}
}

FVector UDevourAberrationComponent::GetQuakeImpactLocation() const
{
	float HalfHeight = 90.0f;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
		HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return QuakeOrigin + QuakeRotation.GetForwardVector() * QuakeLength * .5f - FVector(0, 0, HalfHeight);
}

void UDevourAberrationComponent::ResolveQuake()
{
	// last update so the hit matches what the telegraph showed
	UpdateQuakeBox();
	bChanneling = false;
	SetComponentTickEnabled(false);
	if (QuakeMarker.IsValid())
	{
		QuakeMarker->Destroy();
	}
	QuakeMarker.Reset();

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}
	// restore even if dead so the saved speed isn't lost
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = QuakeSavedSpeed;
	}
	if (const UDevourHealthComponent* OwnerHealth = Owner->FindComponentByClass<UDevourHealthComponent>(); OwnerHealth && OwnerHealth->IsDead())
	{
		return;
	}

	const UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>();
	const float Damage = ((Melee ? Melee->Attack.Damage : 25.0f) + (Melee ? Melee->GetFlatDamageBonus() : 0.0f)) * (Melee ? Melee->GetDamageMultiplier() : 1.0f) * QuakeDamageMult;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourQuake), false, Owner);
	TArray<FOverlapResult> Overlaps;
	const FVector Forward = QuakeRotation.GetForwardVector();
	World->OverlapMultiByObjectType(Overlaps, QuakeOrigin + Forward * QuakeLength * 0.5f, QuakeRotation,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(FVector(QuakeLength * 0.5f, QuakeWidth * 0.5f, Quake.Height * 0.5f)), Params);

	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Hit.Contains(Target))
		{
			continue;
		}
		Hit.Add(Target);

		UGameplayStatics::ApplyDamage(Target, Damage, Owner->GetInstigatorController(), Owner, UDamageType::StaticClass());
		// no knockback, only bulwark pushes things
	}

	// short red flash of the same footprint so the slam reads even on a whiff
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADevourGroundMarker* Impact = World->SpawnActor<ADevourGroundMarker>(QuakeOrigin, FRotator::ZeroRotator, SpawnParams))
	{
		Impact->Setup(EDevourMarkerShape::Box, FVector2D(QuakeLength, QuakeWidth), FLinearColor(1.0f, 0.15f, 0.05f, 0.7f), FLinearColor(1.0f, 0.15f, 0.05f, 0.0f), 0.35f);
		PlaceQuakeMarker(Impact);
	}

	OnQuakeResolved.Broadcast(Hit.Num());
}

void UDevourAberrationComponent::DoCarapace()
{
	// instant shockwave around the owner. the player's bulwark form is the only knockback source besides the enemy bulwark
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	const float Radius = Carapace.WaveRadius + Carapace.RadiusPerRank * ActiveRank;
	const float Push = Carapace.Knockback + Carapace.KnockbackPerRank * ActiveRank;
	const UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>();
	const float Damage = ((Melee ? Melee->Attack.Damage : 25.0f) + (Melee ? Melee->GetFlatDamageBonus() : 0.0f)) * (Melee ? Melee->GetDamageMultiplier() : 1.0f)
		* (Carapace.DamageMultiplier + Carapace.DamagePerRank * ActiveRank);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourCarapace), false, Owner);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Owner->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Hit.Contains(Target))
		{
			continue;
		}
		Hit.Add(Target);

		UGameplayStatics::ApplyDamage(Target, Damage, Owner->GetInstigatorController(), Owner, UDamageType::StaticClass());

		// the dying get ragdolled not launched
		const UDevourHealthComponent* TargetHealth = Target->FindComponentByClass<UDevourHealthComponent>();
		if (ACharacter* TargetCharacter = Cast<ACharacter>(Target); TargetCharacter && !(TargetHealth && TargetHealth->IsDead()) && Push > 0.0f)
		{
			const FVector Away = (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
			TargetCharacter->LaunchCharacter(Away * Push + FVector(0.0f, 0.0f, Push * Carapace.KnockbackLift), true, true);
		}
	}

	// ring on the floor so the wave reads even on a whiff
	float HalfHeight = 90.0f;
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Ground = Owner->GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight - 3.0f);
	if (ADevourGroundMarker* Wave = World->SpawnActor<ADevourGroundMarker>(Ground, FRotator::ZeroRotator, SpawnParams))
	{
		Wave->Setup(EDevourMarkerShape::Disc, FVector2D(Radius * 2.0f, 0.0f), FLinearColor(0.3f, 0.6f, 1.0f, 0.5f), FLinearColor(0.3f, 0.6f, 1.0f, 0.0f), 0.4f);
	}
	OnCarapaceResolved.Broadcast(Hit.Num());
}

bool UDevourAberrationComponent::DoCleave()
{
	AActor* Owner = GetOwner();
	UDevourMeleeComponent* Melee = Owner ? Owner->FindComponentByClass<UDevourMeleeComponent>() : nullptr;
	if (!Melee)
	{
		return false;
	}

	FDevourMeleeAttack Swing = Melee->Attack;
	Swing.Damage *= Cleave.DamageMultiplier + Cleave.DamagePerRank * ActiveRank;
	Swing.Radius *= Cleave.RadiusMultiplier + Cleave.RadiusPerRank * ActiveRank;
	Swing.PlayRate *= Cleave.PlayRateMultiplier;
	// always the wide circle, whatever shape the form's own swing has
	Swing.Shape = EDevourHitShape::Sphere;
	Swing.MaxTargets = 0;
	Swing.KnockbackImpulse = 0.0f;

	// same as a normal swing: hit where the camera points
	if (const APawn* Pawn = Cast<APawn>(Owner); Pawn && Pawn->GetController())
	{
		Owner->SetActorRotation(FRotator(0.0f, Pawn->GetController()->GetControlRotation().Yaw, 0.0f));
	}

	return Melee->TryAttackWith(Swing, true);
}

void UDevourAberrationComponent::EndActive()
{
	bActive = false;
	ApplyBuffs();
	OnEnded.Broadcast(ActiveAberration);
}

void UDevourAberrationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActiveTimer);
		World->GetTimerManager().ClearTimer(QuakeTimer);
	}
	if (QuakeMarker.IsValid())
	{
		QuakeMarker->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}
