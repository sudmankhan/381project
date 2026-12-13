#include "DevourBotBrain.h"
#include "DevourCharacter.h"
#include "DevourGameMode.h"
#include "Combat/DevourBoss.h"
#include "Combat/DevourBossWall.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourGroundMarker.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Combat/DevourProgressionComponent.h"
#include "Combat/DevourWaveComponent.h"
#include "Core/DevourLevelExit.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	constexpr float PlayerRadius = 42.0f;
	constexpr float EscapeMargin = 40.0f;

	const TCHAR* FormName(EDevourForm Form)
	{
		switch (Form)
		{
		case EDevourForm::Executioner: return TEXT("Executioner");
		case EDevourForm::Beast:       return TEXT("Beast");
		case EDevourForm::Mauler:      return TEXT("Mauler");
		case EDevourForm::Bulwark:     return TEXT("Bulwark");
		default:                       return TEXT("Base");
		}
	}

	const TCHAR* AberrationName(EDevourAberration Aberration)
	{
		switch (Aberration)
		{
		case EDevourAberration::Cleave:   return TEXT("Cleave");
		case EDevourAberration::Feast:    return TEXT("Feast");
		case EDevourAberration::Quake:    return TEXT("Quake");
		case EDevourAberration::Carapace: return TEXT("Carapace");
		default:                          return TEXT("None");
		}
	}
}

void FDevourBotBrain::Init(EDevourBotSkill InSkill, int32 Seed)
{
	Skill = InSkill;
	Profile = FDevourBotProfile::For(Skill);
	Random.Initialize(Seed);
	Actions = FDevourBotActions();
	Reset();
}

void FDevourBotBrain::Reset()
{
	Threats.Reset();
	Enemies.Reset();
	Path.Reset();
	Grid.Reset();
	Ignored.Reset();
	Considered.Reset();
	CurrentTarget.Reset();
	PendingRoll = FVector::ZeroVector;
	// world time starts over with the level
	NextTargetAt = NextClickAt = NextFormAt = NextAberrationAt = NextAimErrorAt = 0.0;
	NextPathAt = NextStuckCheck = SidestepUntil = 0.0;
	bWasAttacking = false;
}

void FDevourBotBrain::Tick(ADevourCharacter* InPlayer, APlayerController* InPC, float DeltaSeconds)
{
	Player = InPlayer;
	PC = InPC;
	UWorld* World = Player->GetWorld();
	Now = World->GetTimeSeconds();

	Actions.FormSeconds.FindOrAdd(FormName(Player->GetForms()->GetForm())) += DeltaSeconds;

	Enemies.Reset();
	for (TActorIterator<ADevourEnemy> It(World); It; ++It)
	{
		if (!It->IsPassive() && !It->GetHealth()->IsDead())
		{
			Enemies.Add(*It);
		}
	}
	TrackThreats(DeltaSeconds);

	if (!PendingRoll.IsZero())
	{
		Walk(PendingRoll);
		Player->StartRoll();
		if (Player->IsRolling())
		{
			++Actions.Rolls;
		}
		PendingRoll = FVector::ZeroVector;
		return;
	}
	if (Player->IsRolling())
	{
		return;
	}

	const FDanger Danger = FindDanger(Player->GetActorLocation());
	if (Danger.bActive)
	{
		if (Player->IsDevouring())
		{
			// greedy players keep eating
			if (Profile.bDevoursSafely) Player->DoDevourStop();
			else return;
		}
		const float Speed = FMath::Max(Player->GetCharacterMovement()->GetMaxSpeed(), 100.0f);
		const bool bLocked = Player->GetMelee()->IsAttacking();
		const bool bCanWalkOut = !bLocked && Danger.Distance / Speed < Danger.TimeLeft - 0.05f;
		const bool bRollReady = Player->GetRollCooldownRemaining() <= 0.0f;
		if (!bCanWalkOut && bRollReady && Danger.bUsesRoll)
		{
			// i-frames last about 0.3s, so a good player waits for them to cover the hit
			if (!Profile.bTimesRolls || Danger.TimeLeft <= 0.26f)
			{
				Roll(Danger.Escape);
				return;
			}
		}
		if (!bLocked)
		{
			Walk(Danger.Escape);
			if (ADevourEnemy* Target = CurrentTarget.Get())
			{
				Aim(Target->GetActorLocation(), DeltaSeconds);
			}
			return;
		}
	}

	if (Player->IsDevouring())
	{
		return;
	}

	if (TryDevour(DeltaSeconds))
	{
		return;
	}

	const ADevourGameMode* Mode = World->GetAuthGameMode<ADevourGameMode>();
	if (Mode && Mode->Waves && Mode->Waves->GetWaveState() == EDevourWaveState::Completed)
	{
		GoToExit(DeltaSeconds);
		return;
	}

	ADevourEnemy* Target = PickTarget();
	CurrentTarget = Target;
	ThinkForm(Target);
	if (Target)
	{
		ThinkAberration(Target);
		Fight(Target, DeltaSeconds);
	}
}

