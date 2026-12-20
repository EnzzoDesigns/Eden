// Shared environmental damage channels, material categories, and pure resistance/reaction rules
// used by Owl magic spells, Deer elemental weapons, and Deer Slash abilities.
#pragma once

#include "CoreMinimal.h"
#include "EdenEnvironmentTypes.generated.h"

UENUM(BlueprintType)
enum class EEdenEnvMaterial : uint8
{
	Wood,
	Stone,
	Metal,
	Ice,
	Earth,
	Foliage
};

UENUM(BlueprintType)
enum class EEdenDamageChannel : uint8
{
	Physical,
	Fire,
	Frost,
	Lightning,
	Light,
	Earth,
	Wind,
	Explosion,
	Gravity,
	SpatialCut
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenEnvDamageEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment")
	EEdenDamageChannel Channel = EEdenDamageChannel::Physical;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment")
	float RawAmount = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment")
	FVector Origin = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment")
	FVector Direction = FVector::ForwardVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment")
	float ImpulseCm = 0.0f;

	/** True for Arc Slash / Spatial Cleave / Dimensional Slash cutting attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment")
	bool bCanSlice = false;

	/** 1 = Arc Slash, 2 = Spatial Cleave, 3 = Dimensional Slash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment")
	int32 CutTier = 0;

	UPROPERTY(Transient)
	TWeakObjectPtr<AController> InstigatorController;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> DamageCauser;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenEnvDamageResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	float EffectiveDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	float RemainingHp = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	bool bDestroyed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	bool bIgnited = false;

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	bool bFrozen = false;

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	bool bMelted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	bool bConductedElectricity = false;

	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	bool bWindDisplaced = false;
};

/** Pure material resistance & interaction rules (no world dependency, unit-testable). */
struct EDENTHREADANDASH_API FEdenEnvMaterialRules
{
	/** Material resistance multiplier for a given damage channel and frozen state. */
	static float ResistanceMultiplier(EEdenEnvMaterial Material, EEdenDamageChannel Channel, bool bIsFrozen);

	/** Minimum CutTier required to slice this material (1=Arc, 2=SpatialCleave, 3=DimensionalSlash). */
	static int32 RequiredCutTier(EEdenEnvMaterial Material);

	static bool CanIgnite(EEdenEnvMaterial Material);
	static bool ConductsElectricity(EEdenEnvMaterial Material);
	static bool ReactsToWind(EEdenEnvMaterial Material);
	static FLinearColor DefaultTintForMaterial(EEdenEnvMaterial Material);
};
