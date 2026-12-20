// Shared types, progression state, and pure rules for the Deer's Weapon Mastery & Slash systems.
#pragma once

#include "CoreMinimal.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "EdenWeaponTypes.generated.h"

UENUM(BlueprintType)
enum class EEdenDeerClass : uint8
{
	Archer = 0 UMETA(DisplayName = "Archer"),
	Dagger = 1 UMETA(DisplayName = "Dagger Fighter"),
	Sword  = 2 UMETA(DisplayName = "Sword Fighter")
};

UENUM(BlueprintType)
enum class EEdenWeaponElement : uint8
{
	None      = 0 UMETA(DisplayName = "Physical"),
	Fire      = 1 UMETA(DisplayName = "Fire"),
	Ice       = 2 UMETA(DisplayName = "Ice"),
	Lightning = 3 UMETA(DisplayName = "Lightning"),
	Light     = 4 UMETA(DisplayName = "Light"),
	Earth     = 5 UMETA(DisplayName = "Earth")
};

UENUM(BlueprintType)
enum class EEdenSlashAbility : uint8
{
	None             = 0 UMETA(Hidden),
	ArcSlash         = 1 UMETA(DisplayName = "Arc Slash (Lv 1)"),
	SpatialCleave    = 2 UMETA(DisplayName = "Spatial Cleave (Lv 2)"),
	DimensionalSlash = 3 UMETA(DisplayName = "Dimensional Slash (Lv 3)")
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenWeaponMasteryState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	EEdenDeerClass ActiveClass = EEdenDeerClass::Archer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	EEdenWeaponElement ActiveElement = EEdenWeaponElement::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	int32 ArcherLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	int32 DaggerLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	int32 SwordLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	int32 ArcherXP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	int32 DaggerXP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	int32 SwordXP = 0;

	/** 1 = Arc Slash unlocked, 2 = Spatial Cleave unlocked, 3 = Dimensional Slash unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery", meta = (ClampMin = "1", ClampMax = "3"))
	int32 SlashMasteryLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	int32 SlashXP = 0;

	/** Elemental arrow reserves (Physical arrows are unlimited). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Ammo")
	TMap<EEdenWeaponElement, int32> ElementalArrows;

	void InitDefaults()
	{
		if (ElementalArrows.Num() == 0)
		{
			ElementalArrows.Add(EEdenWeaponElement::Fire, 20);
			ElementalArrows.Add(EEdenWeaponElement::Ice, 20);
			ElementalArrows.Add(EEdenWeaponElement::Lightning, 15);
			ElementalArrows.Add(EEdenWeaponElement::Light, 15);
			ElementalArrows.Add(EEdenWeaponElement::Earth, 15);
		}
	}

	bool IsSlashUnlocked(EEdenSlashAbility Ability) const
	{
		return SlashMasteryLevel >= static_cast<int32>(Ability);
	}
};

/** Pure rules for Deer weapon elements, class stats, and Slash progression (unit-testable). */
struct EDENTHREADANDASH_API FEdenDeerCombatRules
{
	static EEdenDamageChannel DamageChannelForElement(EEdenWeaponElement Element)
	{
		switch (Element)
		{
		case EEdenWeaponElement::Fire:      return EEdenDamageChannel::Fire;
		case EEdenWeaponElement::Ice:       return EEdenDamageChannel::Frost;
		case EEdenWeaponElement::Lightning: return EEdenDamageChannel::Lightning;
		case EEdenWeaponElement::Light:     return EEdenDamageChannel::Light;
		case EEdenWeaponElement::Earth:     return EEdenDamageChannel::Earth;
		default:                            return EEdenDamageChannel::Physical;
		}
	}

	static FLinearColor ColorForElement(EEdenWeaponElement Element)
	{
		switch (Element)
		{
		case EEdenWeaponElement::Fire:      return FLinearColor(1.00f, 0.42f, 0.08f, 1.0f);
		case EEdenWeaponElement::Ice:       return FLinearColor(0.55f, 0.90f, 1.00f, 1.0f);
		case EEdenWeaponElement::Lightning: return FLinearColor(0.65f, 0.85f, 1.00f, 1.0f);
		case EEdenWeaponElement::Light:     return FLinearColor(1.00f, 0.94f, 0.65f, 1.0f);
		case EEdenWeaponElement::Earth:     return FLinearColor(0.68f, 0.50f, 0.28f, 1.0f);
		default:                            return FLinearColor(0.92f, 0.92f, 0.92f, 1.0f);
		}
	}

	static float SlashStaminaCost(EEdenSlashAbility Ability)
	{
		switch (Ability)
		{
		case EEdenSlashAbility::ArcSlash:         return 22.0f;
		case EEdenSlashAbility::SpatialCleave:    return 38.0f;
		case EEdenSlashAbility::DimensionalSlash: return 60.0f;
		default:                                  return 22.0f;
		}
	}

	static float SlashCooldown(EEdenSlashAbility Ability)
	{
		switch (Ability)
		{
		case EEdenSlashAbility::ArcSlash:         return 2.5f;
		case EEdenSlashAbility::SpatialCleave:    return 6.0f;
		case EEdenSlashAbility::DimensionalSlash: return 14.0f;
		default:                                  return 2.5f;
		}
	}

	static float SlashEnemyDamage(EEdenSlashAbility Ability)
	{
		switch (Ability)
		{
		case EEdenSlashAbility::ArcSlash:         return 55.0f;
		case EEdenSlashAbility::SpatialCleave:    return 115.0f;
		case EEdenSlashAbility::DimensionalSlash: return 220.0f;
		default:                                  return 55.0f;
		}
	}

	static float SlashEnvDamage(EEdenSlashAbility Ability)
	{
		switch (Ability)
		{
		case EEdenSlashAbility::ArcSlash:         return 2.0f;
		case EEdenSlashAbility::SpatialCleave:    return 5.0f;
		case EEdenSlashAbility::DimensionalSlash: return 12.0f;
		default:                                  return 2.0f;
		}
	}

	static void AddSlashXP(FEdenWeaponMasteryState& State, int32 XpDelta)
	{
		State.SlashXP += FMath::Max(0, XpDelta);
		if (State.SlashXP >= 250) { State.SlashMasteryLevel = FMath::Max(State.SlashMasteryLevel, 3); }
		else if (State.SlashXP >= 100) { State.SlashMasteryLevel = FMath::Max(State.SlashMasteryLevel, 2); }
	}
};
