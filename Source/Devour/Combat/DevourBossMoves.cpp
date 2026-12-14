// the phase two moves and the weak point, split out of DevourBoss.cpp to keep that file readable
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

// how close to a slab counts as touching it
static constexpr float WallTouchMargin = 10.0f;

void ADevourBoss::ShowGlow(const FLinearColor& Color, float Strength)
{
	UMaterialInterface* GlowBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Devour/Materials/M_DevourHealPulse"));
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
	float Multiplier = 1.0f;
	if (Causer)
	{
		// the back is soft, same arc maths as the guard but flipped
		const FVector ToCauser = (Causer->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const float Behind = FVector::DotProduct(-GetActorForwardVector().GetSafeNormal2D(), ToCauser);
		if (Behind >= FMath::Cos(FMath::DegreesToRadians(RearArc * 0.5f)))
		{
			Multiplier = RearDamageMultiplier;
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
	WallNextHit.Reset();
	GetWorldTimerManager().ClearTimer(WallTimer);
}

void ADevourBoss::WallHit(AActor* Target)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const double* Next = WallNextHit.Find(Target);
	if (Next && Now < *Next)
	{
		return;
	}
	WallNextHit.Add(Target, Now + WallHitInterval);
	UGameplayStatics::ApplyDamage(Target, WallDamage, GetController(), this, UDamageType::StaticClass());
}

void ADevourBoss::TickWalls()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	Walls.RemoveAll([](const TWeakObjectPtr<ADevourBossWall>& Wall) { return !Wall.IsValid(); });
	if (Walls.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(WallTimer);
		return;
	}
	// the slabs block, so nobody ever ends up inside one. a slightly bigger box catches contact
	const FVector Reach(WallLength * 0.5f + WallTouchMargin, WallThickness * 0.5f + WallTouchMargin, WallHeight * 0.5f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DevourBossWallTouch), false, this);
	for (const TWeakObjectPtr<ADevourBossWall>& Wall : Walls)
	{
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Wall->GetActorLocation(), Wall->GetActorQuat(),
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Reach), Query);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Target = Overlap.GetActor();
			if (Target && !Target->IsA<ADevourEnemy>())
			{
				WallHit(Target);
			}
		}
	}
}

bool ADevourBoss::PushOutOfWall(AActor* Target, const FVector& Center, const FQuat& Rotation)
{
	float Radius = 0.0f;
	float HalfHeight = 0.0f;
	Target->GetSimpleCollisionCylinder(Radius, HalfHeight);
	FVector Local = Rotation.UnrotateVector(Target->GetActorLocation() - Center);
	// clear of the touch margin too, so standing still afterwards isn't a second hit
	const float Clear = WallThickness * 0.5f + Radius + WallTouchMargin + 20.0f;
	const float NearSide = Local.Y >= 0.0f ? 1.0f : -1.0f;
	for (const float Side : { NearSide, -NearSide })
	{
		Local.Y = Side * Clear;
		FVector Goal = Center + Rotation.RotateVector(Local);
		Goal.Z = Target->GetActorLocation().Z;
		if (Target->TeleportTo(Goal, Target->GetActorRotation()))
		{
			return true;
		}
	}
	return false;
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
	// the first slab goes between the player and the boss, the rest follow evenly. same layout every time
	const float BaseAngle = GetActorRotation().Yaw + 180.0f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < WallCount; ++i)
	{
		// spread around the player, slabs lie across the line to the player so they read as a ring with gaps
		const float Angle = BaseAngle + 360.0f * i / WallCount;
		const FVector Dir = FRotator(0.0f, Angle, 0.0f).Vector();
		const float Distance = (WallDistance.X + WallDistance.Y) * 0.5f;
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
		const FQuat Rotation = FRotator(0.0f, Plan.Yaw, 0.0f).Quaternion();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DevourBossWallCheck), false, this);
		const FVector Center(Plan.Center.X, Plan.Center.Y, GroundZ + WallHeight * 0.5f);
		const FCollisionShape Footprint = FCollisionShape::MakeBox(FVector(WallLength * 0.5f, WallThickness * 0.5f, WallHeight * 0.5f));
		// anyone still standing in the footprint takes the hit and is thrown clear, so they don't get stuck inside
		TArray<FOverlapResult> Caught;
		World->OverlapMultiByObjectType(Caught, Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn), Footprint, Query);
		TSet<AActor*> Thrown;
		for (const FOverlapResult& Overlap : Caught)
		{
			AActor* Target = Overlap.GetActor();
			if (Target && !Target->IsA<ADevourEnemy>() && !Thrown.Contains(Target))
			{
				Thrown.Add(Target);
				PushOutOfWall(Target, Center, Rotation);
				WallHit(Target);
			}
		}
		// still occupied (one of the adds, or no room to throw anyone): leave this slab out
		if (World->OverlapAnyTestByObjectType(Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn), Footprint, Query))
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
	if (!Walls.IsEmpty())
	{
		GetWorldTimerManager().SetTimer(WallTimer, this, &ADevourBoss::TickWalls, 0.05f, true);
	}
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, WallRecovery, false);
}

void ADevourBoss::BeginLaser()
{
	UWorld* World = GetWorld();
	FaceTarget();
	LaserElapsed = 0.0f;
	LaserDir = 1.0f;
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
	// from here the shape is the beam, not a warning
	if (ADevourGroundMarker* Marker = LaserMarker.Get())
	{
		Marker->SetAlwaysVisible();
	}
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
	GetWorldTimerManager().SetTimer(PatternTimer, this, &ADevourBoss::FinishPattern, LaserRecovery, false);
}