FString FDevourBotBrain::Describe() const
{
	if (!Player)
	{
		return FString();
	}
	const ADevourEnemy* Target = CurrentTarget.Get();
	const FDanger Danger = FindDanger(Player->GetActorLocation());
	return FString::Printf(TEXT("state attacking=%d rolling=%d devouring=%d form=%s yaw=%.0f view=%.0f target=%s dist=%.0f reach=%.0f danger=%d threats=%d click_in=%.1f dilation=%.2f"),
		Player->GetMelee()->IsAttacking(), Player->IsRolling(), Player->IsDevouring(), FormName(Player->GetForms()->GetForm()),
		Player->GetActorRotation().Yaw, PC->GetControlRotation().Yaw, *GetNameSafe(Target),
		Target ? FVector::Dist2D(Target->GetActorLocation(), Player->GetActorLocation()) : -1.0f, Target ? ReachOf(Target) : 0.0f,
		Danger.bActive, Threats.Num(), NextClickAt - Now, Player->GetWorld()->GetWorldSettings()->TimeDilation);
}

void FDevourBotBrain::TrackThreats(float DeltaSeconds)
{
	for (auto It = Threats.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (TActorIterator<ADevourGroundMarker> It(Player->GetWorld()); It; ++It)
	{
		ADevourGroundMarker* Marker = *It;
		// flashes fade out, its own quake box is owned by it
		if (!Marker->IsWarning() || Marker->GetOwner() == Player)
		{
			continue;
		}
		const float Yaw = Marker->GetActorRotation().Yaw;
		if (FThreat* Known = Threats.Find(Marker))
		{
			if (DeltaSeconds > 0.0f)
			{
				Known->YawRate = FMath::FindDeltaAngleDegrees(Known->LastYaw, Yaw) / DeltaSeconds;
			}
			Known->LastYaw = Yaw;
			continue;
		}
		FThreat Threat;
		Threat.NoticeAt = Now + FMath::Max(0.05f, Profile.Reaction + Random.FRandRange(-Profile.ReactionJitter, Profile.ReactionJitter));
		Threat.bRespects = Random.FRand() < Profile.DodgeChance;
		Threat.bUsesRoll = Random.FRand() < Profile.RollChance;
		Threat.LastYaw = Yaw;
		Threats.Add(Marker, Threat);
	}
}

FDevourBotBrain::FDanger FDevourBotBrain::FindDanger(const FVector& From) const
{
	FDanger Worst;
	Worst.TimeLeft = TNumericLimits<float>::Max();
	for (const auto& Pair : Threats)
	{
		const ADevourGroundMarker* Marker = Pair.Key.Get();
		const FThreat& Threat = Pair.Value;
		if (!Marker || !Threat.bRespects || Now < Threat.NoticeAt)
		{
			continue;
		}
		const FVector2D Size = Marker->GetSize();
		const FVector Center = Marker->GetActorLocation();
		float TimeLeft = Marker->GetTimeLeft();
		FVector Escape;
		float Distance = 0.0f;
		if (Marker->IsDisc())
		{
			const float Radius = Size.X * 0.5f + PlayerRadius;
			const FVector Out = (From - Center).GetSafeNormal2D();
			const float Dist = FVector::Dist2D(From, Center);
			if (Dist > Radius) continue;
			Escape = Out.IsNearlyZero() ? -Player->GetActorForwardVector() : Out;
			Distance = Radius - Dist + EscapeMargin;
			// a ring that lives this long is a spin, it hurts the whole time
			if (TimeLeft > 1.8f) TimeLeft = 0.3f;
		}
		else if (Size.X > 1000.0f && FMath::Abs(Threat.YawRate) > 5.0f)
		{
			// sweeping beam. roll through it just as it arrives
			const float Bearing = (From - (Center - Marker->GetActorForwardVector() * Size.X * 0.5f)).Rotation().Yaw;
			const float Gap = FMath::UnwindDegrees(Bearing - Marker->GetActorRotation().Yaw) * FMath::Sign(Threat.YawRate);
			TimeLeft = Gap / FMath::Abs(Threat.YawRate);
			if (Gap < 0.0f || TimeLeft > 0.45f) continue;
			const FVector Side = FRotationMatrix(FRotator(0.0f, Bearing, 0.0f)).GetUnitAxis(EAxis::Y);
			Escape = Side * -FMath::Sign(Threat.YawRate);
			// no walking out of this one
			Distance = 10000.0f;
		}
		else
		{
			const FVector Local = Marker->GetActorRotation().UnrotateVector(From - Center);
			const float HalfX = Size.X * 0.5f + PlayerRadius;
			const float HalfY = Size.Y * 0.5f + PlayerRadius;
			if (FMath::Abs(Local.X) > HalfX || FMath::Abs(Local.Y) > HalfY) continue;
			const float SideSign = Local.Y >= 0.0f ? 1.0f : -1.0f;
			Escape = Marker->GetActorRightVector() * SideSign;
			Distance = HalfY - FMath::Abs(Local.Y) + EscapeMargin;
		}
		if (TimeLeft < Worst.TimeLeft)
		{
			Worst.bActive = true;
			Worst.Escape = Escape.GetSafeNormal2D();
			Worst.Distance = Distance;
			Worst.TimeLeft = TimeLeft;
			Worst.bUsesRoll = Threat.bUsesRoll;
		}
	}
	return Worst;
}

bool FDevourBotBrain::IsHazard(const FVector& Where) const
{
	for (const auto& Pair : Threats)
	{
		const ADevourGroundMarker* Marker = Pair.Key.Get();
		if (!Marker || !Pair.Value.bRespects || Now < Pair.Value.NoticeAt)
		{
			continue;
		}
		const FVector2D Size = Marker->GetSize();
		if (Marker->IsDisc())
		{
			if (FVector::Dist2D(Where, Marker->GetActorLocation()) < Size.X * 0.5f + PlayerRadius) return true;
		}
		else if (Size.X <= 1000.0f)
		{
			const FVector Local = Marker->GetActorRotation().UnrotateVector(Where - Marker->GetActorLocation());
			if (FMath::Abs(Local.X) < Size.X * 0.5f + PlayerRadius && FMath::Abs(Local.Y) < Size.Y * 0.5f + PlayerRadius) return true;
		}
	}
	return false;
}

ADevourEnemy* FDevourBotBrain::PickTarget() const
{
	ADevourEnemy* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	const FVector Here = Player->GetActorLocation();
	for (ADevourEnemy* Enemy : Enemies)
	{
		float Score = FVector::Dist2D(Here, Enemy->GetActorLocation());
		if (Profile.bPicksCounters)
		{
			// finish off the weak, stick with the current one so it doesn't flip flop
			Score += Enemy->GetHealth()->GetHealthFraction() * 150.0f;
			if (Enemy == CurrentTarget.Get()) Score -= 120.0f;
			// a raised shield is the worse thing to hit
			if (Enemy->IsGuardUp()) Score += 100.0f;
		}
		else if (Enemy == CurrentTarget.Get())
		{
			Score -= 250.0f;
		}
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Enemy;
		}
	}
	return Best;
}

