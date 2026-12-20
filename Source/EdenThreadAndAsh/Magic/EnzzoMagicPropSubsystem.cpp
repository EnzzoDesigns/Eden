#include "Magic/EnzzoMagicPropSubsystem.h"
#include "Magic/EnzzoMagicProp.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

int32 UEnzzoMagicPropSubsystem::TrimFragmentQueue(TArray<int32>& Queue, int32 MaxCap)
{
	int32 Removed = 0;
	while (Queue.Num() > MaxCap)
	{
		Queue.RemoveAt(0);
		++Removed;
	}
	return Removed;
}

void UEnzzoMagicPropSubsystem::PruneInvalidRefs()
{
	ActiveFragments.RemoveAll([](const TWeakObjectPtr<AEnzzoMagicProp>& P) { return !P.IsValid(); });
	ArenaProps.RemoveAll([](const TWeakObjectPtr<AEnzzoMagicProp>& P) { return !P.IsValid(); });
}

void UEnzzoMagicPropSubsystem::RegisterFragment(AEnzzoMagicProp* Fragment)
{
	if (!Fragment)
	{
		return;
	}
	PruneInvalidRefs();
	ActiveFragments.Add(Fragment);

	while (ActiveFragments.Num() > FEnzzoMagicLabConfig::MaxFragments)
	{
		TWeakObjectPtr<AEnzzoMagicProp> Oldest = ActiveFragments[0];
		ActiveFragments.RemoveAt(0);
		if (Oldest.IsValid())
		{
			Oldest->Destroy();
		}
	}
}

int32 UEnzzoMagicPropSubsystem::GetActiveFragmentCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AEnzzoMagicProp>& P : ActiveFragments)
	{
		if (P.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

FVector UEnzzoMagicPropSubsystem::SnapToGround(const FVector& Pos, float HalfHeightCm) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return Pos;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnzzoPropSnap), false);
	if (World->LineTraceSingleByChannel(Hit, Pos + FVector(0, 0, 1000.0f), Pos - FVector(0, 0, 2000.0f), ECC_Visibility, Params))
	{
		return FVector(Pos.X, Pos.Y, Hit.ImpactPoint.Z + HalfHeightCm + 2.0f);
	}
	return Pos;
}

void UEnzzoMagicPropSubsystem::ClearAllPropsAndFragments()
{
	for (const TWeakObjectPtr<AEnzzoMagicProp>& P : ActiveFragments)
	{
		if (P.IsValid()) { P->Destroy(); }
	}
	for (const TWeakObjectPtr<AEnzzoMagicProp>& P : ArenaProps)
	{
		if (P.IsValid()) { P->Destroy(); }
	}
	ActiveFragments.Reset();
	ArenaProps.Reset();
}

void UEnzzoMagicPropSubsystem::SpawnTestArenaProps(const FVector& Origin)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ClearAllPropsAndFragments();
	LastArenaOrigin = Origin;
	bHasArenaOrigin = true;

	auto SpawnProp = [this, World](EEnzzoMagicPropKind Kind, const FVector& Loc, bool bSnapGround, float HalfZ)
	{
		const FVector FinalLoc = bSnapGround ? SnapToGround(Loc, HalfZ) : Loc;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (AEnzzoMagicProp* Prop = World->SpawnActor<AEnzzoMagicProp>(AEnzzoMagicProp::StaticClass(), FinalLoc, FRotator::ZeroRotator, Params))
		{
			Prop->ConfigurePreset(Kind);
			ArenaProps.Add(Prop);
		}
	};

	// Exact Magic Lab layout from src/game/props.ts (meters -> cm, Z-up; Three.js -Z -> UE +X forward)
	// 8 Crates (6-crate pyramid + 2 loose)
	const FVector GroundOrigin = SnapToGround(Origin, 0.0f);
	const TArray<FVector> CrateOffsets = {
		FVector(500.f, -620.f, 56.f),
		FVector(500.f, -500.f, 56.f),
		FVector(500.f, -380.f, 56.f),
		FVector(500.f, -560.f, 168.f),
		FVector(500.f, -440.f, 168.f),
		FVector(500.f, -500.f, 280.f),
		FVector(-200.f, 450.f, 56.f),
		FVector(150.f, 620.f, 56.f)
	};
	for (const FVector& Off : CrateOffsets)
	{
		SpawnProp(EEnzzoMagicPropKind::Crate, GroundOrigin + Off, false, 55.0f);
	}

	// 3 Stone Pillars
	const TArray<FVector> PillarOffsets = {
		FVector(900.f, 500.f, 170.f),
		FVector(650.f, 820.f, 170.f),
		FVector(1150.f, 150.f, 170.f)
	};
	for (const FVector& Off : PillarOffsets)
	{
		SpawnProp(EEnzzoMagicPropKind::Pillar, GroundOrigin + Off, true, 170.0f);
	}

	// 3 Loose Rocks
	const TArray<FVector> RockOffsets = {
		FVector(-150.f, -250.f, 48.f),
		FVector(120.f, 260.f, 48.f),
		FVector(-50.f, -750.f, 48.f)
	};
	for (const FVector& Off : RockOffsets)
	{
		SpawnProp(EEnzzoMagicPropKind::Rock, GroundOrigin + Off, true, 48.0f);
	}

	// 1 Target Dummy straight ahead
	SpawnProp(EEnzzoMagicPropKind::TargetDummy, GroundOrigin + FVector(700.f, 0.f, 110.f), true, 110.f);

	// Phase 5 Material Showcase props (Metal, Ice, Foliage) beside the arena
	SpawnProp(EEnzzoMagicPropKind::MetalCrate,     GroundOrigin + FVector(700.f, -260.f, 55.f), true, 55.f);
	SpawnProp(EEnzzoMagicPropKind::IceBlock,       GroundOrigin + FVector(700.f,  260.f, 58.f), true, 58.f);
	SpawnProp(EEnzzoMagicPropKind::FoliageCluster, GroundOrigin + FVector(420.f,  320.f, 55.f), true, 55.f);
}

void UEnzzoMagicPropSubsystem::ResetTestArenaProps()
{
	if (!bHasArenaOrigin)
	{
		return;
	}
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		if (UEnzzoMagicComponent* Magic = PlayerPawn->FindComponentByClass<UEnzzoMagicComponent>())
		{
			Magic->ResetArenaCounters();
		}
	}
	SpawnTestArenaProps(LastArenaOrigin);
}
