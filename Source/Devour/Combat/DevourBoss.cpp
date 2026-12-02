#include "DevourBoss.h"
#include "DevourBossAIController.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourGroundMarker.h"
#include "Audio/DevourAudio.h"
#include "Audio/DevourMusicComponent.h"
#include "DevourGameMode.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/RootMotionSource.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ADevourBoss::ADevourBoss()
{
	// hand tuned numbers, the class table is for the regular and elite crowd
	bApplyClassProfile = false;
	SetUndodgeableAuto(true);
	AIControllerClass = ADevourBossAIController::StaticClass();

	GetHealth()->MaxHealth = 2000.0f;
	GetCharacterMovement()->MaxWalkSpeed = 300.0f;

	FDevourMeleeAttack& Attack = GetMelee()->Attack;
	Attack.Damage = 20.0f;
	Attack.Range = 200.0f;
	Attack.Radius = 140.0f;
	Attack.WindupTime = 0.8f;
	Attack.RecoveryTime = 0.8f;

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

	// gap closer, only from a distance so it doesn't replace the melee moves
	FDevourBossPattern Leap;
	Leap.Type = EDevourBossPattern::LeapSlam;
	Leap.MinRange = 550.0f;
	Leap.MaxRange = 1800.0f;
	Leap.Cooldown = 14.0f;

	// usable from anywhere, capped by how many adds are still alive
	FDevourBossPattern Summon;
	Summon.Type = EDevourBossPattern::SummonAdds;
	Summon.MaxRange = 6000.0f;
	Summon.Cooldown = 30.0f;
	Summon.Weight = 0.7f;

	// the two phase two moves, anywhere in the room
	FDevourBossPattern WallsMove;
	WallsMove.Type = EDevourBossPattern::RaiseWalls;
	WallsMove.MinPhase = 2;
	WallsMove.MaxRange = 6000.0f;
	WallsMove.Cooldown = 40.0f;
	WallsMove.Weight = 0.8f;

	FDevourBossPattern Laser;
	Laser.Type = EDevourBossPattern::Laser360;
	Laser.MinPhase = 2;
	Laser.MaxRange = 6000.0f;
	Laser.Cooldown = 25.0f;
	Laser.Weight = 1.2f;

	Patterns = { Combo, Slam, Spin, Leap, Summon, WallsMove, Laser };
	AddClass = ADevourEnemy::StaticClass();
}

void ADevourBoss::BeginPlay()
{
	SetActorScale3D(GetActorScale3D() * BossScale);

	Super::BeginPlay();

	GetHealth()->OnHealthChanged.AddDynamic(this, &ADevourBoss::HandleBossHealth);
	GetHealth()->OnDeath.AddDynamic(this, &ADevourBoss::HandleBossDeath);
	// the boss has no guard, so the damage slot is free for the weak points
	GetHealth()->DamageModifier.BindUObject(this, &ADevourBoss::ModifyBossDamage);
}

void ADevourBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PatternTimer);
	GetWorldTimerManager().ClearTimer(SpinTimer);
	GetWorldTimerManager().ClearTimer(ChargeTimer);
	GetWorldTimerManager().ClearTimer(LaserTimer);
	GetWorldTimerManager().ClearTimer(ExposedTimer);
	ClearWalls();
	if (AActor* Marker = LaserMarker.Get())
	{
		Marker->Destroy();
	}
	for (const TWeakObjectPtr<ADevourEnemy>& Add : Adds)
	{
		// level exit or quit: don't leave orphan adds behind
		if (ADevourEnemy* Enemy = Add.Get())
		{
			Enemy->Destroy();
		}
	}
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
	DevourAudio::StopAllLoops(this, 0.2f);
	DevourAudio::Play2D(this, DevourAudio::ESound::BossDeath);
	// a half finished spin must not keep hitting from a corpse
	bDead = true;
	bPatternActive = false;
	GetWorldTimerManager().ClearTimer(PatternTimer);
	GetWorldTimerManager().ClearTimer(SpinTimer);
	GetWorldTimerManager().ClearTimer(ChargeTimer);
	GetMesh()->SetOverlayMaterial(nullptr);
	GetCharacterMovement()->RemoveRootMotionSource(TEXT("DevourBossLeap"));
	GetWorldTimerManager().ClearTimer(LaserTimer);
	GetWorldTimerManager().ClearTimer(ExposedTimer);
	if (AActor* Marker = LaserMarker.Get())
	{
		Marker->Destroy();
	}
	// the arena opens back up when the boss falls
	ClearWalls();

	// the adds are the boss's, they go with it
	for (const TWeakObjectPtr<ADevourEnemy>& Add : Adds)
	{
		if (ADevourEnemy* Enemy = Add.Get())
		{
			Enemy->Destroy();
		}
	}
	Adds.Reset();
}

