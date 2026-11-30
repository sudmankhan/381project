#include "DevourBoss.h"
#include "DevourBossAIController.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourGroundMarker.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ADevourBoss::ADevourBoss()
{
	// hand tuned numbers, the class table is for the regular and elite crowd
	bApplyClassProfile = false;
	SetSuperArmor(true);
	AIControllerClass = ADevourBossAIController::StaticClass();

	GetHealth()->MaxHealth = 2000.0f;
	GetCharacterMovement()->MaxWalkSpeed = 300.0f;

	FDevourMeleeAttack& Attack = GetMelee()->Attack;
	Attack.Damage = 20.0f;
	Attack.Range = 200.0f;
	Attack.Radius = 140.0f;
	Attack.WindupTime = 0.8f;
	Attack.RecoveryTime = 0.8f;
	Attack.KnockbackImpulse = 800.0f;

	FDevourBossPattern Combo;
	Combo.Type = EDevourBossPattern::Combo;
	Combo.MaxRange = 380.0f;
	Combo.Cooldown = 5.0f;

	FDevourBossPattern Slam;
	Slam.Type = EDevourBossPattern::GroundSlam;
	Slam.MaxRange = 450.0f;
	Slam.Cooldown = 9.0f;

	FDevourBossPattern Spin;
	Spin.Type = EDevourBossPattern::Spin;
	Spin.MaxRange = 500.0f;
	Spin.Cooldown = 12.0f;

	Patterns = { Combo, Slam, Spin };
}

void ADevourBoss::BeginPlay()
{
	SetActorScale3D(GetActorScale3D() * BossScale);

	Super::BeginPlay();

	GetHealth()->OnHealthChanged.AddDynamic(this, &ADevourBoss::HandleBossHealth);
	GetHealth()->OnDeath.AddDynamic(this, &ADevourBoss::HandleBossDeath);
}

void ADevourBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PatternTimer);
	GetWorldTimerManager().ClearTimer(SpinTimer);
	GetWorldTimerManager().ClearTimer(ChargeTimer);
	Super::EndPlay(EndPlayReason);
}

void ADevourBoss::HandleBossHealth(UDevourHealthComponent* HealthComp, float NewHealth, float Delta)
{
	if (Phase == 1 && NewHealth > 0.0f && NewHealth <= HealthComp->MaxHealth * PhaseTwoHealth)
	{
		EnterPhaseTwo();
	}
}

void ADevourBoss::HandleBossDeath(UDevourHealthComponent* HealthComp, AActor* Killer)
{
	// a half finished spin must not keep hitting from a corpse
	bDead = true;
	bPatternActive = false;
	GetWorldTimerManager().ClearTimer(PatternTimer);
	GetWorldTimerManager().ClearTimer(SpinTimer);
	GetWorldTimerManager().ClearTimer(ChargeTimer);
	GetMesh()->SetOverlayMaterial(nullptr);
}

void ADevourBoss::EnterPhaseTwo()
{
	Phase = 2;
	GetCharacterMovement()->MaxWalkSpeed *= PhaseTwoSpeedMultiplier;
	ShowLabel(TEXT("PHASE 2"), 2.0f);
	OnPhaseChanged(Phase);
}

void ADevourBoss::ShowLabel(const FString& Text, float Duration)
{
#if ENABLE_DRAW_DEBUG
	UWorld* World = GetWorld();
	if (bDebugPatterns && World)
	{
		// one label at a time, the old one would sit under the new
		FlushDebugStrings(World);
		DrawDebugString(World, GetActorLocation() + FVector(0.0f, 0.0f, 320.0f), Text, nullptr, FColor::Yellow, Duration, true, 2.0f);
	}
#endif
}

void ADevourBoss::DamageOverlaps(const TArray<FOverlapResult>& Overlaps, float Damage, float Knockback, const FVector& Direction)
{
	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		// same rule as every swing, enemies don't hurt each other
		if (!Target || Target->IsA<ADevourEnemy>() || Hit.Contains(Target))
		{
			continue;
		}
		Hit.Add(Target);
		UGameplayStatics::ApplyDamage(Target, Damage, GetController(), this, UDamageType::StaticClass());

		// the dying get left alone, same as melee
		const UDevourHealthComponent* TargetHealth = Target->FindComponentByClass<UDevourHealthComponent>();
		if (ACharacter* TargetCharacter = Cast<ACharacter>(Target); TargetCharacter && !(TargetHealth && TargetHealth->IsDead()) && Knockback > 0.0f)
		{
			const FVector Away = Direction.IsNearlyZero() ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : Direction;
			TargetCharacter->LaunchCharacter(Away * Knockback + FVector(0.0f, 0.0f, Knockback * 0.25f), true, true);
		}
	}
}

