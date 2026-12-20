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

	case EEdenEnvMaterial::Glass:
		switch (Channel)
		{
		case EEdenDamageChannel::Physical:
		case EEdenDamageChannel::Explosion:
		case EEdenDamageChannel::Earth:
		case EEdenDamageChannel::SpatialCut: Mult = 3.0f; break;
		case EEdenDamageChannel::Wind:       Mult = 1.4f; break;
		case EEdenDamageChannel::Gravity:    Mult = 1.8f; break;
		case EEdenDamageChannel::Fire:       Mult = 0.5f; break;
		default:                             Mult = 1.2f; break;
		}
		break;

	case EEdenEnvMaterial::Fabric:
		switch (Channel)
		{
		case EEdenDamageChannel::Fire:       Mult = 2.8f; break;
		case EEdenDamageChannel::SpatialCut: Mult = 2.6f; break;
		case EEdenDamageChannel::Explosion:  Mult = 2.2f; break;
		case EEdenDamageChannel::Wind:       Mult = 1.1f; break;
		case EEdenDamageChannel::Physical:   Mult = 1.0f; break;
		default:                             Mult = 0.6f; break;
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
	case EEdenEnvMaterial::Glass:
	case EEdenEnvMaterial::Fabric:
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
	return Material == EEdenEnvMaterial::Wood || Material == EEdenEnvMaterial::Foliage || Material == EEdenEnvMaterial::Fabric;
}

bool FEdenEnvMaterialRules::ConductsElectricity(EEdenEnvMaterial Material)
{
	return Material == EEdenEnvMaterial::Metal;
}

bool FEdenEnvMaterialRules::ReactsToWind(EEdenEnvMaterial Material)
{
	return Material == EEdenEnvMaterial::Foliage || Material == EEdenEnvMaterial::Wood || Material == EEdenEnvMaterial::Fabric;
}

bool FEdenEnvMaterialRules::IsFragileShatter(EEdenEnvMaterial Material)
{
	return Material == EEdenEnvMaterial::Glass || Material == EEdenEnvMaterial::Ice;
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
	case EEdenEnvMaterial::Glass:   return FLinearColor(0.78f, 0.92f, 0.98f, 0.85f);
	case EEdenEnvMaterial::Fabric:  return FLinearColor(0.68f, 0.28f, 0.22f, 1.0f);
	default:                        return FLinearColor::White;
	}
}

EEdenEnvMaterial FEdenEnvMaterialRules::ClassifyMaterialFromName(const FString& AssetOrMaterialName)
{
	const FString N = AssetOrMaterialName.ToLower();
	if (N.Contains(TEXT("glass")) || N.Contains(TEXT("window")) || N.Contains(TEXT("pane"))) { return EEdenEnvMaterial::Glass; }
	if (N.Contains(TEXT("cloth")) || N.Contains(TEXT("fabric")) || N.Contains(TEXT("banner")) || N.Contains(TEXT("tent")) || N.Contains(TEXT("flag")) || N.Contains(TEXT("sail")) || N.Contains(TEXT("awning"))) { return EEdenEnvMaterial::Fabric; }
	if (N.Contains(TEXT("ice")) || N.Contains(TEXT("frost")) || N.Contains(TEXT("snow")) || N.Contains(TEXT("glacier"))) { return EEdenEnvMaterial::Ice; }
	if (N.Contains(TEXT("metal")) || N.Contains(TEXT("iron")) || N.Contains(TEXT("steel")) || N.Contains(TEXT("anvil")) || N.Contains(TEXT("armor")) || N.Contains(TEXT("chain")) || N.Contains(TEXT("gate"))) { return EEdenEnvMaterial::Metal; }
	if (N.Contains(TEXT("tree")) || N.Contains(TEXT("bush")) || N.Contains(TEXT("leaf")) || N.Contains(TEXT("leaves")) || N.Contains(TEXT("foliage")) || N.Contains(TEXT("hedge")) || N.Contains(TEXT("vine")) || N.Contains(TEXT("grass")) || N.Contains(TEXT("shrub"))) { return EEdenEnvMaterial::Foliage; }
	if (N.Contains(TEXT("wood")) || N.Contains(TEXT("plank")) || N.Contains(TEXT("crate")) || N.Contains(TEXT("barrel")) || N.Contains(TEXT("box")) || N.Contains(TEXT("fence")) || N.Contains(TEXT("cart")) || N.Contains(TEXT("table")) || N.Contains(TEXT("chair")) || N.Contains(TEXT("log")) || N.Contains(TEXT("bark")) || N.Contains(TEXT("door")) || N.Contains(TEXT("beam"))) { return EEdenEnvMaterial::Wood; }
	if (N.Contains(TEXT("dirt")) || N.Contains(TEXT("mud")) || N.Contains(TEXT("earth")) || N.Contains(TEXT("soil")) || N.Contains(TEXT("mound")) || N.Contains(TEXT("sand"))) { return EEdenEnvMaterial::Earth; }
	return EEdenEnvMaterial::Stone;
}

EEdenDestructionPolicy FEdenEnvMaterialRules::ResolveEffectivePolicy(EEdenDestructionPolicy RegionPolicy, EEdenDestructionPolicyOverride Override)
{
	switch (Override)
	{
	case EEdenDestructionPolicyOverride::ForceProtected:          return EEdenDestructionPolicy::Protected;
	case EEdenDestructionPolicyOverride::ForceCosmeticOnly:       return EEdenDestructionPolicy::CosmeticOnly;
	case EEdenDestructionPolicyOverride::ForcePartialDestruction: return EEdenDestructionPolicy::PartialDestruction;
	case EEdenDestructionPolicyOverride::ForceFullDestruction:    return EEdenDestructionPolicy::FullDestruction;
	case EEdenDestructionPolicyOverride::InheritFromRegion:
	default:
		return RegionPolicy;
	}
}