float FDevourBotBrain::ReachOf(const ADevourEnemy* Target) const
{
	const UDevourMeleeComponent* Melee = Player->GetMelee();
	const FDevourMeleeAttack& Attack = Melee->Attack;
	const float Body = Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
	if (Attack.Shape == EDevourHitShape::Box)
	{
		return Attack.BoxLength * Melee->GetRangeMultiplier() + Body - 30.0f;
	}
	return Attack.Range * Melee->GetRangeMultiplier() + Attack.Radius + Body - 30.0f;
}

int32 FDevourBotBrain::CountEnemiesWithin(float Radius) const
{
	int32 Count = 0;
	for (const ADevourEnemy* Enemy : Enemies)
	{
		if (FVector::Dist2D(Enemy->GetActorLocation(), Player->GetActorLocation()) <= Radius) ++Count;
	}
	return Count;
}

void FDevourBotBrain::Fight(ADevourEnemy* Target, float DeltaSeconds)
{
	UDevourMeleeComponent* Melee = Player->GetMelee();
	const FVector Here = Player->GetActorLocation();
	FVector There = Target->GetActorLocation();

	// boss back is softer, circle round while it is busy with a move
	const ADevourBoss* Boss = Cast<ADevourBoss>(Target);
	FVector Stand = There;
	if (Boss && Profile.bPositions && Boss->IsPatternActive() && !Boss->IsSpinning())
	{
		Stand = There - Boss->GetActorForwardVector() * 180.0f;
	}

	const float Distance = FVector::Dist2D(Here, There);
	const float Reach = ReachOf(Target);
	const bool bAttacking = Melee->IsAttacking();
	if (bWasAttacking && !bAttacking)
	{
		NextClickAt = Now + Random.FRandRange(Profile.HesitateMin, Profile.HesitateMax);
	}
	bWasAttacking = bAttacking;

	if (Now >= NextAimErrorAt)
	{
		NextAimErrorAt = Now + 0.8;
		AimOffset = Random.FRandRange(-Profile.AimError, Profile.AimError);
	}
	const float WantYaw = (There - Here).Rotation().Yaw + AimOffset;
	TurnTo(WantYaw, DeltaSeconds);

	// nearly dead and good at this: don't trade, wait out their swing
	if (Profile.bPositions && !bAttacking && Player->GetHealth()->GetHealthFraction() < 0.3f
		&& Target->GetMelee()->IsAttacking() && !Target->GetMelee()->IsInRecovery() && Distance < 350.0f)
	{
		Walk((Here - There).GetSafeNormal2D());
		return;
	}

	const FVector Toward = (There - Here).GetSafeNormal2D();
	if (Distance > Reach * 0.85f)
	{
		if (!bAttacking)
		{
			// don't walk back into a swing it just stepped out of
			if (IsHazard(Here + Toward * 80.0f)) return;
			MoveTo(Stand, Reach * 0.6f, DeltaSeconds);
		}
		if (Distance > Reach) return;
	}
	else if (!bAttacking && Stand != There && FVector::Dist2D(Here, Stand) > 100.0f)
	{
		MoveTo(Stand, 60.0f, DeltaSeconds);
	}

	// actor yaw is where the swing goes, and it only turns between swings
	const float Facing = bAttacking ? Player->GetActorRotation().Yaw : PC->GetControlRotation().Yaw;
	if (FMath::Abs(FMath::FindDeltaAngleDegrees(FMath::UnwindDegrees(Facing), FMath::UnwindDegrees(WantYaw))) > 30.0f + Profile.AimError)
	{
		return;
	}
	if (Now < NextClickAt)
	{
		return;
	}
	if (bAttacking && !Profile.bGreedy)
	{
		// only chain the next step when nothing is about to land here
		if (FindDanger(Here).bActive) return;
	}
	Player->DoAttack();
	if (!bAttacking && Melee->IsAttacking())
	{
		++Actions.Swings;
	}
	NextClickAt = Now + 0.12;
}