bool ADevourBoss::TryStartPattern(float DistanceToTarget)
{
	const UWorld* World = GetWorld();
	if (!World || bPatternActive || bDead || GetHealth()->IsDead() || GetMelee()->IsAttacking())
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	if (Now < NextPatternTime)
	{
		return false;
	}

	TArray<int32> Candidates;
	float TotalWeight = 0.0f;
	for (int32 Index = 0; Index < Patterns.Num(); ++Index)
	{
		const FDevourBossPattern& Pattern = Patterns[Index];
		if (Pattern.MinPhase > Phase || Pattern.Weight <= 0.0f || DistanceToTarget < Pattern.MinRange || DistanceToTarget > Pattern.MaxRange)
		{
			continue;
		}
		const double* Ready = ReadyTime.Find(Pattern.Type);
		if (Ready && Now < *Ready)
		{
			continue;
		}
		// no repeating the same move back to back unless it's all there is
		if (Patterns.Num() > 1 && static_cast<int32>(Pattern.Type) == LastPattern)
		{
			continue;
		}
		Candidates.Add(Index);
		TotalWeight += Pattern.Weight;
	}
	if (Candidates.IsEmpty())
	{
		return false;
	}

	float Roll = FMath::FRandRange(0.0f, TotalWeight);
	int32 Picked = Candidates.Last();
	for (const int32 Index : Candidates)
	{
		Roll -= Patterns[Index].Weight;
		if (Roll <= 0.0f)
		{
			Picked = Index;
			break;
		}
	}

	const FDevourBossPattern& Chosen = Patterns[Picked];
	ReadyTime.Add(Chosen.Type, Now + Chosen.Cooldown * CooldownScale());
	LastPattern = static_cast<int32>(Chosen.Type);
	bPatternActive = true;
	OnPatternStarted(Chosen.Type);

	switch (Chosen.Type)
	{
	case EDevourBossPattern::Combo:      BeginCombo(); break;
	case EDevourBossPattern::GroundSlam: BeginGroundSlam(); break;
	case EDevourBossPattern::Spin:       BeginSpin(); break;
	}
	return true;
}

void ADevourBoss::FinishPattern()
{
	bPatternActive = false;
	if (const UWorld* World = GetWorld())
	{
		NextPatternTime = World->GetTimeSeconds() + PatternGap * CooldownScale();
	}
}

void ADevourBoss::FaceTarget()
{
	if (const APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector To = Target->GetActorLocation() - GetActorLocation();
		SetActorRotation(FRotator(0.0f, To.Rotation().Yaw, 0.0f));
	}
}

void ADevourBoss::BeginCombo()
{
	ComboStep = 0;
	FaceTarget();
	ShowLabel(TEXT("COMBO - CHARGING"), ComboChargeTime);

	// glow builds up until the first swing, stands in for the wind up animation
	static UMaterialInterface* GlowBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Devour/Materials/M_DevourHealPulse"));
	if (GlowBase)
	{
		if (!ChargeMaterial)
		{
			ChargeMaterial = UMaterialInstanceDynamic::Create(GlowBase, this);
			ChargeMaterial->SetVectorParameterValue(TEXT("Color"), ChargeColor);
		}
		ChargeElapsed = 0.0f;
		ChargeMaterial->SetScalarParameterValue(TEXT("Strength"), 0.0f);
		GetMesh()->SetOverlayMaterial(ChargeMaterial);
		GetWorldTimerManager().SetTimer(ChargeTimer, this, &ADevourBoss::TickCharge, 0.03f, true);
	}
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::EndCharge, ComboChargeTime, false);
}

void ADevourBoss::TickCharge()
{
	ChargeElapsed += 0.03f;
	if (ChargeMaterial)
	{
		// ramps up with a flicker so it reads as building, not a steady glow
		const float Ramp = FMath::Clamp(ChargeElapsed / ComboChargeTime, 0.0f, 1.0f);
		ChargeMaterial->SetScalarParameterValue(TEXT("Strength"), Ramp * (1.5f + 0.5f * FMath::Sin(ChargeElapsed * 25.0f)));
	}
}

void ADevourBoss::EndCharge()
{
	GetWorldTimerManager().ClearTimer(ChargeTimer);
	GetMesh()->SetOverlayMaterial(nullptr);
	if (bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}
	ShowLabel(TEXT("COMBO - STRIKE"), ComboSwings * (ComboWindup + ComboSwingRecovery) + ComboFinisherRecovery);
	RunComboSwing();
}

