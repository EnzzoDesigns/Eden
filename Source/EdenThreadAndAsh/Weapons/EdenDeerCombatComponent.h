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
class UAnimMontage;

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

	UFUNCTION(BlueprintPure, Category = "Deer|Slash")
	float GetSlashCooldownRemaining(EEdenSlashAbility Ability) const
	{
		const int32 Idx = static_cast<int32>(Ability);
		const UWorld* W = GetWorld();
		if (!W || Idx < 0 || Idx >= 4) { return 0.0f; }
		return FMath::Max(0.0f, static_cast<float>(SlashCooldownEnds[Idx] - W->GetTimeSeconds()));
	}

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

	void PlayDeerCombatMontage(UAnimMontage* Montage, float PlayRate = 1.0f);

	double LastMeleeTime = -10.0;
	double ClassSwitchReadyTime = 0.0;
	double SlashCooldownEnds[4] = { 0.0, 0.0, 0.0, 0.0 };
	bool bDualWieldOffhandToggle = false;

	UPROPERTY() TObjectPtr<UAnimMontage> MeleeCombo1Montage;
	UPROPERTY() TObjectPtr<UAnimMontage> MeleeCombo2Montage;
	UPROPERTY() TObjectPtr<UAnimMontage> Slash1HMontage;
	UPROPERTY() TObjectPtr<UAnimMontage> Slash2HMontage;
	UPROPERTY() TObjectPtr<UAnimMontage> SlashAreaMontage;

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