int32 ADevourBoss::CountLivingAdds()
{
	Adds.RemoveAll([](const TWeakObjectPtr<ADevourEnemy>& Add)
	{
		const ADevourEnemy* Enemy = Add.Get();
		return !Enemy || Enemy->GetHealth()->IsDead();
	});
	return Adds.Num();
}

void ADevourBoss::EnterPhaseTwo()
{
	Phase = 2;
	GetCharacterMovement()->MaxWalkSpeed *= PhaseTwoSpeedMultiplier;
	ShowLabel(TEXT("PHASE 2"), 2.0f);
	DevourAudio::Play2D(this, DevourAudio::ESound::BossMaskShatter);
	DevourAudio::Play2D(this, DevourAudio::ESound::BossEnrage);
	if (const ADevourGameMode* Mode = Cast<ADevourGameMode>(GetWorld()->GetAuthGameMode()); Mode && Mode->Music)
	{
		Mode->Music->SetBossPhase(2);
	}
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

void ADevourBoss::DamageOverlaps(const TArray<FOverlapResult>& Overlaps, float Damage)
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
		// no knockback on any boss move, only bulwark pushes things. the leap slam included
		UGameplayStatics::ApplyDamage(Target, Damage, GetController(), this, UDamageType::StaticClass());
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
		if (Pattern.Type == EDevourBossPattern::SummonAdds && (!AddClass || CountLivingAdds() + AddsPerSummon > MaxLivingAdds))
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
	RunPattern(Chosen.Type);
	return true;
}

bool ADevourBoss::ForcePattern(EDevourBossPattern Type)
{
	if (!GetWorld() || bPatternActive || bDead || GetHealth()->IsDead())
	{
		return false;
	}
	RunPattern(Type);
	return true;
}

void ADevourBoss::RunPattern(EDevourBossPattern Type)
{
	LastPattern = static_cast<int32>(Type);
	bPatternActive = true;
	OnPatternStarted(Type);
	DevourAudio::PlayFrom(this, DevourAudio::ESound::BossWindup);

	switch (Type)
	{
	case EDevourBossPattern::Combo:      BeginCombo(); break;
	case EDevourBossPattern::GroundSlam: BeginGroundSlam(); break;
	case EDevourBossPattern::Spin:       BeginSpin(); break;
	case EDevourBossPattern::LeapSlam:   BeginLeapSlam(); break;
	case EDevourBossPattern::SummonAdds: BeginSummon(); break;
	case EDevourBossPattern::RaiseWalls: BeginWalls(); break;
	case EDevourBossPattern::Laser360:   BeginLaser(); break;
	}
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
		}
		// every glow shares this material, so set the color every time
		ChargeMaterial->SetVectorParameterValue(TEXT("Color"), ChargeColor);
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
	DevourAudio::PlayFrom(this, DevourAudio::ESound::BossImpact);

	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Center = GetActorLocation() + Forward * SlamLength * 0.5f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourBossSlam), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FRotator(0.0f, Forward.Rotation().Yaw, 0.0f).Quaternion(),
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(FVector(SlamLength * 0.5f, SlamWidth * 0.5f, 200.0f)), Params);

	DamageOverlaps(Overlaps, GetMelee()->Attack.Damage * SlamDamage);
	// the slam leaves it open, that's the reward for dodging it
	ExposeCore(ExposedTime);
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
	DevourAudio::StartLoop(this, DevourAudio::ESound::BossSpin);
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
		DevourAudio::StopLoop(this, DevourAudio::ESound::BossSpin, 0.4f);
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
	DamageOverlaps(Overlaps, GetMelee()->Attack.Damage * SpinDamage);
}

void ADevourBoss::BeginLeapSlam()
{
	const APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Target)
	{
		FinishPattern();
		return;
	}
	FaceTarget();
	// locked in now, so the player can run out of the ring before the boss comes down. the landing has to be on the navmesh,
	// otherwise the boss would come down in a wall or off the arena and then be stuck there
	if (!ProjectToNav(Target->GetActorLocation(), LeapTarget))
	{
		// nowhere valid to land near the player (they are on something the boss can't stand on). skip the move, the gap timer still runs
		FinishPattern();
		return;
	}
	ShowLabel(TEXT("LEAP - MOVE!"), LeapWindup + LeapAirTime);
	SpawnRing(LeapRadius, LeapWindup + LeapAirTime, &LeapTarget);
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::LeapJump, LeapWindup, false);
}

