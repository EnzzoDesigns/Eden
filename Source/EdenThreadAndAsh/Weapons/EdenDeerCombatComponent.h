// Deer-only Weapon Mastery, Class Switching (Archer/Dagger/Sword), Elemental Channeling,
// and 3 Unique Spatial Slash Abilities (Arc Slash, Spatial Cleave, Dimensional Slash).
// Timer-driven (bCanEverTick = false), zero conflict with Owl Mage's UEnzzoMagicComponent.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapons/EdenWeaponTypes.h"
#include "EdenDeerCombatComponent.generated.h"

class UNiagaraSystem;
class UStaticMeshComponent;
class UAnimSequenceBase;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnEdenDeerClassChanged, EEdenDeerClass /*NewClass*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnEdenDeerElementChanged, EEdenWeaponElement /*NewElement*/);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEdenDeerCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEdenDeerCombatComponent();

	// ---- Class Switching & Progression ----
	UFUNCTION(BlueprintCallable, Category = "Deer|Class")
	void SwitchCombatClass(EEdenDeerClass NewClass);

	UFUNCTION(BlueprintCallable, Category = "Deer|Class")
	void CycleCombatClass();

	UFUNCTION(BlueprintPure, Category = "Deer|Class")
	EEdenDeerClass GetActiveClass() const { return Mastery.ActiveClass; }

	UFUNCTION(BlueprintCallable, Category = "Deer|Element")
	void SetActiveElement(EEdenWeaponElement NewElement);

	UFUNCTION(BlueprintCallable, Category = "Deer|Element")
	void CycleElement();

	UFUNCTION(BlueprintPure, Category = "Deer|Element")
	EEdenWeaponElement GetActiveElement() const { return Mastery.ActiveElement; }

	/** Consumes 1 elemental arrow if active element != None and ammo > 0; returns the element actually fired. */
	EEdenWeaponElement ConsumeArrowElement();

	// ---- Melee Strikes (Dagger dual-wield / Sword heavy) ----
	UFUNCTION(BlueprintCallable, Category = "Deer|Combat")
	bool PerformMeleeStrike();

	// ---- 3 Unique Spatial Slash Abilities (usable across all Deer classes) ----
	UFUNCTION(BlueprintCallable, Category = "Deer|Slash")
	bool CastSlashAbility(EEdenSlashAbility Ability);

	UFUNCTION(BlueprintCallable, Category = "Deer|Mastery")
	void AddClassXP(EEdenDeerClass ForClass, int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Deer|Mastery")
	void AddSlashXP(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Deer|Mastery")
	void UnlockAllSlashAbilities();

	UFUNCTION(BlueprintPure, Category = "Deer|Mastery")
	const FEdenWeaponMasteryState& GetMasteryState() const { return Mastery; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deer|Mastery")
	FEdenWeaponMasteryState Mastery;

	FOnEdenDeerClassChanged OnClassChanged;
	FOnEdenDeerElementChanged OnElementChanged;

protected:
	virtual void BeginPlay() override;

private:
	FVector GetAimDirection() const;
	void EnsureWeaponVisuals();
	void UpdateWeaponVisibility();
	void ApplyMeleeElementalEffects(AActor* Target, UPrimitiveComponent* TargetComp, const FVector& HitPos, const FVector& Dir, bool bIsSword);

	void PlayDeerCombatAnim(UAnimSequenceBase* Anim, float PlayRate = 1.0f);

	double LastMeleeTime = -10.0;
	double ClassSwitchReadyTime = 0.0;
	double SlashCooldownEnds[4] = { 0.0, 0.0, 0.0, 0.0 };
	bool bDualWieldOffhandToggle = false;

	UPROPERTY() TObjectPtr<UAnimSequenceBase> MeleeCombo1Anim;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> MeleeCombo2Anim;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Slash1HAnim;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Slash2HAnim1;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Slash2HAnim2;

	// Visible equipped class weapons (shown in Sword / Dagger classes; BowMesh hidden while active)
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SwordBladeMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SwordGuardMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> DaggerRightMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> DaggerLeftMesh;

	UPROPERTY() TObjectPtr<UNiagaraSystem> FireVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FrostVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> GatherVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> GravityVfx;
};
