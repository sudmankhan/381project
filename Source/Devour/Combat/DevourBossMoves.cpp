// the phase two moves and the weak points, split out of DevourBoss.cpp to keep that file readable
#include "DevourBoss.h"
#include "DevourBossWall.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourGroundMarker.h"
#include "Audio/DevourAudio.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

bool ADevourBoss::IsCoreExposed() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < ExposedUntil;
}

void ADevourBoss::ExposeCore(float Duration)
{
	UWorld* World = GetWorld();
	if (!World || bDead || Duration <= 0.0f)
	{
		return;
	}
	ExposedUntil = World->GetTimeSeconds() + Duration;
	ShowGlow(ExposedColor, 1.2f);
	ShowLabel(TEXT("CORE EXPOSED - HIT NOW"), Duration);
	World->GetTimerManager().SetTimer(ExposedTimer, this, &ADevourBoss::EndExposed, Duration, false);
}

void ADevourBoss::EndExposed()
{
	// a newer window may have pushed the end out
	if (!IsCoreExposed())
	{
		GetMesh()->SetOverlayMaterial(nullptr);
	}
}

void ADevourBoss::ShowGlow(const FLinearColor& Color, float Strength)
{
	static UMaterialInterface* GlowBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Devour/Materials/M_DevourHealPulse"));
	if (!GlowBase)
	{
		return;
	}
	if (!ChargeMaterial)
	{
		ChargeMaterial = UMaterialInstanceDynamic::Create(GlowBase, this);
	}
	ChargeMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	ChargeMaterial->SetScalarParameterValue(TEXT("Strength"), Strength);
	GetMesh()->SetOverlayMaterial(ChargeMaterial);
}

float ADevourBoss::ModifyBossDamage(float Damage, AActor* Causer)
{
	float Multiplier = IsCoreExposed() ? ExposedDamageMultiplier : 1.0f;
	if (Causer)
	{
		// the back is soft, same arc maths as the guard but flipped
		const FVector ToCauser = (Causer->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const float Behind = FVector::DotProduct(-GetActorForwardVector().GetSafeNormal2D(), ToCauser);
		if (Behind >= FMath::Cos(FMath::DegreesToRadians(RearArc * 0.5f)))
		{
			Multiplier = FMath::Max(Multiplier, RearDamageMultiplier);
		}
	}
	return Damage * Multiplier;
}

void ADevourBoss::ClearWalls()
{
	for (const TWeakObjectPtr<ADevourBossWall>& Wall : Walls)
	{
		if (ADevourBossWall* Slab = Wall.Get())
		{
			Slab->Destroy();
		}
	}
	Walls.Reset();
}

void ADevourBoss::BeginWalls()
{
	const APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	UWorld* World = GetWorld();
	if (!Target || !World)
	{
		FinishPattern();
		return;
	}
	FaceTarget();
	ClearWalls();
	WallPlans.Reset();

	const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
	const float BaseAngle = FMath::FRandRange(0.0f, 360.0f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < WallCount; ++i)
	{
		// spread around the player with some wobble, slabs lie across the line to the player so they read as a ring with gaps
		const float Angle = BaseAngle + 360.0f * i / WallCount + FMath::FRandRange(-20.0f, 20.0f);
		const FVector Dir = FRotator(0.0f, Angle, 0.0f).Vector();
		const float Distance = FMath::FRandRange(WallDistance.X, WallDistance.Y);
		const FVector Center = FVector(Target->GetActorLocation().X, Target->GetActorLocation().Y, GroundZ) + Dir * Distance;
		// a slab under the boss would just get skipped by the spawn check, so don't plan one there
		if (FVector::Dist2D(Center, GetActorLocation()) < WallLength * 0.5f + 150.0f)
		{
			continue;
		}
		FWallPlan& Plan = WallPlans.AddDefaulted_GetRef();
		Plan.Center = Center;
		Plan.Yaw = Angle + 90.0f;
		if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(Center, FRotator::ZeroRotator, Params))
		{
			Marker->Setup(EDevourMarkerShape::Box, FVector2D(WallLength, WallThickness), TelegraphStartColor, TelegraphEndColor, WallWindup);
			Marker->SetPlacement(Center, Plan.Yaw);
		}
	}
	ShowLabel(TEXT("WALLS RISING"), WallWindup + WallRecovery);
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::SpawnWalls, WallWindup, false);
}

