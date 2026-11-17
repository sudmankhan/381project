#include "DevourWaveComponent.h"
#include "DevourHealthComponent.h"
#include "DevourCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
	if (WaveEnemyCounts.IsEmpty()) return;
	for (TActorIterator<ADevourEnemy> It(GetWorld()); It; ++It)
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
	if (SpawnLocations.IsEmpty()) return;
	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (UDevourHealthComponent* Health = Player->FindComponentByClass<UDevourHealthComponent>())
		{
			Health->OnDeath.AddDynamic(this, &UDevourWaveComponent::PlayerDied);
			if (Health->IsDead()) { PlayerDied(Health, nullptr); return; }
		}
	}
	BeginNextWave();
}

void UDevourWaveComponent::BeginNextWave()
{
	if (State == EDevourWaveState::Defeated || CurrentWave >= WaveEnemyCounts.Num()) return;
	++CurrentWave;
	State = EDevourWaveState::Fighting;
	PendingSpawns = FMath::Max(0, WaveEnemyCounts[CurrentWave - 1] - ActiveEnemies.Num());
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
	const FDevourWaveSpawn& Spawn = SpawnLocations[SpawnIndex++ % SpawnLocations.Num()];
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
	Enemy->GetHealth()->MaxHealth = Spawn.MaxHealth;
	Enemy->GetMelee()->Attack = Spawn.Attack;
	TrackEnemy(Enemy);
	--PendingSpawns;
	FailedSpawnAttempts = 0;
	Enemy->FinishSpawning(Enemy->GetActorTransform());
	if (PendingSpawns == 0) GetWorld()->GetTimerManager().ClearTimer(SpawnTimer);
	CheckWaveCleared();
}

void UDevourWaveComponent::TrackEnemy(ADevourEnemy* Enemy)
{
	ActiveEnemies.Add(Enemy);
	Enemy->GetHealth()->OnDeath.AddUniqueDynamic(this, &UDevourWaveComponent::EnemyDied);
	Enemy->OnDestroyed.AddUniqueDynamic(this, &UDevourWaveComponent::EnemyDestroyed);
}

void UDevourWaveComponent::EnemyDied(UDevourHealthComponent* Health, AActor* Killer)
{
	EnemyDestroyed(Health->GetOwner());
}

void UDevourWaveComponent::EnemyDestroyed(AActor* Enemy)
{
	if (ActiveEnemies.Remove(Cast<ADevourEnemy>(Enemy)) > 0) CheckWaveCleared();
}

void UDevourWaveComponent::CheckWaveCleared()
{
	if (State != EDevourWaveState::Fighting || GetEnemiesRemaining() > 0) return;
	if (CurrentWave >= WaveEnemyCounts.Num())
	{
		State = EDevourWaveState::Completed;
	}
	else
	{
		State = EDevourWaveState::BetweenWaves;
		GetWorld()->GetTimerManager().SetTimer(WaveTimer, this, &UDevourWaveComponent::BeginNextWave, FMath::Max(BetweenWaveDelay, 0.1f));
	}
}

void UDevourWaveComponent::PlayerDied(UDevourHealthComponent* Health, AActor* Killer)
{
	State = EDevourWaveState::Defeated;
	GetWorld()->GetTimerManager().ClearTimer(WaveTimer);
	GetWorld()->GetTimerManager().ClearTimer(SpawnTimer);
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
