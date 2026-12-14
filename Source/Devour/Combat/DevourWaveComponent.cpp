#include "DevourWaveComponent.h"
#include "DevourBoss.h"
#include "DevourHealthComponent.h"
#include "DevourCharacter.h"
#include "DevourEnemySpawner.h"
#include "DevourWaveDirector.h"
#include "Core/DevourGameInstance.h"
#include "Core/DevourLore.h"
#include "Audio/DevourAudio.h"
#include "UI/DevourLoreCard.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

UDevourWaveComponent::UDevourWaveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDevourWaveComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bEnabled && GetOwner()->HasAuthority())
	{
		// Let placed enemies and the player finish BeginPlay before binding health events.
		WaveTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UDevourWaveComponent::InitializeEncounter);
	}
}

void UDevourWaveComponent::InitializeEncounter()
{
	// a director holds the whole wave list, so it wins over spawner actors and placed enemies
	for (TActorIterator<ADevourWaveDirector> It(GetWorld()); It; ++It)
	{
		Director = *It;
		break;
	}
	if (Director)
	{
		SpawnerWaveCount = Director->GetLastWave();
		bUseSpawners = true;
		if (SpawnerWaveCount == 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s has no rows with an EnemyClass, no waves will run."), *GetNameSafe(Director));
		}
	}

	// otherwise spawner actors take over: placed enemies are no longer templates, the spawners define every wave
	for (TActorIterator<ADevourEnemySpawner> It(GetWorld()); !Director && It; ++It)
	{
		if (!It->EnemyClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s has no EnemyClass, skipping it."), *GetNameSafe(*It));
			continue;
		}
		Spawners.Add(*It);
		SpawnerWaveCount = FMath::Max(SpawnerWaveCount, It->Wave);
	}
	if (!Director)
	{
		bUseSpawners = !Spawners.IsEmpty();
	}

	if (!bUseSpawners && WaveEnemyCounts.IsEmpty()) return;
	for (TActorIterator<ADevourEnemy> It(GetWorld()); !bUseSpawners && It; ++It)
	{
		ADevourEnemy* Enemy = *It;
		if (Enemy->IsPassive() || Enemy->GetHealth()->IsDead()) continue;
		FDevourWaveSpawn& Spawn = SpawnLocations.AddDefaulted_GetRef();
		Spawn.EnemyClass = Enemy->GetClass();
		Spawn.Transform = Enemy->GetActorTransform();
		Spawn.Tier = Enemy->GetTier();
		Spawn.Form = Enemy->GetGrantedForm();
		Spawn.Aberration = Enemy->GetGrantedAberration();
		Spawn.MaxHealth = Enemy->GetHealth()->MaxHealth;
		Spawn.Attack = Enemy->GetMelee()->Attack;
		TrackEnemy(Enemy);
	}
	// Empty levels and tutorial dummy-only rooms do not start an encounter.
	if (!bUseSpawners && SpawnLocations.IsEmpty()) return;
	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (UDevourHealthComponent* Health = Player->FindComponentByClass<UDevourHealthComponent>())
		{
			Health->OnDeath.AddDynamic(this, &UDevourWaveComponent::PlayerDied);
			if (Health->IsDead()) { PlayerDied(Health, nullptr); return; }
		}
	}
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		// retrying the boss skips straight to its wave
		CurrentWave = FMath::Max(GI->TakeResumeWave() - 1, 0);
	}
	BeginNextWave();
}

