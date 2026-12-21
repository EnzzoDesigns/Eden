// Pure spell rules and tuning constants ported verbatim from Enzzo Magic Lab
// (src/game/config.ts, src/game/spellRules.ts, and Phase 4 extended spells). No world or actor dependency.
#pragma once

#include "CoreMinimal.h"
#include "EnzzoMagicRules.generated.h"

UENUM(BlueprintType)
enum class EEnzzoMagicLabSpell : uint8
{
	Firebolt     = 0 UMETA(DisplayName = "Firebolt"),
	Gravity      = 1 UMETA(DisplayName = "Gravity"),
	ChargedBlast = 2 UMETA(DisplayName = "Charged Blast"),
	Singularity  = 3 UMETA(DisplayName = "Singularity"),
	Wind         = 4 UMETA(DisplayName = "Wind"),
	Frost        = 5 UMETA(DisplayName = "Frost"),
	Explosion    = 6 UMETA(DisplayName = "Explosion"),
	Count        = 7 UMETA(Hidden)
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoBlastParams
{
	GENERATED_BODY()

	/** Projectile speed in meters/second (Magic Lab native unit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab")
	float SpeedMps = 20.0f;

	/** Explosion radius in meters (Magic Lab native unit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab")
	float RadiusM = 3.2f;

	/** Radial impulse magnitude (Magic Lab native scale). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab")
	float Impulse = 22.0f;

	/** Base direct-hit damage (splash is 50%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab")
	float Damage = 1.5f;

	/** Projectile sphere radius in meters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab")
	float SizeM = 0.35f;

	FORCEINLINE float SpeedCmPerSec() const { return SpeedMps * 100.0f; }
	FORCEINLINE float RadiusCm() const { return RadiusM * 100.0f; }
	FORCEINLINE float SizeCm() const { return SizeM * 100.0f; }
};

UENUM(BlueprintType)
enum class EEdenGravityResistanceTier : uint8
{
	VeryLow       UMETA(DisplayName = "Very Low (Small Creature)"),
	Low           UMETA(DisplayName = "Low (Weak Enemy)"),
	Medium        UMETA(DisplayName = "Medium (Standard Enemy)"),
	High          UMETA(DisplayName = "High (Elite Enemy)"),
	VeryHigh      UMETA(DisplayName = "Very High (Mini-Boss)"),
	ExtremelyHigh UMETA(DisplayName = "Extremely High (Boss)")
};

UENUM(BlueprintType)
enum class EEdenGravityStruggleState : uint8
{
	None,
	Resisting,
	Bracing,
	LosingGround,
	Overwhelmed
};

/** Data-driven gravitational resistance profile combining mass, strength, tier, supernatural resistance & boss status. */
USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenGravityResistanceProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity")
	EEdenGravityResistanceTier Tier = EEdenGravityResistanceTier::Medium;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity", meta = (ClampMin = "0.1"))
	float PhysicalMass = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity", meta = (ClampMin = "0.1"))
	float CharacterStrength = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity", meta = (ClampMin = "0.0"))
	float SupernaturalResistance = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity", meta = (ClampMin = "0.0"))
	float DefensiveAbilityBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity")
	bool bIsBoss = false;

	static FEdenGravityResistanceProfile MakeForTier(EEdenGravityResistanceTier InTier);
	float ComputeTotalResistance() const;
};

/** Five data-driven upgrade attributes for Singularity progression (Levels 1..5). */
USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenSingularityUpgradeState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity|Upgrades", meta = (ClampMin = "1", ClampMax = "5"))
	int32 GravitationalStrengthLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity|Upgrades", meta = (ClampMin = "1", ClampMax = "5"))
	int32 GravitationalRadiusLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity|Upgrades", meta = (ClampMin = "1", ClampMax = "5"))
	int32 ConsumptionSpeedLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity|Upgrades", meta = (ClampMin = "1", ClampMax = "5"))
	int32 GravityDurationLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity|Upgrades", meta = (ClampMin = "1", ClampMax = "5"))
	int32 EventHorizonStrengthLevel = 1;