void FDevourBotBrain::ThinkForm(ADevourEnemy* Target)
{
	if (Now < NextFormAt)
	{
		return;
	}
	UDevourFormComponent* Forms = Player->GetForms();
	TArray<EDevourForm> Owned;
	for (const EDevourForm Form : { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark })
	{
		if (Forms->IsFormUnlocked(Form)) Owned.Add(Form);
	}
	if (Owned.IsEmpty())
	{
		NextFormAt = Now + 1.0;
		return;
	}
	// anything beats bare hands
	const bool bBare = Forms->GetForm() == EDevourForm::Base;
	NextFormAt = Now + (bBare ? 1.0 : Profile.FormThink * Random.FRandRange(0.7f, 1.3f));

	EDevourForm Want = Forms->GetForm();
	if (!Profile.bPicksCounters)
	{
		Want = Owned[Random.RandRange(0, Owned.Num() - 1)];
	}
	else if (Target)
	{
		const bool bCrowd = CountEnemiesWithin(450.0f) >= 3;
		const bool bHurt = Player->GetHealth()->GetHealthFraction() < 0.35f;
		const bool bElite = Target->GetTier() == EDevourEnemyTier::Elite;
		if (Profile.bPositions && Target->IsGuardUp() && !Cast<ADevourBoss>(Target)) Want = EDevourForm::Beast;
		else if (bCrowd) Want = EDevourForm::Mauler;
		else if (bHurt) Want = EDevourForm::Mauler;
		else if (bElite && Target->GetGrantedForm() == EDevourForm::Beast) Want = EDevourForm::Bulwark;
		else Want = EDevourForm::Executioner;

		// switching to bulwark hands the roll back
		if (Profile.bPositions && Player->GetRollCooldownRemaining() > 1.5f && FindDanger(Player->GetActorLocation()).bActive)
		{
			Want = EDevourForm::Bulwark;
		}
		if (!Owned.Contains(Want))
		{
			Want = Owned.Contains(EDevourForm::Executioner) ? EDevourForm::Executioner : Owned.Last();
		}
	}
	if (Want != Forms->GetForm() && Forms->IsFormUnlocked(Want) && Forms->GetSwitchCooldownRemaining() <= 0.0f)
	{
		Player->DoSelectForm(Want);
	}
}