void ADevourBoss::SpawnWalls()
{
	if (!bDead)
	{
		DevourAudio::PlayFrom(this, DevourAudio::ESound::BossWalls);
	}
	UWorld* World = GetWorld();
	if (!World || bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}

	const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FWallPlan& Plan : WallPlans)
	{
		// anyone standing in the footprint when it goes up would get stuck inside, that's the dodge for the telegraph
		const FQuat Rotation = FRotator(0.0f, Plan.Yaw, 0.0f).Quaternion();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DevourBossWallCheck), false, this);
		const FVector Center(Plan.Center.X, Plan.Center.Y, GroundZ + WallHeight * 0.5f);
		if (World->OverlapAnyTestByObjectType(Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeBox(FVector(WallLength * 0.5f, WallThickness * 0.5f, WallHeight * 0.5f)), Query))
		{
			continue;
		}
		if (ADevourBossWall* Wall = World->SpawnActor<ADevourBossWall>(FVector(Plan.Center.X, Plan.Center.Y, GroundZ), FRotator(0.0f, Plan.Yaw, 0.0f), Params))
		{
			Wall->Setup(WallLength, WallThickness, WallHeight, WallLifetime, GroundZ);
			// the boss walks through its own walls, they're for the player
			GetCapsuleComponent()->IgnoreActorWhenMoving(Wall, true);
			Walls.Add(Wall);
		}
	}
	WallPlans.Reset();
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, WallRecovery, false);
}

void ADevourBoss::BeginLaser()
{
	UWorld* World = GetWorld();
	FaceTarget();
	LaserElapsed = 0.0f;
	LaserDir = FMath::RandBool() ? 1.0f : -1.0f;
	LaserNextHit.Reset();
	ShowLabel(TEXT("LASER - FIND COVER OR ROLL"), LaserWindup + LaserDuration);

	// the beam shows where it will start from while it charges
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
	const FVector Center = GetActorLocation() + Forward * LaserLength * 0.5f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(FVector(Center.X, Center.Y, GroundZ), FRotator::ZeroRotator, Params))
	{
		Marker->Setup(EDevourMarkerShape::Box, FVector2D(LaserLength, LaserWidth), TelegraphStartColor, TelegraphEndColor, LaserWindup + LaserDuration);
		Marker->SetPlacement(FVector(Center.X, Center.Y, GroundZ), Forward.Rotation().Yaw);
		LaserMarker = Marker;
	}
	ShowGlow(FLinearColor(1.0f, 0.1f, 0.1f), 1.3f);
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::StartLaserSweep, LaserWindup, false);
}

void ADevourBoss::StartLaserSweep()
{
	if (bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}
	ShowLabel(TEXT("LASER"), LaserDuration);
	DevourAudio::StartLoop(this, DevourAudio::ESound::BossLaser);
	GetWorldTimerManager().SetTimer(LaserTimer, this, &ADevourBoss::TickLaser, 0.05f, true);
}

void ADevourBoss::TickLaser()
{
	constexpr float Step = 0.05f;
	LaserElapsed += Step;
	// a full circle over the duration, the beam is the boss's own facing
	AddActorWorldRotation(FRotator(0.0f, 360.0f / LaserDuration * Step * LaserDir, 0.0f));

	if (ADevourGroundMarker* Marker = LaserMarker.Get())
	{
		const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
		const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
		const FVector Center = GetActorLocation() + Forward * LaserLength * 0.5f;
		Marker->SetPlacement(FVector(Center.X, Center.Y, GroundZ), Forward.Rotation().Yaw);
	}
	LaserHit();

	if (LaserElapsed >= LaserDuration)
	{
		GetWorldTimerManager().ClearTimer(LaserTimer);
		EndLaser();
	}
}

void ADevourBoss::LaserHit()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Center = GetActorLocation() + Forward * LaserLength * 0.5f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourBossLaser), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FRotator(0.0f, Forward.Rotation().Yaw, 0.0f).Quaternion(),
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(FVector(LaserLength * 0.5f, LaserWidth * 0.5f, 200.0f)), Params);

	const double Now = World->GetTimeSeconds();
	TArray<FOverlapResult> Hits;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target->IsA<ADevourEnemy>())
		{
			continue;
		}
		// one hit per interval, so a slow sweep over someone isn't a stream of damage
		const double* Next = LaserNextHit.Find(Target);
		if (Next && Now < *Next)
		{
			continue;
		}
		// a wall in the way is cover
		FHitResult Block;
		FCollisionQueryParams Trace(SCENE_QUERY_STAT(DevourBossLaserCover), false, this);
		if (World->LineTraceSingleByChannel(Block, GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Trace)
			&& Block.GetActor() && Block.GetActor()->IsA<ADevourBossWall>())
		{
			continue;
		}
		LaserNextHit.Add(Target, Now + LaserHitInterval);
		Hits.Add(Overlap);
	}
	DamageOverlaps(Hits, GetMelee()->Attack.Damage * LaserDamage);
}

void ADevourBoss::EndLaser()
{
	DevourAudio::StopLoop(this, DevourAudio::ESound::BossLaser, 0.4f);
	if (AActor* Marker = LaserMarker.Get())
	{
		Marker->Destroy();
	}
	LaserMarker.Reset();
	LaserNextHit.Reset();
	GetMesh()->SetOverlayMaterial(nullptr);
	if (bDead || GetHealth()->IsDead())
	{
		FinishPattern();
		return;
	}
	// worn out after a full sweep, hit it now
	ExposeCore(ExposedTime);
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, LaserRecovery, false);
}
