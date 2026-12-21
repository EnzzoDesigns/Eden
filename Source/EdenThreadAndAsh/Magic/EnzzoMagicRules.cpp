#include "Magic/EnzzoMagicRules.h"

FEnzzoBlastParams FEnzzoMagicLabConfig::FireboltParams()
{
	FEnzzoBlastParams P;
	P.SpeedMps = FireboltSpeedMps;
	P.RadiusM = FireboltRadiusM;
	P.Impulse = FireboltImpulse;
	P.Damage = FireboltDamage;
	P.SizeM = FireboltSizeM;
	return P;
}

FEnzzoBlastParams FEnzzoMagicLabConfig::BlastMinParams()
{
	FEnzzoBlastParams P;
	P.SpeedMps = BlastMinSpeedMps;
	P.RadiusM = BlastMinRadiusM;
	P.Impulse = BlastMinImpulse;
	P.Damage = BlastMinDamage;
	P.SizeM = BlastMinSizeM;
	return P;
}

FEnzzoBlastParams FEnzzoMagicLabConfig::BlastMaxParams()
{
	FEnzzoBlastParams P;
	P.SpeedMps = BlastMaxSpeedMps;
	P.RadiusM = BlastMaxRadiusM;
	P.Impulse = BlastMaxImpulse;
	P.Damage = BlastMaxDamage;
	P.SizeM = BlastMaxSizeM;
	return P;
}

FEnzzoBlastParams FEnzzoMagicLabConfig::ExplosionParams()
{
	FEnzzoBlastParams P;
	P.SpeedMps = 0.0f;
	P.RadiusM = ExplosionRadiusM;
	P.Impulse = ExplosionImpulse;
	P.Damage = ExplosionDamage;
	P.SizeM = 1.0f;
	return P;
}

float FEnzzoMagicLabConfig::CooldownForSpell(EEnzzoMagicLabSpell Spell)
{
	switch (Spell)
	{
	case EEnzzoMagicLabSpell::Firebolt:     return FireboltCooldown;
	case EEnzzoMagicLabSpell::Gravity:      return GravityCooldown;
	case EEnzzoMagicLabSpell::ChargedBlast: return ChargedBlastCooldown;
	case EEnzzoMagicLabSpell::Singularity:  return SingularityCooldown;
	case EEnzzoMagicLabSpell::Wind:         return WindCooldown;
	case EEnzzoMagicLabSpell::Frost:        return FrostCooldown;
	case EEnzzoMagicLabSpell::Explosion:    return ExplosionCooldown;
	default:                                return 0.0f;
	}
}

float FEnzzoMagicRules::Clamp01(float Value)
{
	return Value < 0.0f ? 0.0f : (Value > 1.0f ? 1.0f : Value);
}

float FEnzzoMagicRules::ChargeLevel(float HeldSeconds)
{
	return Clamp01(HeldSeconds / FEnzzoMagicLabConfig::BlastChargeTimeSec);
}

float FEnzzoMagicRules::ExplosionChargeLevel(float HeldSeconds)
{
	return Clamp01(HeldSeconds / FEnzzoMagicLabConfig::ExplosionChargeTimeSec);
}

FEnzzoBlastParams FEnzzoMagicRules::ComputeBlastParams(float Charge)
{
	const float T = Clamp01(Charge);
	const FEnzzoBlastParams Min = FEnzzoMagicLabConfig::BlastMinParams();
	const FEnzzoBlastParams Max = FEnzzoMagicLabConfig::BlastMaxParams();

	FEnzzoBlastParams Out;
	Out.SpeedMps = FMath::Lerp(Min.SpeedMps, Max.SpeedMps, T);
	Out.RadiusM  = FMath::Lerp(Min.RadiusM,  Max.RadiusM,  T);
	Out.Impulse  = FMath::Lerp(Min.Impulse,  Max.Impulse,  T);
	Out.Damage   = FMath::Lerp(Min.Damage,   Max.Damage,   T);
	Out.SizeM    = FMath::Lerp(Min.SizeM,    Max.SizeM,    T);
	return Out;
}