void UDevourWaveComponent::BeginNextWave()
{
	if (State == EDevourWaveState::Defeated || CurrentWave >= GetTotalWaves()) return;
	++CurrentWave;
	State = EDevourWaveState::Fighting;
	DevourAudio::Play2D(this, DevourAudio::ESound::WaveStart);
	DevourAudio::StartLoop(GetOwner(), DevourAudio::ESound::AmbTension, 3.0f);
	if (bUseSpawners)
	{
		// every spawner on this wave queues Count enemies
		WaveQueue.Reset();
		if (Director)
		{
			for (const FDevourWaveEntry& Row : Director->Entries)
			{
				if (!Row.EnemyClass || Row.Wave != CurrentWave) continue;
				for (int32 i = 0; i < Row.Count; ++i)
				{
					FDevourWaveSpawn& Entry = WaveQueue.AddDefaulted_GetRef();
					Entry.EnemyClass = Row.EnemyClass;
					Entry.Transform = Director->GetSpawnTransform(Row, i);
					Entry.Tier = Row.Tier;
					Entry.Form = Row.GrantedForm;
					Entry.Aberration = Row.GrantedAberration;
					Entry.bFromSpawner = true;
					Entry.bRequiresDevour = Row.bRequiresDevour;
				}
			}
		}
		for (ADevourEnemySpawner* Spawner : Spawners)
		{
			if (!Spawner || Spawner->Wave != CurrentWave) continue;
			for (int32 i = 0; i < Spawner->Count; ++i)
			{
				FDevourWaveSpawn& Entry = WaveQueue.AddDefaulted_GetRef();
				Entry.EnemyClass = Spawner->EnemyClass;
				Entry.Transform = Spawner->GetActorTransform();
				Entry.Tier = Spawner->Tier;
				Entry.Form = Spawner->GrantedForm;
				Entry.Aberration = Spawner->GrantedAberration;
				Entry.bFromSpawner = true;
				Entry.bRequiresDevour = Spawner->bRequiresDevour;
			}
		}
		PendingSpawns = WaveQueue.Num();
		const bool bBossWave = WaveQueue.ContainsByPredicate([](const FDevourWaveSpawn& Entry) { return Entry.EnemyClass->IsChildOf<ADevourBoss>(); });
		UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance());
		if (bBossWave && GI)
		{
			GI->SaveBossCheckpoint(GetWorld(), CurrentWave);
		}
	}
	else
	{
		PendingSpawns = FMath::Max(0, WaveEnemyCounts[CurrentWave - 1] - ActiveEnemies.Num());
	}
	FailedSpawnAttempts = 0;
	SpawnIndex = 0;
	if (PendingSpawns > 0)
	{
		GetWorld()->GetTimerManager().SetTimer(SpawnTimer, this, &UDevourWaveComponent::SpawnNextEnemy, FMath::Max(SpawnInterval, 0.1f), true);
	}
	CheckWaveCleared();
}

void UDevourWaveComponent::SpawnNextEnemy()
{
	if (State != EDevourWaveState::Fighting || PendingSpawns <= 0) return;
	// spawner mode drains the queue, old mode cycles the placed enemies' locations
	const int32 QueueIndex = bUseSpawners ? SpawnIndex % WaveQueue.Num() : 0;
	const FDevourWaveSpawn Spawn = bUseSpawners ? WaveQueue[QueueIndex] : SpawnLocations[SpawnIndex % SpawnLocations.Num()];
	++SpawnIndex;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	Params.bDeferConstruction = true;
	ADevourEnemy* Enemy = GetWorld()->SpawnActor<ADevourEnemy>(Spawn.EnemyClass, Spawn.Transform, Params);
	if (!Enemy)
	{
		// Keep the queued enemy and try a different authored location next time.
		if (++FailedSpawnAttempts >= 50)
		{
			GetWorld()->GetTimerManager().ClearTimer(SpawnTimer);
			State = EDevourWaveState::SpawnBlocked;
			UE_LOG(LogTemp, Error, TEXT("Wave %d could not spawn at any enemy location. Check spawn collision."), CurrentWave);
		}
		return;
	}
	Enemy->ConfigureWaveEnemy(Spawn.Tier, Spawn.Form, Spawn.Aberration);
	// wave enemies come to the player, otherwise the wave stalls on whoever is out of earshot
	Enemy->SetHunting();
	if (Spawn.bFromSpawner)
	{
		Enemy->SetRequiresDevour(Spawn.bRequiresDevour);
		WaveQueue.RemoveAt(QueueIndex);
	}
	else
	{
		Enemy->GetHealth()->MaxHealth = Spawn.MaxHealth;
		Enemy->GetMelee()->Attack = Spawn.Attack;
	}
	// last, so saved health and attack numbers are scaled too. health reads MaxHealth in BeginPlay, which is after this
	ApplyThreat(Enemy);
	TrackEnemy(Enemy);
	--PendingSpawns;
	FailedSpawnAttempts = 0;
	// the transform it was spawned with. the actor's current one already has the elite scale, which would apply twice
	Enemy->FinishSpawning(Spawn.Transform);
	DevourAudio::PlayFrom(Enemy, DevourAudio::ESound::EnemySpawn);
	if (Spawn.Tier == EDevourEnemyTier::Elite)
	{
		DevourAudio::PlayFrom(Enemy, DevourAudio::ESound::ScreamElite);
	}
	if (PendingSpawns == 0) GetWorld()->GetTimerManager().ClearTimer(SpawnTimer);
	CheckWaveCleared();
}

