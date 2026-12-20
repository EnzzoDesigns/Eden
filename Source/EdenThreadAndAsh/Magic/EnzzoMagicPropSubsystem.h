// World subsystem enforcing MAX_FRAGMENTS = 60 FIFO cap and providing Magic Lab arena prop spawning/reset.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Magic/EnzzoMagicRules.h"
#include "EnzzoMagicPropSubsystem.generated.h"

class AEnzzoMagicProp;

UCLASS()
class EDENTHREADANDASH_API UEnzzoMagicPropSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Registers a newly spawned fragment and destroys oldest fragments beyond MAX_FRAGMENTS (60). */
	void RegisterFragment(AEnzzoMagicProp* Fragment);

	/** Spawns the full Magic Lab prop set (8 crates, 3 pillars, 3 rocks, 1 target dummy) around Origin. */
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Props")
	void SpawnTestArenaProps(const FVector& Origin);

	/** Destroys all spawned arena props and fragments, then re-spawns at the last Origin. */
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Props")
	void ResetTestArenaProps();

	/** Clears all spawned arena props and fragments without respawning. */
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Props")
	void ClearAllPropsAndFragments();

	UFUNCTION(BlueprintPure, Category = "MagicLab|Props")
	int32 GetActiveFragmentCount() const;

	/** Pure helper for unit testing FIFO cap logic without requiring a UWorld. */
	static int32 TrimFragmentQueue(TArray<int32>& Queue, int32 MaxCap = FEnzzoMagicLabConfig::MaxFragments);

private:
	void PruneInvalidRefs();
	FVector SnapToGround(const FVector& Pos, float HalfHeightCm) const;

	TArray<TWeakObjectPtr<AEnzzoMagicProp>> ActiveFragments;
	TArray<TWeakObjectPtr<AEnzzoMagicProp>> ArenaProps;
	FVector LastArenaOrigin = FVector::ZeroVector;
	bool bHasArenaOrigin = false;
};