	void SetAllLevels(int32 Level)
	{
		const int32 L = FMath::Clamp(Level, 1, 5);
		GravitationalStrengthLevel = L;
		GravitationalRadiusLevel = L;
		ConsumptionSpeedLevel = L;
		GravityDurationLevel = L;
		EventHorizonStrengthLevel = L;
	}
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenSingularityMetrics
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) float PullPower = 1.0f;
	UPROPERTY(BlueprintReadOnly) float RadiusCm = 1250.0f;
	UPROPERTY(BlueprintReadOnly) float ConsumptionSpeedMult = 1.0f;
	UPROPERTY(BlueprintReadOnly) float DurationSec = 7.0f;
	UPROPERTY(BlueprintReadOnly) float EventHorizonPower = 1.0f;
	UPROPERTY(BlueprintReadOnly) float VisualScaleMult = 1.0f;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenGravityPullOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EEdenGravityStruggleState StruggleState = EEdenGravityStruggleState::None;
	UPROPERTY(BlueprintReadOnly) float OverpowerRatio = 0.0f;
	UPROPERTY(BlueprintReadOnly) float MovementSpeedScale = 1.0f;
	UPROPERTY(BlueprintReadOnly) float PullVelocityCmPerSec = 0.0f;
	UPROPERTY(BlueprintReadOnly) float StruggleIntensity = 0.0f;
	UPROPERTY(BlueprintReadOnly) bool bCanConsumeAtHorizon = false;
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoDamageResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab")
	float RemainingHp = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab")
	bool bBroken = false;
};

/**
 * Tunable constants matching Enzzo Magic Lab (src/game/config.ts) + Phase 4 extended spells.
 * Native values are stored in meters/seconds; use MetersToCm for UE5 world space.
 */
struct EDENTHREADANDASH_API FEnzzoMagicLabConfig
{
	static constexpr float MetersToCm = 100.0f;
	static constexpr int32 NumSpells = 7;

	// Cooldowns (seconds)
	static constexpr float FireboltCooldown = 0.3f;
	static constexpr float GravityCooldown = 0.4f;
	static constexpr float ChargedBlastCooldown = 1.4f;
	static constexpr float SingularityCooldown = 5.0f;
	static constexpr float WindCooldown = 0.5f;
	static constexpr float FrostCooldown = 0.25f;
	static constexpr float ExplosionCooldown = 4.0f;

	// Firebolt (m, s)
	static constexpr float FireboltSpeedMps = 40.0f;
	static constexpr float FireboltRadiusM = 2.6f;
	static constexpr float FireboltImpulse = 9.0f;
	static constexpr float FireboltDamage = 1.0f;
	static constexpr float FireboltSizeM = 0.22f;
	static constexpr float FireboltLifeSec = 2.2f;

	// Charged Blast (m, s)
	static constexpr float BlastChargeTimeSec = 1.4f;
	static constexpr float BlastLifeSec = 4.0f;

	static constexpr float BlastMinSpeedMps = 20.0f;
	static constexpr float BlastMinRadiusM = 3.2f;
	static constexpr float BlastMinImpulse = 22.0f;
	static constexpr float BlastMinDamage = 1.5f;
	static constexpr float BlastMinSizeM = 0.35f;

	static constexpr float BlastMaxSpeedMps = 15.0f;
	static constexpr float BlastMaxRadiusM = 6.5f;
	static constexpr float BlastMaxImpulse = 70.0f;
	static constexpr float BlastMaxDamage = 5.0f;
	static constexpr float BlastMaxSizeM = 0.8f;

	// Gravity / Telekinesis (m, s)
	static constexpr float GravityRangeM = 16.0f;
	static constexpr float GravityAimAssistM = 0.5f;
	static constexpr float GravityHoldMinM = 3.5f;
	static constexpr float GravityHoldMaxM = 8.0f;
	static constexpr float GravityPullGain = 9.0f;
	static constexpr float GravityMaxSpeedMps = 22.0f;
	static constexpr float GravityThrowSpeedMps = 24.0f;
	static constexpr float GravityThrowUpwardBiasMps = 1.5f;
	static constexpr float GravityBreakRangeMultiplier = 1.6f;
	static constexpr float GravityAngularDampingRate = 4.0f;

