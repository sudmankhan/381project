#include "DevourBotPath.h"
#include "Combat/DevourBossWall.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

namespace
{
	constexpr float CellSize = 60.0f;
	constexpr int32 MaxVisited = 8000;
	// how much the floor may change between neighbours, enough for stairs
	constexpr float StepLimit = 70.0f;

	FIntPoint ToCell(const FVector& At)
	{
		return FIntPoint(FMath::RoundToInt(At.X / CellSize), FMath::RoundToInt(At.Y / CellSize));
	}

	// people and boss walls move, so they aren't part of the map
	FCollisionQueryParams StaticOnly(UWorld* World)
	{
		FCollisionQueryParams Query;
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			Query.AddIgnoredActor(*It);
		}
		for (TActorIterator<ADevourBossWall> It(World); It; ++It)
		{
			Query.AddIgnoredActor(*It);
		}
		return Query;
	}
}

const FDevourBotPath::FCell* FDevourBotPath::Look(UWorld* World, const FIntPoint& At, float FromFloor)
{
	if (const FCell* Known = Cells.Find(At))
	{
		return Known;
	}
	const FVector Spot(At.X * CellSize, At.Y * CellSize, FromFloor);
	const FCollisionQueryParams Query = StaticOnly(World);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Spot + FVector(0.0f, 0.0f, StepLimit), Spot - FVector(0.0f, 0.0f, StepLimit + 30.0f), ECC_Pawn, Query))
	{
		return nullptr;
	}
	const float Floor = Hit.ImpactPoint.Z;
	// slightly narrower than the player so tight doors still count, lifted so steps don't read as walls
	const bool bBlocked = World->OverlapBlockingTestByChannel(FVector(Spot.X, Spot.Y, Floor + 112.0f), FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(36.0f, 70.0f), Query);
	return &Cells.Add(At, { Floor, !bBlocked });
}

TArray<FVector> FDevourBotPath::Find(UWorld* World, const FVector& From, const FVector& To)
{
	struct FNode
	{
		float Score;
		FIntPoint Cell;
		bool operator<(const FNode& Other) const { return Score < Other.Score; }
	};

	const FIntPoint Start = ToCell(From);
	const FIntPoint Goal = ToCell(To);
	auto Guess = [&Goal](const FIntPoint& Cell) { return static_cast<float>(FVector2D(Cell - Goal).Size()); };

	FHitResult Under;
	const float StartFloor = World->LineTraceSingleByChannel(Under, From, From - FVector(0.0f, 0.0f, 300.0f), ECC_Pawn, StaticOnly(World))
		? Under.ImpactPoint.Z : From.Z - 96.0f;

	TArray<FNode> Frontier;
	TMap<FIntPoint, float> Cost;
	TMap<FIntPoint, float> Floors;
	TMap<FIntPoint, FIntPoint> Parent;
	Frontier.HeapPush({ Guess(Start), Start });
	Cost.Add(Start, 0.0f);
	Floors.Add(Start, StartFloor);
	FIntPoint Best = Start;

	for (int32 Visited = 0; Visited < MaxVisited && !Frontier.IsEmpty(); ++Visited)
	{
		FNode Node;
		Frontier.HeapPop(Node);
		if (Guess(Node.Cell) < Guess(Best)) Best = Node.Cell;
		if (Node.Cell == Goal) break;

		const float Floor = Floors[Node.Cell];
		auto Passable = [&](const FIntPoint& At, float& OutFloor)
		{
			const FCell* Cell = Look(World, At, Floor);
			if (!Cell || !Cell->bOpen || FMath::Abs(Cell->Floor - Floor) > StepLimit) return false;
			OutFloor = Cell->Floor;
			return true;
		};

		for (int32 DX = -1; DX <= 1; ++DX)
		{
			for (int32 DY = -1; DY <= 1; ++DY)
			{
				if (!DX && !DY) continue;
				const FIntPoint Next = Node.Cell + FIntPoint(DX, DY);
				float NextFloor = 0.0f;
				float Unused = 0.0f;
				if (!Passable(Next, NextFloor)) continue;
				// no cutting corners
				if (DX && DY && (!Passable(Node.Cell + FIntPoint(DX, 0), Unused) || !Passable(Node.Cell + FIntPoint(0, DY), Unused))) continue;
				const float NewCost = Cost[Node.Cell] + (DX && DY ? 1.414f : 1.0f);
				const float* Old = Cost.Find(Next);
				if (Old && *Old <= NewCost) continue;
				Cost.Add(Next, NewCost);
				Floors.Add(Next, NextFloor);
				Parent.Add(Next, Node.Cell);
				Frontier.HeapPush({ NewCost + Guess(Next), Next });
			}
		}
	}

	TArray<FVector> Points;
	for (FIntPoint Cell = Best; Cell != Start; Cell = Parent[Cell])
	{
		Points.Insert(FVector(Cell.X * CellSize, Cell.Y * CellSize, From.Z), 0);
	}
	if (Best == Goal)
	{
		Points.Add(To);
	}
	return Points;
}