void FDevourBotBrain::ThinkAberration(ADevourEnemy* Target)
{
	if (Now < NextAberrationAt)
	{
		return;
	}
	NextAberrationAt = Now + (Profile.bRotatesAberrations ? 0.25 : 1.0);

	UDevourAberrationComponent* Aberrations = Player->GetAberrations();
	if (Aberrations->IsAberrationActive() || Aberrations->IsChanneling())
	{
		return;
	}
	const float Distance = FVector::Dist2D(Player->GetActorLocation(), Target->GetActorLocation());
	const bool bElite = Target->GetTier() == EDevourEnemyTier::Elite;
	const float Health = Player->GetHealth()->GetHealthFraction();

	auto Fits = [&](EDevourAberration Power)
	{
		if (!Profile.bPicksCounters) return Distance < 600.0f;
		switch (Power)
		{
		case EDevourAberration::Cleave:   return Distance < 300.0f;
		case EDevourAberration::Feast:    return Distance < 700.0f && (Health < 0.75f || bElite);
		case EDevourAberration::Quake:    return Distance < 350.0f && (bElite || CountEnemiesWithin(450.0f) >= 2);
		case EDevourAberration::Carapace: return Distance < 300.0f;
		default:                          return false;
		}
	};

	EDevourAberration Use = Aberrations->GetEquipped();
	if (Profile.bRotatesAberrations)
	{
		// best ready one for the moment
		for (const EDevourAberration Power : { EDevourAberration::Feast, EDevourAberration::Quake, EDevourAberration::Cleave, EDevourAberration::Carapace })
		{
			if (Aberrations->IsAberrationUnlocked(Power) && Aberrations->GetCooldownRemaining(Power) <= 0.0f && Fits(Power))
			{
				Aberrations->Equip(Power);
				Use = Power;
				break;
			}
		}
	}
	if (Use == EDevourAberration::None || Aberrations->GetCooldownRemaining(Use) > 0.0f || !Fits(Use)
		|| Random.FRand() >= Profile.AberrationChance)
	{
		return;
	}
	// cleave swings where the camera points
	Player->DoAberration();
	if (Aberrations->GetCooldownRemaining(Use) > 0.0f)
	{
		++Actions.Aberrations.FindOrAdd(AberrationName(Use));
	}
}