float FEnzzoMagicRules::BlastFalloff(float Distance, float Radius)
{
	if (Radius <= 0.0f || Distance >= Radius)
	{
		return 0.0f;
	}
	return 1.0f - 0.7f * (FMath::Max(0.0f, Distance) / Radius);
}

float FEnzzoMagicRules::WindFalloff(float Distance, float Range)
{
	if (Range <= 0.0f || Distance >= Range)
	{
		return 0.0f;
	}
	return 1.0f - 0.8f * (FMath::Max(0.0f, Distance) / Range);
}

bool FEnzzoMagicRules::AdvanceFrostChill(float& InOutChill, float DeltaChill, float Threshold)
{
	InOutChill = Clamp01(InOutChill + FMath::Max(0.0f, DeltaChill));
	return InOutChill >= Threshold;
}

FEnzzoDamageResult FEnzzoMagicRules::ApplyPropDamage(float CurrentHp, float Damage)
{
	FEnzzoDamageResult Res;
	Res.RemainingHp = FMath::Max(0.0f, CurrentHp - FMath::Max(0.0f, Damage));
	Res.bBroken = Res.RemainingHp <= 0.001f;
	return Res;
}

float FEnzzoMagicRules::CooldownFraction(float RemainingSeconds, float TotalSeconds)
{
	if (TotalSeconds <= 0.0f)
	{
		return 0.0f;
	}
	return Clamp01(RemainingSeconds / TotalSeconds);
}

FEdenGravityResistanceProfile FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier InTier)
{
	FEdenGravityResistanceProfile P;
	P.Tier = InTier;
	switch (InTier)
	{
	case EEdenGravityResistanceTier::VeryLow:
		P.PhysicalMass = 0.40f; P.CharacterStrength = 0.35f; P.SupernaturalResistance = 0.00f; P.DefensiveAbilityBonus = 0.00f; P.bIsBoss = false;
		break;
	case EEdenGravityResistanceTier::Low:
		P.PhysicalMass = 0.70f; P.CharacterStrength = 0.65f; P.SupernaturalResistance = 0.05f; P.DefensiveAbilityBonus = 0.00f; P.bIsBoss = false;
		break;
	case EEdenGravityResistanceTier::Medium:
		P.PhysicalMass = 1.00f; P.CharacterStrength = 1.00f; P.SupernaturalResistance = 0.12f; P.DefensiveAbilityBonus = 0.05f; P.bIsBoss = false;
		break;
	case EEdenGravityResistanceTier::High:
		P.PhysicalMass = 1.45f; P.CharacterStrength = 1.50f; P.SupernaturalResistance = 0.30f; P.DefensiveAbilityBonus = 0.20f; P.bIsBoss = false;
		break;
	case EEdenGravityResistanceTier::VeryHigh:
		P.PhysicalMass = 1.95f; P.CharacterStrength = 2.05f; P.SupernaturalResistance = 0.55f; P.DefensiveAbilityBonus = 0.35f; P.bIsBoss = false;
		break;
	case EEdenGravityResistanceTier::ExtremelyHigh:
		P.PhysicalMass = 2.50f; P.CharacterStrength = 2.65f; P.SupernaturalResistance = 0.85f; P.DefensiveAbilityBonus = 0.50f; P.bIsBoss = true;
		break;
	}
	return P;
}

float FEdenGravityResistanceProfile::ComputeTotalResistance() const
{
	const float Base = PhysicalMass * 0.32f
		+ CharacterStrength * 0.34f
		+ SupernaturalResistance * 0.40f
		+ DefensiveAbilityBonus * 0.35f
		+ (bIsBoss ? 0.25f : 0.0f);
	return FMath::Max(0.15f, Base);
}

