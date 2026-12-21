// Central World Destruction Permission, Auto-Interaction, Terrain Crater & Persistence Subsystem.
// Manages Protected, CosmeticOnly, PartialDestruction, and FullDestruction policies across
// data-driven regions, placed AEdenDestructionRegionVolumes, and per-asset overrides.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "Environment/EdenWorldEncounterSite.h"
#include "EdenDestructionManagerSubsystem.generated.h"

class AEdenDestructionRegionVolume;
class AEdenGroundImpactActor;
class UEdenDestructibleComponent;
class UInstancedStaticMeshComponent;

UCLASS()
class EDENTHREADANDASH_API UEdenDestructionManagerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Pure classifier mapping real EdenRegions.json / DT_MapPOI regions & locations to Destruction + Reset policies (unit-testable). */
	static bool ClassifyEdenWorldLocationPolicy(
		FName RegionKey,
		FName LocationId,
		const FString& LocationKind,
		EEdenDestructionPolicy& OutPolicy,
		EEdenDestructionResetPolicy& OutResetPolicy,
		float& OutResetDelaySec);

	/** Registers a data-driven region (e.g., settlements, ruins, dungeons) without modifying .umap files. */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	void RegisterRegionDef(const FEdenDestructionRegionDef& Def);

	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	void UnregisterRegionDef(FName RegionId);

	void RegisterVolume(AEdenDestructionRegionVolume* Volume);
	void UnregisterVolume(AEdenDestructionRegionVolume* Volume);

	/** Resolves effective destruction policy at a world point, honoring highest-priority region + asset override. */
	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	EEdenDestructionPolicy QueryPolicyAtLocation(
		const FVector& WorldLocation,
		EEdenDestructionPolicyOverride AssetOverride = EEdenDestructionPolicyOverride::InheritFromRegion) const;

	/** Resolves active region ID and reset policy at a world point. */
	void QueryRegionContext(const FVector& WorldLocation, FName& OutRegionId, EEdenDestructionPolicy& OutPolicy, EEdenDestructionResetPolicy& OutResetPolicy, float& OutResetDelaySec) const;

	/**
	 * Universal entry point for magic spells, elemental arrows, and Deer Slashes hitting ANY world actor:
	 * - If actor has UEdenDestructibleComponent, routes directly through policy-checked damage.
	 * - If actor is a regular world StaticMeshActor in a Partial/Full region, auto-classifies material,
	 *   attaches a runtime UEdenDestructibleComponent (with bHideInsteadOfDestroy = true for safe reset),
	 *   and applies environmental damage.
	 * - In Protected / CosmeticOnly regions, emits safe cosmetic feedback only without breaking structures.
	 */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	FEdenEnvDamageResult ApplyMagicOrWeaponImpact(AActor* HitActor, const FEdenEnvDamageEvent& Event);

	/**
	 * Destroys individual foliage / PCG / instanced environment meshes (trees, bushes, rocks, boulders)
	 * within RadiusCm of Origin (per-instance, zero index shift, fully restorable on ResetRegion/ResetOnLeave).
	 * Strictly respects Protected / Partial / Full regional policies and MAX_FRAGMENTS = 60.
	 */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	int32 ApplyRadialInstancedDestruction(const FVector& Origin, float RadiusCm, const FEdenEnvDamageEvent& Event);

	/**
	 * Applies terrain/ground impact (crater, scorch, frost patch, earth fracture) aligned to surface normal.
	 * Respects region policy: Protected/CosmeticOnly get temporary cosmetic marks only; FullDestruction gets 3D crater/deformed rim.
	 */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	AEdenGroundImpactActor* ApplyGroundImpact(
		const FVector& WorldLocation,
		EEdenGroundImpactKind Kind,
		float RadiusCm);

	/** Registers a destroyed component for region/timer/level reset tracking. */
	void TrackDestroyedComponent(UEdenDestructibleComponent* Comp, FName RegionId, EEdenDestructionResetPolicy ResetPolicy, float ResetDelaySec);

	/** Restores all tracked destructibles and removes ground impacts in the specified region. */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	int32 ResetRegion(FName RegionId);

	/** Restores all non-permanent destruction in the world. */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	int32 ResetAllTemporary();

	/** Updates player position for automatic ResetOnLeave region restoration (called on a 1s timer; also callable from tests). */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	void NotifyPlayerLocation(const FVector& PlayerLocation);

	/** Persists and reloads PermanentSave destruction keys to Saved/SaveGames/EdenDestructionState.json. */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	bool SavePermanentDestructionState(const FString& OverrideFilePath = TEXT("")) const;

	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	bool LoadPermanentDestructionState(const FString& OverrideFilePath = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	void MarkActorPermanentlyDestroyed(FName PersistentKey);

	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	bool IsActorPermanentlyDestroyed(FName PersistentKey) const { return PermanentDestroyedKeys.Contains(PersistentKey); }

	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	int32 GetActiveGroundImpactCount() const { return ActiveGroundImpacts.Num(); }

	/** Spawns a terrain-snapped destructible Enemy Camp, Cave, or Dungeon at WorldLocation. */
	UFUNCTION(BlueprintCallable, Category = "Environment|Encounters")
	AEdenWorldEncounterSite* SpawnEncounterSiteAt(FName SiteId, EEdenEncounterSiteKind Kind, const FVector& WorldLocation);

	UFUNCTION(BlueprintPure, Category = "Environment|Encounters")
	int32 GetRegisteredEncounterSiteCount() const { return EncounterSites.Num(); }

	/** Maximum simultaneous ground impacts kept alive (FIFO eviction preserves 60 FPS). */
	static constexpr int32 MAX_GROUND_IMPACTS = 24;

	/** Default policy outside all explicit region definitions (Wilderness = FullDestruction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionPolicy DefaultWildernessPolicy = EEdenDestructionPolicy::FullDestruction;

private:
	void SeedDefaultEdenRegions();
	void SeedWorldEncounterSites(const FVector& PlayerSpawnAnchor);
	void UpdateLazyEncounterSites(const FVector& PlayerLocation);
	void PollPlayerRegionForReset();
	FString ResolvePersistenceFilePath(const FString& OverrideFilePath) const;
	bool IsEligibleForAutoDestruction(AActor* Actor, EEdenDestructionPolicy Policy, EEdenEnvMaterial& OutMaterial, float& OutMaxHp) const;

	TArray<FEdenDestructionRegionDef> RegionDefs;
	TArray<TWeakObjectPtr<AEdenDestructionRegionVolume>> Volumes;
	FName ActivePlayerRegionId = NAME_None;
	EEdenDestructionResetPolicy ActivePlayerResetPolicy = EEdenDestructionResetPolicy::PersistUntilReload;
	FTimerHandle PlayerRegionPollTimer;
	TSet<FName> PermanentDestroyedKeys;

	struct FTrackedDestroyedEntry
	{
		TWeakObjectPtr<UEdenDestructibleComponent> Comp;
		FName RegionId = NAME_None;
		EEdenDestructionResetPolicy ResetPolicy = EEdenDestructionResetPolicy::PersistUntilReload;
	};
	TArray<FTrackedDestroyedEntry> TrackedDestroyed;
	TArray<TWeakObjectPtr<AEdenGroundImpactActor>> ActiveGroundImpacts;

	struct FTrackedDestroyedInstance
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> ISM;
		int32 InstanceIndex = INDEX_NONE;
		FTransform OriginalWorldTransform = FTransform::Identity;
		FName RegionId = NAME_None;
		EEdenDestructionResetPolicy ResetPolicy = EEdenDestructionResetPolicy::PersistUntilReload;
	};
	TArray<FTrackedDestroyedInstance> TrackedInstances;
	TArray<FEdenEncounterSiteDef> EncounterSites;
	TArray<TWeakObjectPtr<AEdenWorldEncounterSite>> SpawnedEncounterSites;
	bool bSeededPlayerNearbySites = false;
};
