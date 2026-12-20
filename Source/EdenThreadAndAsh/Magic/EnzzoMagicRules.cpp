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