FEdenSingularityMetrics FEnzzoMagicRules::ComputeSingularityMetrics(const FEdenSingularityUpgradeState& Upgrades)
{
	const float StrT = static_cast<float>(FMath::Clamp(Upgrades.GravitationalStrengthLevel, 1, 5) - 1) / 4.0f;
	const float RadT = static_cast<float>(FMath::Clamp(Upgrades.GravitationalRadiusLevel, 1, 5) - 1) / 4.0f;
	const float SpdT = static_cast<float>(FMath::Clamp(Upgrades.ConsumptionSpeedLevel, 1, 5) - 1) / 4.0f;
	const float DurT = static_cast<float>(FMath::Clamp(Upgrades.GravityDurationLevel, 1, 5) - 1) / 4.0f;
	const float HorT = static_cast<float>(FMath::Clamp(Upgrades.EventHorizonStrengthLevel, 1, 5) - 1) / 4.0f;

	FEdenSingularityMetrics M;
	M.PullPower            = FMath::Lerp(1.00f, 2.55f, StrT);
	M.RadiusCm             = FMath::Lerp(1250.0f, 2450.0f, RadT);
	M.ConsumptionSpeedMult = FMath::Lerp(1.00f, 2.35f, SpdT);
	M.DurationSec          = FMath::Lerp(7.0f, 15.0f, DurT);
	M.EventHorizonPower    = FMath::Lerp(1.00f, 2.65f, HorT);
	M.VisualScaleMult      = M.RadiusCm / 1250.0f;
	return M;
}

FEdenGravityPullOutcome FEnzzoMagicRules::EvaluateGravitationalPull(
	const FEdenSingularityMetrics& Metrics,
	const FEdenGravityResistanceProfile& Resistance,
	float Falloff,
	float SustainedExposureSec)
{
	FEdenGravityPullOutcome Out;
	const float ClampedFalloff = Clamp01(Falloff);
	if (ClampedFalloff <= 0.01f)
	{
		return Out;
	}

	const float TotalRes = Resistance.ComputeTotalResistance();
	const float FatigueBonus = 1.0f + FMath::Clamp(SustainedExposureSec * 0.055f, 0.0f, 0.22f);
	const float EffectiveForce = Metrics.PullPower * FMath::Lerp(0.55f, 1.15f, ClampedFalloff) * FatigueBonus;
	const float Ratio = EffectiveForce / TotalRes;
	Out.OverpowerRatio = Ratio;

	if (Ratio < 0.68f)
	{
		Out.StruggleState = EEdenGravityStruggleState::Resisting;
		Out.MovementSpeedScale = FMath::Lerp(0.85f, 0.62f, Clamp01(Ratio / 0.68f));
		Out.PullVelocityCmPerSec = 90.0f * Ratio * ClampedFalloff;
		Out.StruggleIntensity = FMath::Lerp(0.25f, 0.55f, Clamp01(Ratio / 0.68f));
	}
	else if (Ratio < 0.96f)
	{
		Out.StruggleState = EEdenGravityStruggleState::Bracing;
		const float SubT = (Ratio - 0.68f) / 0.28f;
		Out.MovementSpeedScale = FMath::Lerp(0.62f, 0.34f, SubT);
		Out.PullVelocityCmPerSec = FMath::Lerp(175.0f, 340.0f, SubT) * ClampedFalloff * Metrics.ConsumptionSpeedMult;
		Out.StruggleIntensity = FMath::Lerp(0.55f, 0.85f, SubT);
	}
	else if (Ratio < 1.25f)
	{
		Out.StruggleState = EEdenGravityStruggleState::LosingGround;
		const float SubT = (Ratio - 0.96f) / 0.29f;
		Out.MovementSpeedScale = FMath::Lerp(0.34f, 0.14f, SubT);
		Out.PullVelocityCmPerSec = FMath::Lerp(380.0f, 680.0f, SubT) * ClampedFalloff * Metrics.ConsumptionSpeedMult;
		Out.StruggleIntensity = FMath::Lerp(0.82f, 1.0f, SubT);
	}
	else
	{
		Out.StruggleState = EEdenGravityStruggleState::Overwhelmed;
		Out.MovementSpeedScale = 0.08f;
		Out.PullVelocityCmPerSec = FMath::Clamp(720.0f * FMath::Min(Ratio, 2.2f) * ClampedFalloff * Metrics.ConsumptionSpeedMult, 620.0f, 1650.0f);
		Out.StruggleIntensity = 1.0f;
	}

	const float HorizonRatio = (Metrics.EventHorizonPower * FatigueBonus) / TotalRes;
	Out.bCanConsumeAtHorizon = (HorizonRatio >= 0.92f);

	return Out;
}