float UDevourWaveComponent::GetThreat() const
{
	int32 Cleared = 0;
	if (const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		Cleared = GI->WavesCleared;
	}
	return 1.0f - FMath::Exp(-ThreatRate * Cleared);
}

void UDevourWaveComponent::ApplyThreat(ADevourEnemy* Enemy) const
{
	if (Enemy->IsPassive())
	{
		return;
	}
	float Threat = GetThreat();
	if (Enemy->GetTier() == EDevourEnemyTier::Elite)
	{
		Threat *= EliteThreatScale;
	}
	if (Threat <= 0.0f)
	{
		return;
	}
	Enemy->GetHealth()->MaxHealth *= 1.0f + MaxHealthBonus * Threat;
	Enemy->GetMelee()->Attack.Damage *= 1.0f + MaxDamageBonus * Threat;
	Enemy->GetCharacterMovement()->MaxWalkSpeed *= 1.0f + MaxSpeedBonus * Threat;
}

void UDevourWaveComponent::TrackEnemy(ADevourEnemy* Enemy)
{
	ActiveEnemies.Add(Enemy);
	if (Enemy->GetGrantedForm() != EDevourForm::Base)
	{
		WaveForms.Add(Enemy->GetGrantedForm());
	}
	if (Enemy->RequiresDevourToAdvance())
	{
		GateEnemies.Add(Enemy);
	}
	Enemy->GetHealth()->OnDeath.AddUniqueDynamic(this, &UDevourWaveComponent::EnemyDied);
	Enemy->OnDestroyed.AddUniqueDynamic(this, &UDevourWaveComponent::EnemyDestroyed);
}

void UDevourWaveComponent::EnemyDied(UDevourHealthComponent* Health, AActor* Killer)
{
	// a dead gate elite stays in GateEnemies until its corpse is devoured
	if (ActiveEnemies.Remove(Cast<ADevourEnemy>(Health->GetOwner())) > 0) CheckWaveCleared();
}

void UDevourWaveComponent::EnemyDestroyed(AActor* Enemy)
{
	ADevourEnemy* Dead = Cast<ADevourEnemy>(Enemy);
	const bool bWasActive = ActiveEnemies.Remove(Dead) > 0;
	const bool bWasGate = GateEnemies.Remove(Dead) > 0;
	if (bWasActive || bWasGate) CheckWaveCleared();
}

void UDevourWaveComponent::CheckWaveCleared()
{
	if ((State != EDevourWaveState::Fighting && State != EDevourWaveState::AwaitingDevour) || GetEnemiesRemaining() > 0) return;
	if (!GateEnemies.IsEmpty())
	{
		State = EDevourWaveState::AwaitingDevour;
		// the corpse can end up somewhere nobody can get to, and the level would stall on it
		if (!GetWorld()->GetTimerManager().IsTimerActive(CorpseTimer))
		{
			GetWorld()->GetTimerManager().SetTimer(CorpseTimer, this, &UDevourWaveComponent::PullGateCorpse, FMath::Max(CorpsePullDelay, 1.0f), true);
		}
		return;
	}
	GetWorld()->GetTimerManager().ClearTimer(CorpseTimer);
	// wave is really over, enemies get tougher from here
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		++GI->WavesCleared;
		const FText ThreatLine = DevourLore::GetThreatLine(GI->WavesCleared);
		if (!ThreatLine.IsEmpty())
		{
			UDevourLoreCard::ShowToast(this, FText::GetEmpty(), ThreatLine, 4.5f);
			DevourAudio::Play2D(this, DevourAudio::ESound::ScreamThreat);
		}
	}
	DevourAudio::Play2D(this, DevourAudio::ESound::WaveClear);
	DevourAudio::StopLoop(GetOwner(), DevourAudio::ESound::AmbTension, 3.0f);
	// reward the player
	if (ADevourCharacter* Player = Cast<ADevourCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		Player->ApplyWaveHeal();
		if (UDevourFormComponent* PlayerForms = Player->GetForms())
		{
			for (const EDevourForm Form : WaveForms)
			{
				PlayerForms->UnlockForm(Form);
			}
		}
	}
	WaveForms.Reset();
	if (CurrentWave >= GetTotalWaves())
	{
		State = EDevourWaveState::Completed;
		OnEncounterCompleted.Broadcast();
	}
	else
	{
		State = EDevourWaveState::BetweenWaves;
		GetWorld()->GetTimerManager().SetTimer(WaveTimer, this, &UDevourWaveComponent::BeginNextWave, FMath::Max(BetweenWaveDelay, 0.1f));
	}
}