	// Phase 4: Singularity (m, s)
	static constexpr float SingularityCastRangeM = 30.0f;
	static constexpr float SingularityRadiusM = 8.0f;
	static constexpr float SingularityPullForce = 950000.0f;
	static constexpr float SingularityFlingSpeedMps = 22.0f;
	static constexpr float SingularityMaxDurationSec = 6.0f;
	static constexpr float SingularityPullIntervalSec = 0.08f;

	// Phase 4: Wind (m, s)
	static constexpr float WindRangeM = 16.0f;
	static constexpr float WindHalfWidthM = 4.5f;
	static constexpr float WindImpulse = 38.0f;
	static constexpr float WindEnemyLaunchMps = 11.0f;

	// Phase 4: Frost (m, s)
	static constexpr float FrostRangeM = 17.0f;
	static constexpr float FrostConeHalfAngleDeg = 18.0f;
	static constexpr float FrostTickIntervalSec = 0.12f;
	static constexpr float FrostChillPerTick = 0.22f;
	static constexpr float FrostFreezeThreshold = 1.0f;
	static constexpr float FrostFreezeDurationSec = 3.5f;
	static constexpr float FrostSlowScale = 0.45f;

	// Phase 4: Explosion (m, s)
	static constexpr float ExplosionCastRangeM = 34.0f;
	static constexpr float ExplosionChargeTimeSec = 2.2f;
	static constexpr float ExplosionRadiusM = 9.5f;
	static constexpr float ExplosionImpulse = 95.0f;
	static constexpr float ExplosionDamage = 8.0f;
	static constexpr float ExplosionPawnDamageScale = 22.0f;

	// Aiming & effects
	static constexpr float AimRangeM = 70.0f;
	static constexpr float ShockwaveDurationSec = 0.35f;
	static constexpr int32 TetherPoints = 12;

	// Destructible props
	static constexpr float CrateHp = 1.5f;
	static constexpr float PillarHp = 4.0f;
	static constexpr int32 MaxFragments = 60;

	static FEnzzoBlastParams FireboltParams();
	static FEnzzoBlastParams BlastMinParams();
	static FEnzzoBlastParams BlastMaxParams();
	static FEnzzoBlastParams ExplosionParams();
	static float CooldownForSpell(EEnzzoMagicLabSpell Spell);
};

/** Pure spell math functions matching src/game/spellRules.ts + Phase 4 extensions. */
struct EDENTHREADANDASH_API FEnzzoMagicRules
{
	static float Clamp01(float Value);

	/** Charge level 0..1 after holding Charged Blast for HeldSeconds. */
	static float ChargeLevel(float HeldSeconds);

	/** Charge level 0..1 for Explosion (2.2s full charge). */
	static float ExplosionChargeLevel(float HeldSeconds);

	/** Projectile parameters of a charged blast released at Charge (0..1). */
	static FEnzzoBlastParams ComputeBlastParams(float Charge);

	/** Strength of an explosion at Distance from its centre: 1 at centre, 0.3 at edge, 0 outside. */
	static float BlastFalloff(float Distance, float Radius);

	/** Distance-based force falloff for Wind gust: 1 at origin, 0.2 at max range, 0 beyond. */
	static float WindFalloff(float Distance, float Range);

	/** Advances progressive Frost chill [0..1]; returns true if freeze threshold is reached. */
	static bool AdvanceFrostChill(float& InOutChill, float DeltaChill, float Threshold = FEnzzoMagicLabConfig::FrostFreezeThreshold);

	/** Remaining health after a hit and whether the object breaks (broken when <= 0.001). */
	static FEnzzoDamageResult ApplyPropDamage(float CurrentHp, float Damage);

	/** Fraction of a cooldown still to wait, 0 when ready, 1 at full cooldown. */
	static float CooldownFraction(float RemainingSeconds, float TotalSeconds);

	/** Computes live Singularity radius, pull power, consumption speed, duration & horizon strength from 5 upgrades. */
	static FEdenSingularityMetrics ComputeSingularityMetrics(const FEdenSingularityUpgradeState& Upgrades);

	/** Evaluates how strongly a Singularity affects a character with a given ResistanceProfile & distance Falloff. */
	static FEdenGravityPullOutcome EvaluateGravitationalPull(
		const FEdenSingularityMetrics& Metrics,
		const FEdenGravityResistanceProfile& Resistance,
		float Falloff,
		float SustainedExposureSec = 0.0f);
};
