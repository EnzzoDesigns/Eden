#include "Environment/EdenEnvironmentTypes.h"

float FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial Material, EEdenDamageChannel Channel, bool bIsFrozen)
{
	// Frozen targets become brittle and shatter faster against heavy impact/cutting attacks.
	const float BrittleBonus = (bIsFrozen && (Channel == EEdenDamageChannel::Physical || Channel == EEdenDamageChannel::Earth || Channel == EEdenDamageChannel::Explosion || Channel == EEdenDamageChannel::SpatialCut))
		? 2.0f
		: 1.0f;

	float Mult = 1.0f;
	switch (Material)
	{
	case EEdenEnvMaterial::Wood:
		switch (Channel)
		{
		case EEdenDamageChannel::Fire:       Mult = 1.6f; break;
		case EEdenDamageChannel::Explosion:  Mult = 1.5f; break;
		case EEdenDamageChannel::SpatialCut: Mult = 1.8f; break;
		case EEdenDamageChannel::Frost:      Mult = 0.2f; break;
		case EEdenDamageChannel::Wind:       Mult = 0.25f; break;
		default:                             Mult = 1.0f; break;
		}
		break;

	case EEdenEnvMaterial::Stone:
		switch (Channel)
		{
		case EEdenDamageChannel::Explosion:  Mult = 1.6f; break;
		case EEdenDamageChannel::Earth:      Mult = 1.5f; break;
		case EEdenDamageChannel::SpatialCut: Mult = 1.8f; break;
		case EEdenDamageChannel::Physical:   Mult = 0.5f; break;
		case EEdenDamageChannel::Gravity:    Mult = 0.7f; break;
		case EEdenDamageChannel::Fire:
		case EEdenDamageChannel::Wind:
		case EEdenDamageChannel::Light:      Mult = 0.15f; break;
		default:                             Mult = 0.4f; break;
		}
		break;

	case EEdenEnvMaterial::Metal:
		switch (Channel)
		{
		case EEdenDamageChannel::Lightning:  Mult = 1.4f; break;
		case EEdenDamageChannel::SpatialCut: Mult = 1.5f; break;
		case EEdenDamageChannel::Explosion:  Mult = 1.2f; break;
		case EEdenDamageChannel::Earth:      Mult = 0.85f; break;
		default:                             Mult = 0.25f; break;
		}
		break;

	case EEdenEnvMaterial::Ice:
		switch (Channel)
		{
		case EEdenDamageChannel::Fire:       Mult = 2.5f; break;
		case EEdenDamageChannel::Physical:
		case EEdenDamageChannel::Earth:
		case EEdenDamageChannel::Explosion:
		case EEdenDamageChannel::SpatialCut: Mult = 1.8f; break;
		case EEdenDamageChannel::Frost:      Mult = 0.0f; break;
		default:                             Mult = 0.6f; break;
		}
		break;

	case EEdenEnvMaterial::Earth:
		switch (Channel)
		{
		case EEdenDamageChannel::Earth:      Mult = 1.75f; break;
		case EEdenDamageChannel::Explosion:  Mult = 1.5f; break;
		case EEdenDamageChannel::SpatialCut: Mult = 1.4f; break;
		case EEdenDamageChannel::Gravity:    Mult = 0.9f; break;
		case EEdenDamageChannel::Fire:
		case EEdenDamageChannel::Lightning:
		case EEdenDamageChannel::Wind:       Mult = 0.2f; break;
		default:                             Mult = 0.65f; break;
		}
		break;

	case EEdenEnvMaterial::Foliage:
		switch (Channel)
		{
		case EEdenDamageChannel::Fire:       Mult = 2.2f; break;
		case EEdenDamageChannel::SpatialCut: Mult = 2.5f; break;
		case EEdenDamageChannel::Wind:       Mult = 0.6f; break;
		case EEdenDamageChannel::Explosion:  Mult = 1.8f; break;
		case EEdenDamageChannel::Physical:   Mult = 1.2f; break;
		default:                             Mult = 0.5f; break;
		}
		break;
	}

	return Mult * BrittleBonus;
}

int32 FEdenEnvMaterialRules::RequiredCutTier(EEdenEnvMaterial Material)
{
	switch (Material)
	{
	case EEdenEnvMaterial::Foliage:
	case EEdenEnvMaterial::Wood:
	case EEdenEnvMaterial::Ice:
		return 1; // Arc Slash+
	case EEdenEnvMaterial::Stone:
	case EEdenEnvMaterial::Earth:
		return 2; // Spatial Cleave+
	case EEdenEnvMaterial::Metal:
		return 3; // Dimensional Slash
	default:
		return 2;
	}
}

bool FEdenEnvMaterialRules::CanIgnite(EEdenEnvMaterial Material)
{
	return Material == EEdenEnvMaterial::Wood || Material == EEdenEnvMaterial::Foliage;
}

bool FEdenEnvMaterialRules::ConductsElectricity(EEdenEnvMaterial Material)
{
	return Material == EEdenEnvMaterial::Metal;
}

bool FEdenEnvMaterialRules::ReactsToWind(EEdenEnvMaterial Material)
{
	return Material == EEdenEnvMaterial::Foliage || Material == EEdenEnvMaterial::Wood;
}

FLinearColor FEdenEnvMaterialRules::DefaultTintForMaterial(EEdenEnvMaterial Material)
{
	switch (Material)
	{
	case EEdenEnvMaterial::Wood:    return FLinearColor(0.71f, 0.50f, 0.25f, 1.0f);
	case EEdenEnvMaterial::Stone:   return FLinearColor(0.73f, 0.71f, 0.66f, 1.0f);
	case EEdenEnvMaterial::Metal:   return FLinearColor(0.45f, 0.49f, 0.56f, 1.0f);
	case EEdenEnvMaterial::Ice:     return FLinearColor(0.62f, 0.90f, 1.00f, 1.0f);
	case EEdenEnvMaterial::Earth:   return FLinearColor(0.50f, 0.40f, 0.30f, 1.0f);
	case EEdenEnvMaterial::Foliage: return FLinearColor(0.25f, 0.56f, 0.28f, 1.0f);
	default:                        return FLinearColor::White;
	}
}