ADevourEnemy* UDevourWaveComponent::GetGateCorpse() const
{
	for (ADevourEnemy* Enemy : GateEnemies)
	{
		if (Enemy && Enemy->IsDevourable()) return Enemy;
	}
	return nullptr;
}

void UDevourWaveComponent::PullGateCorpse()
{
	ADevourEnemy* Corpse = GetGateCorpse();
	const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	// already within reach, leave it where it is
	if (!Corpse || !Player || FVector::Dist(Corpse->GetActorLocation(), Player->GetActorLocation()) <= 180.0f) return;

	// just in front of the player, or right on them if a wall is in the way
	FVector Spot = Player->GetActorLocation();
	const FVector Ahead = Spot + Player->GetActorForwardVector() * 120.0f;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DevourCorpsePull), false, Player);
	Query.AddIgnoredActor(Corpse);
	if (!GetWorld()->LineTraceTestByChannel(Spot, Ahead, ECC_Visibility, Query))
	{
		Spot = Ahead;
	}
	// the elite's capsule is a different height, keep its feet on the floor
	Spot.Z += Corpse->GetSimpleCollisionHalfHeight() - Player->GetSimpleCollisionHalfHeight();

	// a ragdoll lives wherever it flopped, not where the capsule is. cut it loose so it only moves once,
	// and set the bottom of the body on the floor or it lands underneath
	USkeletalMeshComponent* Body = Corpse->GetMesh();
	if (Body->GetPhysicsAsset() && Body->IsSimulatingPhysics())
	{
		Body->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		const FBoxSphereBounds Bounds = Body->Bounds;
		const float FloorZ = Spot.Z - Corpse->GetSimpleCollisionHalfHeight();
		const FVector Delta(Spot.X - Bounds.Origin.X, Spot.Y - Bounds.Origin.Y, FloorZ + Bounds.BoxExtent.Z - Bounds.Origin.Z);
		Body->AddWorldOffset(Delta, false, nullptr, ETeleportType::TeleportPhysics);
	}
	Corpse->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
}

void UDevourWaveComponent::PlayerDied(UDevourHealthComponent* Health, AActor* Killer)
{
	State = EDevourWaveState::Defeated;
	GetWorld()->GetTimerManager().ClearTimer(CorpseTimer);
	DevourAudio::StopLoop(GetOwner(), DevourAudio::ESound::AmbTension, 1.0f);
	GetWorld()->GetTimerManager().ClearTimer(WaveTimer);
	GetWorld()->GetTimerManager().ClearTimer(SpawnTimer);
}

int32 UDevourWaveComponent::GetTotalWaves() const
{
	return bUseSpawners ? SpawnerWaveCount : WaveEnemyCounts.Num();
}

float UDevourWaveComponent::GetNextWaveTimeRemaining() const
{
	return FMath::Max(0.0f, GetWorld()->GetTimerManager().GetTimerRemaining(WaveTimer));
}

void UDevourWaveComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorld()->GetTimerManager().ClearAllTimersForObject(this);
	Super::EndPlay(Reason);
}

void UDevourWaveComponent::ForceComplete()
{
	if (State == EDevourWaveState::Completed) return;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(WaveTimer);
	Timers.ClearTimer(SpawnTimer);
	Timers.ClearTimer(CorpseTimer);
	// done first, so the enemies being destroyed below don't count as a wave clearing
	State = EDevourWaveState::Completed;
	PendingSpawns = 0;
	TSet<TObjectPtr<ADevourEnemy>> Left = ActiveEnemies;
	Left.Append(GateEnemies);
	ActiveEnemies.Reset();
	GateEnemies.Reset();
	for (ADevourEnemy* Enemy : Left)
	{
		if (Enemy) Enemy->Destroy();
	}
	OnEncounterCompleted.Broadcast();
}

#if !UE_BUILD_SHIPPING
namespace
{
	FAutoConsoleCommandWithWorld ClearLevelCommand(
		TEXT("Devour.ClearLevel"),
		TEXT("skips the fight, to test the door reveal and the ending"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
			if (UDevourWaveComponent* Waves = Mode ? Mode->FindComponentByClass<UDevourWaveComponent>() : nullptr)
			{
				Waves->ForceComplete();
			}
		}));
}
#endif
