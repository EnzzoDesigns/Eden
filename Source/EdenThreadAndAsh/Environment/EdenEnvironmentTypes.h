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
	Foliage,
	Glass,
	Fabric
};

UENUM(BlueprintType)
enum class EEdenDestructionPolicy : uint8
{
	Protected,
	CosmeticOnly,
	PartialDestruction,
	FullDestruction
};

UENUM(BlueprintType)
enum class EEdenDestructionPolicyOverride : uint8
{
	InheritFromRegion,
	ForceProtected,
	ForceCosmeticOnly,
	ForcePartialDestruction,
	ForceFullDestruction
};

UENUM(BlueprintType)
enum class EEdenDestructionResetPolicy : uint8
{
	ResetOnLeave,
	ResetAfterTimer,
	PersistUntilReload,
	PermanentSave,
	QuestControlled
};

UENUM(BlueprintType)
enum class EEdenGroundImpactKind : uint8
{
	ExplosionCrater,
	FireScorch,
	FrostPatch,
	EarthFracture,
	LightningBurn
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenDestructionRegionDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	FName RegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	FVector Center = FVector::ZeroVector;

	/** If > 0, treated as a sphere radius (cm); otherwise BoxExtent is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	float RadiusCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	FVector BoxExtent = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionPolicy Policy = EEdenDestructionPolicy::Protected;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionResetPolicy ResetPolicy = EEdenDestructionResetPolicy::PersistUntilReload;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	float ResetDelaySec = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	int32 Priority = 10;

	bool ContainsPoint(const FVector& Point) const
	{
		if (RadiusCm > 0.0f)
		{
			return FVector::DistSquared(Center, Point) <= (RadiusCm * RadiusCm);
		}
		const FVector Delta = (Point - Center).GetAbs();
		return Delta.X <= BoxExtent.X && Delta.Y <= BoxExtent.Y && Delta.Z <= BoxExtent.Z;
	}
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
	static bool IsFragileShatter(EEdenEnvMaterial Material);
	static FLinearColor DefaultTintForMaterial(EEdenEnvMaterial Material);
	static EEdenEnvMaterial ClassifyMaterialFromName(const FString& AssetOrMaterialName);
	static EEdenDestructionPolicy ResolveEffectivePolicy(EEdenDestructionPolicy RegionPolicy, EEdenDestructionPolicyOverride Override);
};