bool FDevourBotBrain::TryDevour(float DeltaSeconds)
{
	ADevourEnemy* Corpse = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<ADevourEnemy> It(Player->GetWorld()); It; ++It)
	{
		if (!It->IsDevourable() || Ignored.Contains(*It)) continue;
		if (!Considered.Contains(*It))
		{
			Considered.Add(*It);
			// new players forget about corpses nothing is forcing them to eat
			if (!Profile.bPicksCounters && !It->RequiresDevourToAdvance() && Random.FRand() < 0.3f)
			{
				Ignored.Add(*It);
				continue;
			}
		}
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation());
		if (Distance < Best)
		{
			Best = Distance;
			Corpse = *It;
		}
	}
	if (!Corpse)
	{
		return false;
	}
	if (Profile.bDevoursSafely && CountEnemiesWithin(400.0f) > 0)
	{
		return false;
	}
	if (Player->GetMelee()->IsAttacking())
	{
		return true;
	}
	// the game allows 200 in 3d, elite bodies sit high
	if (FVector::Dist(Corpse->GetActorLocation(), Player->GetActorLocation()) > 195.0f)
	{
		Aim(Corpse->GetActorLocation(), DeltaSeconds);
		MoveTo(Corpse->GetActorLocation(), 60.0f, DeltaSeconds);
		return true;
	}

	const UDevourProgressionComponent* Progression = Player->FindComponentByClass<UDevourProgressionComponent>();
	const EDevourAberration Power = Corpse->GetGrantedAberration();
	const bool bMaxed = Progression && Power != EDevourAberration::None
		&& Progression->GetRankForAberration(Power) >= Progression->GetMaxRank();
	if (Profile.bSkipsMaxedRanks && bMaxed)
	{
		if (Player->SkipDevour()) ++Actions.Skips;
		return true;
	}
	Player->DoDevourStart();
	if (Player->IsDevouring()) ++Actions.Devours;
	return true;
}