void ADevourBoss::LeapJump()
{
	if (bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}

	const FVector Start = GetActorLocation();
	FVector Offset = LeapTarget - Start;
	Offset.Z = 0.0f;
	FaceTarget();

	TSharedPtr<FRootMotionSource_JumpForce> Jump = MakeShared<FRootMotionSource_JumpForce>();
	Jump->InstanceName = TEXT("DevourBossLeap");
	Jump->AccumulateMode = ERootMotionAccumulateMode::Override;
	Jump->Priority = 6;
	Jump->Duration = LeapAirTime;
	Jump->Rotation = Offset.Rotation();
	Jump->Distance = Offset.Size();
	Jump->Height = LeapHeight;
	Jump->bDisableTimeout = false;
	Jump->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Jump->FinishVelocityParams.ClampVelocity = 0.0f;
	GetCharacterMovement()->ApplyRootMotionSource(Jump);

	ShowLabel(TEXT("LEAP"), LeapAirTime + LeapRecovery);
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::LeapLand, LeapAirTime + 0.05f, false);
}

void ADevourBoss::LeapLand()
{
	UWorld* World = GetWorld();
	if (!World || bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourBossLeap), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(LeapRadius), Params);
	DevourAudio::PlayFrom(this, DevourAudio::ESound::BossImpact);
	DamageOverlaps(Overlaps, GetMelee()->Attack.Damage * LeapDamage);

	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, LeapRecovery, false);
}

void ADevourBoss::BeginSummon()
{
	FaceTarget();
	ShowLabel(TEXT("SUMMON"), SummonWindup + SummonRecovery);
	DevourAudio::PlayFrom(this, DevourAudio::ESound::BossSummon);
	// same glow as the combo charge, in a different color so it doesn't read as an attack
	static UMaterialInterface* GlowBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Devour/Materials/M_DevourHealPulse"));
	if (GlowBase)
	{
		if (!ChargeMaterial)
		{
			ChargeMaterial = UMaterialInstanceDynamic::Create(GlowBase, this);
		}
		ChargeMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.5f, 0.1f, 1.0f));
		ChargeMaterial->SetScalarParameterValue(TEXT("Strength"), 1.5f);
		GetMesh()->SetOverlayMaterial(ChargeMaterial);
	}
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::SummonSpawn, SummonWindup, false);
}

void ADevourBoss::SummonSpawn()
{
	UWorld* World = GetWorld();
	GetMesh()->SetOverlayMaterial(nullptr);
	if (!World || bDead || GetHealth()->IsDead() || !AddClass)
	{
		FinishPattern();
		return;
	}

	const int32 Count = AddsPerSummon + (Phase >= 2 ? PhaseTwoExtraAdds : 0);
	const float StartYaw = FMath::FRandRange(0.0f, 360.0f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	for (int32 i = 0; i < Count; ++i)
	{
		// spread evenly around the boss
		const FVector Dir = FRotator(0.0f, StartYaw + 360.0f * i / Count, 0.0f).Vector();
		FVector Where = GetActorLocation() + Dir * SummonRadius;
		// an add that spawns off the navmesh can never path to the player
		if (!ProjectToNav(Where, Where, 250.0f))
		{
			continue;
		}
		if (ADevourEnemy* Add = World->SpawnActor<ADevourEnemy>(AddClass, Where, Dir.Rotation(), Params))
		{
			Adds.Add(Add);
		}
	}
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, SummonRecovery, false);
}

bool ADevourBoss::ProjectToNav(const FVector& Desired, FVector& Out, float Extent) const
{
	Out = Desired;
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// a level with no navmesh (tests, unbuilt maps) can't veto anything
	if (!Nav || !Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
	{
		return true;
	}
	FNavLocation Projected;
	if (!Nav->ProjectPointToNavigation(Desired, Projected, FVector(Extent, Extent, Extent * 2.0f)))
	{
		return false;
	}
	Out = Projected.Location;
	return true;
}

void ADevourBoss::SpawnRing(float Radius, float Lifetime, const FVector* Center)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector At = Center ? *Center : GetActorLocation();
	const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(FVector(At.X, At.Y, GroundZ), FRotator::ZeroRotator, Params))
	{
		Marker->Setup(EDevourMarkerShape::Disc, FVector2D(Radius * 2.0f, 0.0f), TelegraphStartColor, TelegraphEndColor, Lifetime);
	}
}
