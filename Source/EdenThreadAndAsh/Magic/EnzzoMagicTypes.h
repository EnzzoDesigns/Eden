#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoRuneRecognizer.h"
#include "EnzzoMagicTypes.generated.h"

class UNiagaraSystem;
class UPrimitiveComponent;

UENUM(BlueprintType)
enum class EEnzzoElement : uint8
{
	Fire,
	Frost,
	Gravity
};

UENUM(BlueprintType)
enum class EEnzzoRune : uint8
{
	Ember,
	Tide,
	Void
};

UENUM(BlueprintType)
enum class EEnzzoCastState : uint8
{
	Idle,
	Gathering,
	Charging,
	Casting,
	Release,
	Interrupted
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoSpellDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EEnzzoElement Element = EEnzzoElement::Fire;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName DisplayName = TEXT("Fire");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float StaminaCost = 24.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float Cooldown = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float BaseDamage = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UNiagaraSystem> Trail = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UNiagaraSystem> Impact = nullptr;
};

/**
 * Snapshot of Magic Lab state for Eden's HUD (mirrors src/game/hudState.ts + rune progress).
 */
USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEnzzoMagicHudState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	bool bMagicStanceActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	EEnzzoMagicLabSpell SelectedSpell = EEnzzoMagicLabSpell::Firebolt;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	bool bHasActiveSpell = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	EEnzzoMagicLabSpell ActiveSpell = EEnzzoMagicLabSpell::Firebolt;

	/** Remaining cooldown fraction 0..1 for all 7 spells. */
	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	TArray<float> CooldownFractions;

	/** Remaining cooldown seconds for all 7 spells (for live countdown timer display). */
	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	TArray<float> CooldownSecondsRemaining;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	bool bCharging = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	float ChargeLevel = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	bool bSeeking = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	FString HoldingLabel;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	FString TargetLabel;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	EEnzzoLabCastState LabCastState = EEnzzoLabCastState::Ready;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	FName LastRecognizedComboId;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	FEnzzoRuneProgress RuneProgress;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	int32 BrokenPropCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|HUD")
	int32 DummyDamageTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|MP")
	float CurrentMP = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|MP")
	float MaxMP = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|MP")
	bool bIsChanneling = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Timing")
	bool bFireboltBursting = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Timing")
	bool bInPerfectWindow = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Timing")
	bool bPerfectReleaseFlash = false;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Timing")
	float ChannelPowerMultiplier = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MagicLab|Timing")
	float ResonanceProgress = 0.0f;
};

UINTERFACE(MinimalAPI, Blueprintable)
class UEnzzoMagicPropInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Interface implemented by Magic Lab destructible/interactive props (Phase 2).
 * Standard simulating UPrimitiveComponents also work with Telekinesis even without this interface.
 */
class EDENTHREADANDASH_API IEnzzoMagicPropInterface
{
	GENERATED_BODY()

public:
	virtual FString GetMagicPropLabel() const = 0;
	virtual FVector GetMagicPropHalfExtentsCm() const = 0;
	virtual FVector GetMagicPropCenterWorld() const = 0;
	virtual UPrimitiveComponent* GetMagicPropPhysicsPrimitive() const = 0;
	virtual bool IsMagicPropLiftable() const { return true; }
	/** Applies Magic Lab damage (crate HP 1.5, pillar HP 4.0). Returns true if the prop broke apart. */
	virtual bool ApplyMagicPropDamage(float Amount, const FVector& ExplosionOrigin) = 0;
};