void FDevourBotBrain::GoToExit(float DeltaSeconds)
{
	for (TActorIterator<ADevourLevelExit> It(Player->GetWorld()); It; ++It)
	{
		Aim(It->GetActorLocation(), DeltaSeconds);
		if (It->CanInteract(Player))
		{
			It->TryInteract(Player);
			return;
		}
		if (!MoveTo(It->GetActorLocation(), 80.0f, DeltaSeconds))
		{
			Walk((It->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D());
		}
		return;
	}
}

bool FDevourBotBrain::MoveTo(const FVector& Goal, float Acceptance, float DeltaSeconds)
{
	const FVector Here = Player->GetActorLocation();
	if (FVector::Dist2D(Here, Goal) <= Acceptance)
	{
		return false;
	}

	if (Now >= NextPathAt || FVector::Dist2D(Goal, PathGoal) > 150.0f)
	{
		NextPathAt = Now + 0.3;
		PathGoal = Goal;
		PathIndex = 0;
		Path = Grid.Find(Player->GetWorld(), Here, Goal);
	}
	while (Path.IsValidIndex(PathIndex) && FVector::Dist2D(Here, Path[PathIndex]) < 50.0f)
	{
		++PathIndex;
	}
	const FVector Next = Path.IsValidIndex(PathIndex) ? Path[PathIndex] : Goal;
	FVector Direction = (Next - Here).GetSafeNormal2D();

	// snagged on something: slide sideways for a moment
	if (Now >= NextStuckCheck)
	{
		if (NextStuckCheck > 0.0 && Now - NextStuckCheck < 0.5 && FVector::Dist2D(Here, StuckSample) < 30.0f)
		{
			SidestepUntil = Now + 0.6;
			SidestepSign = Random.FRand() < 0.5f ? -1.0f : 1.0f;
		}
		StuckSample = Here;
		NextStuckCheck = Now + 0.8;
	}
	if (Now < SidestepUntil)
	{
		Direction = (FVector::CrossProduct(Direction, FVector::UpVector) * SidestepSign + Direction * 0.3f).GetSafeNormal2D();
	}
	Walk(Direction);
	return true;
}

void FDevourBotBrain::Walk(const FVector& Direction)
{
	FVector Dir = Direction.GetSafeNormal2D();
	// boss walls hurt to touch and the navmesh doesn't know about them
	for (TActorIterator<ADevourBossWall> It(Player->GetWorld()); It && Profile.bPicksCounters; ++It)
	{
		const FVector Scale = It->GetActorScale3D().IsUnit() && It->GetRootComponent()
			? It->GetRootComponent()->GetRelativeScale3D() : It->GetActorScale3D();
		const FVector Ahead = It->GetActorRotation().UnrotateVector(Player->GetActorLocation() + Dir * 90.0f - It->GetActorLocation());
		if (FMath::Abs(Ahead.X) < Scale.X * 50.0f + PlayerRadius && FMath::Abs(Ahead.Y) < Scale.Y * 50.0f + PlayerRadius + 20.0f)
		{
			// slide along it toward the nearer end
			const FVector Local = It->GetActorRotation().UnrotateVector(Player->GetActorLocation() - It->GetActorLocation());
			Dir = It->GetActorForwardVector() * (Local.X >= 0.0f ? 1.0f : -1.0f);
			break;
		}
	}
	// same as pushing the stick: convert to camera relative
	const FRotator Yaw(0.0f, PC->GetControlRotation().Yaw, 0.0f);
	const FVector Forward = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	Player->DoMove(FVector::DotProduct(Dir, Right), FVector::DotProduct(Dir, Forward));
}

void FDevourBotBrain::Aim(const FVector& At, float DeltaSeconds)
{
	TurnTo((At - Player->GetActorLocation()).Rotation().Yaw, DeltaSeconds);
}

void FDevourBotBrain::TurnTo(float Yaw, float DeltaSeconds)
{
	FRotator View = PC->GetControlRotation();
	const float Delta = FMath::UnwindDegrees(Yaw - View.Yaw);
	const float Step = Profile.TurnRate * DeltaSeconds;
	// keep it wrapped, the angle math only handles one turn of drift
	View.Yaw = FMath::UnwindDegrees(View.Yaw + FMath::Clamp(Delta, -Step, Step));
	View.Pitch = -20.0f;
	PC->SetControlRotation(View);
}

void FDevourBotBrain::Roll(const FVector& Direction)
{
	PendingRoll = Direction;
	Walk(Direction);
}