void ADevourBoss::RunComboSwing()
{
	if (bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}

	UDevourMeleeComponent* MeleeComp = GetMelee();
	// previous swing still recovering, check again shortly
	if (MeleeComp->IsAttacking())
	{
		GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::RunComboSwing, 0.05f, false);
		return;
	}

	FaceTarget();
	const bool bLast = ComboStep >= ComboSwings - 1;
	FDevourMeleeAttack Swing = MeleeComp->Attack;
	Swing.Damage *= ComboDamage;
	Swing.WindupTime = ComboWindup;
	Swing.RecoveryTime = bLast ? ComboFinisherRecovery : ComboSwingRecovery;
	if (!MeleeComp->TryAttackWith(Swing))
	{
		FinishPattern();
		return;
	}

	++ComboStep;
	const float SwingTime = Swing.WindupTime + Swing.RecoveryTime;
	if (bLast)
	{
		GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, SwingTime, false);
	}
	else
	{
		GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::RunComboSwing, SwingTime + 0.02f, false);
	}
}

void ADevourBoss::BeginGroundSlam()
{
	FaceTarget();
	ShowLabel(TEXT("GROUND SLAM"), SlamWindup + SlamRecovery);

	// the melee sphere can't do a lane, so the slam is its own box overlap and its own marker
	UWorld* World = GetWorld();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Center = GetActorLocation() + Forward * SlamLength * 0.5f;
	const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(FVector(Center.X, Center.Y, GroundZ), FRotator::ZeroRotator, Params))
	{
		Marker->Setup(EDevourMarkerShape::Box, FVector2D(SlamLength, SlamWidth), TelegraphStartColor, TelegraphEndColor, SlamWindup);
		Marker->SetPlacement(FVector(Center.X, Center.Y, GroundZ), Forward.Rotation().Yaw);
	}
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::SlamHit, SlamWindup, false);
}

void ADevourBoss::SlamHit()
{
	UWorld* World = GetWorld();
	if (!World || bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}

	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Center = GetActorLocation() + Forward * SlamLength * 0.5f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourBossSlam), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FRotator(0.0f, Forward.Rotation().Yaw, 0.0f).Quaternion(),
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(FVector(SlamLength * 0.5f, SlamWidth * 0.5f, 200.0f)), Params);

	DamageOverlaps(Overlaps, GetMelee()->Attack.Damage * SlamDamage, SlamKnockback, Forward);
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, SlamRecovery, false);
}

void ADevourBoss::BeginSpin()
{
	FaceTarget();
	ShowLabel(TEXT("SPIN - WARNING"), SpinWindup);
	SpawnRing(SpinRadius, SpinWindup);
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::StartSpinning, SpinWindup, false);
}

void ADevourBoss::StartSpinning()
{
	if (bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}
	SpinElapsed = 0.0f;
	SpinNextHit = 0.0f;
	ShowLabel(TEXT("SPIN"), SpinDuration);
	// ring stays up for the whole spin so the danger zone stays readable
	SpawnRing(SpinRadius, SpinDuration);
	GetWorldTimerManager().SetTimer(SpinTimer, this, &ADevourBoss::TickSpin, 0.05f, true);
}

void ADevourBoss::TickSpin()
{
	constexpr float Step = 0.05f;
	SpinElapsed += Step;
	AddActorWorldRotation(FRotator(0.0f, 1080.0f / SpinDuration * Step, 0.0f));

	if (SpinElapsed >= SpinNextHit)
	{
		SpinNextHit += SpinHitInterval;
		SpinHit();
	}
	if (SpinElapsed >= SpinDuration)
	{
		GetWorldTimerManager().ClearTimer(SpinTimer);
		// dizzy for a moment, that's the opening
		GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, 0.8f, false);
	}
}

void ADevourBoss::SpinHit()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourBossSpin), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(SpinRadius), Params);

	// zero direction means knockback pushes away from the boss
	DamageOverlaps(Overlaps, GetMelee()->Attack.Damage * SpinDamage, SpinKnockback, FVector::ZeroVector);
}

void ADevourBoss::SpawnRing(float Radius, float Lifetime)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(FVector(GetActorLocation().X, GetActorLocation().Y, GroundZ), FRotator::ZeroRotator, Params))
	{
		Marker->Setup(EDevourMarkerShape::Disc, FVector2D(Radius * 2.0f, 0.0f), TelegraphStartColor, TelegraphEndColor, Lifetime);
	}
}
