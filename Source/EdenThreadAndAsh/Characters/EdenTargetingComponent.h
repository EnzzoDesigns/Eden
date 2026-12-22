// Reusable Universal Targeting Component for Eden: Thread & Ash.
// Supports Hostile Enemies, Friendly Characters, NPCs, Destructible Objects, Environmental Objects,
// and World-Space Locations with explicit Detected -> Selected -> Locked state tracking.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EdenTargetingComponent.generated.h"

UENUM(BlueprintType)
enum class EEdenTargetCategory : uint8
{
	None               UMETA(DisplayName = "None"),
	HostileEnemy       UMETA(DisplayName = "Hostile Enemy"),
	FriendlyCharacter  UMETA(DisplayName = "Friendly Character"),
	NPC                UMETA(DisplayName = "NPC"),
	DestructibleObject UMETA(DisplayName = "Destructible Object"),
	EnvironmentObject  UMETA(DisplayName = "Environment Object"),
	WorldLocation      UMETA(DisplayName = "World Location")
};

UENUM(BlueprintType)
enum class EEdenTargetingState : uint8
{
	None     UMETA(DisplayName = "None"),
	Detected UMETA(DisplayName = "Detected"),
	Selected UMETA(DisplayName = "Selected"),
	Locked   UMETA(DisplayName = "Locked")
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenTargetInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	EEdenTargetCategory Category = EEdenTargetCategory::None;

	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	EEdenTargetingState State = EEdenTargetingState::None;

	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	TWeakObjectPtr<AActor> Actor;

	/** Raw world location of the target (actor center or surface impact point). */
	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	FVector TargetLocation = FVector::ZeroVector;

	/** Collision-safe standing destination in front of the target or on terrain. */
	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	FVector SafeDestination = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	FVector SurfaceNormal = FVector::UpVector;

	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	float DistanceCm = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Targeting")
	bool bHasLineOfSight = true;

	bool IsValid() const { return Category != EEdenTargetCategory::None && State != EEdenTargetingState::None; }
	bool IsHostileEnemy() const { return Category == EEdenTargetCategory::HostileEnemy && Actor.IsValid(); }
};

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEdenTargetingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEdenTargetingComponent();

	/** Maximum range (cm) for detecting hostile enemies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting", meta = (ClampMin = "500.0"))
	float MaxEnemyRangeCm = 6500.0f;

	/** Maximum range (cm) for Free Blitz world-space / environmental traversal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting", meta = (ClampMin = "400.0"))
	float FreeBlitzMaxRangeCm = 2400.0f;

	/** Aim-assist cone half-angle (degrees) around the camera reticle for hostile enemy selection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting", meta = (ClampMin = "4.0", ClampMax = "45.0"))
	float AimAssistConeHalfAngleDeg = 20.0f;

	/** Tight direct-crosshair half-angle (degrees) prioritized first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting", meta = (ClampMin = "2.0", ClampMax = "20.0"))
	float DirectCrosshairHalfAngleDeg = 7.5f;

	/** Rejects targets obstructed behind solid walls/obstacles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting")
	bool bRequireLineOfSight = true;

	/** Safe stand-off distance (cm) in front of a hostile enemy for Combat Blitz finisher. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting", meta = (ClampMin = "50.0"))
	float CombatStandOffCm = 95.0f;

	/** Safe stand-off distance (cm) in front of a tree/rock/building/NPC for Free Blitz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting", meta = (ClampMin = "40.0"))
	float EnvironmentStandOffCm = 75.0f;

	/** Classifies any actor into its universal target category (and returns None if dead/hidden/invalid). */
	static EEdenTargetCategory ClassifyActorCategory(const AActor* Candidate, const AActor* OwnerActor);

	/** Checks whether a Boss or BP_EdenEnemy actor is currently dead via reflection/health. */
	static bool IsActorDead(const AActor* Candidate);

	/** Runs camera-based detection and selection, populating DetectedTargets and SelectedTarget. */
	UFUNCTION(BlueprintCallable, Category = "Targeting")
	FEdenTargetInfo UpdateTargeting(const FVector& AimOrigin, const FVector& AimDir);

	/** Commits SelectedTarget into Locked state for an active ability (Combat or Free Blitz). */
	UFUNCTION(BlueprintCallable, Category = "Targeting")
	bool LockSelectedTarget();

	/** Refreshes LockedTarget's live position & safe destination; returns false if a locked actor was lost/killed. */
	UFUNCTION(BlueprintCallable, Category = "Targeting")
	bool RefreshLockedTarget();

	/** Releases the current target lock. */
	UFUNCTION(BlueprintCallable, Category = "Targeting")
	void UnlockTarget();

	UFUNCTION(BlueprintPure, Category = "Targeting")
	const FEdenTargetInfo& GetSelectedTarget() const { return SelectedTarget; }

	UFUNCTION(BlueprintPure, Category = "Targeting")
	const FEdenTargetInfo& GetLockedTarget() const { return LockedTarget; }

	UFUNCTION(BlueprintPure, Category = "Targeting")
	const TArray<FEdenTargetInfo>& GetDetectedTargets() const { return DetectedTargets; }

	UFUNCTION(BlueprintPure, Category = "Targeting")
	bool HasLockedTarget() const { return LockedTarget.State == EEdenTargetingState::Locked && LockedTarget.IsValid(); }

	/** Computes a collision-safe ground-snapped destination in front of a surface/actor. */
	FVector ComputeSafeDestination(const FVector& RawPoint, const FVector& SurfaceNormal, float StandOffCm, const AActor* IgnoreActor = nullptr) const;

private:
	bool CheckLineOfSight(const FVector& From, const FVector& To, const AActor* TargetActor) const;

	UPROPERTY(Transient)
	TArray<FEdenTargetInfo> DetectedTargets;

	UPROPERTY(Transient)
	FEdenTargetInfo SelectedTarget;

	UPROPERTY(Transient)
	FEdenTargetInfo LockedTarget;
};
