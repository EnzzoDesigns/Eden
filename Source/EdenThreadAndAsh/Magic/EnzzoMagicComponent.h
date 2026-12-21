#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputActionValue.h"
#include "Magic/EnzzoMagicTypes.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoRuneRecognizer.h"
#include "EnzzoMagicComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UNiagaraSystem;
class UNiagaraComponent;
class UAnimMontage;
class UPrimitiveComponent;
class UStaticMeshComponent;
class AEnzzoGrimoireActor;
class AEnzzoGravityField;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnEnzzoMagicStanceChanged, bool /*bIsActive*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnEnzzoRuneComboTriggered, const FEnzzoRuneCombo& /*Combo*/);

UCLASS(ClassGroup = (Magic), meta = (BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEnzzoMagicComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEnzzoMagicComponent();

	// ---- Input & lifecycle ----
	void BindMagicInput(UEnhancedInputComponent* Input);
	void AddMagicMappingContext(UEnhancedInputLocalPlayerSubsystem* Subsystem);

	// ---- Magic Stance / Grimoire Mode ----
	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void SetMagicStanceActive(bool bActive);

	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void ToggleMagicStance();

	UFUNCTION(BlueprintPure, Category = "MagicLab")
	bool IsMagicStanceActive() const { return bMagicStanceActive; }

	// ---- Legacy & Grimoire API (preserved for compatibility) ----
	UFUNCTION(BlueprintCallable, Category = "Magic")
	void ToggleGrimoire();

	UFUNCTION(BlueprintCallable, Category = "Magic")
	void CycleSpell();

	UFUNCTION(BlueprintCallable, Category = "Magic")
	void BeginCast();

	UFUNCTION(BlueprintCallable, Category = "Magic")
	void ReleaseCast();

	UFUNCTION(BlueprintCallable, Category = "Magic")
	void InterruptCast();

	UFUNCTION(BlueprintCallable, Category = "Magic")
	void AddRune(EEnzzoRune Rune);

	// ---- Core Enzzo Magic Lab Spells ----
	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void SelectLabSpell(EEnzzoMagicLabSpell Spell);

	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	bool FireFirebolt();

	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void BeginGravity();

	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void EndGravity();

	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void BeginCharge();

	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void EndCharge();

	// ---- Phase 4 Extended Spells ----
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void BeginSingularity();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void EndSingularity();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	bool CastWind();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void BeginWind();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void EndWind();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void BeginFrost();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void EndFrost();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void BeginExplosionCharge();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Phase4")
	void EndExplosionCharge();

	/** Starts and immediately detonates Explosion for automated playtest verification. */
	void TriggerInstantExplosionForTest();

	UFUNCTION(BlueprintCallable, Category = "MagicLab")
	void CancelActiveCast();

	// ---- Enzzo Magic Lab Rune Recognizer (Vael / Orun) ----
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Runes")
	void PressLabRune(EEnzzoRuneKey RuneKey);

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Runes")
	void ReleaseLabRune(EEnzzoRuneKey RuneKey);

	// ---- State Queries & HUD ----
	UFUNCTION(BlueprintPure, Category = "Magic")
	EEnzzoCastState GetCastState() const { return CastState; }

	UFUNCTION(BlueprintPure, Category = "Magic")
	EEnzzoElement GetSelectedSpell() const { return SelectedElement; }

	UFUNCTION(BlueprintPure, Category = "MagicLab")
	EEnzzoMagicLabSpell GetSelectedLabSpell() const { return SelectedLabSpell; }

	UFUNCTION(BlueprintPure, Category = "MagicLab")
	FEnzzoMagicHudState GetMagicHudState() const;

	UFUNCTION(BlueprintPure, Category = "MagicLab")
	bool IsHoldingProp() const { return HeldPrimitive.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "MagicLab")
	bool IsChargingBlast() const { return bCharging; }

	UFUNCTION(BlueprintPure, Category = "MagicLab|MP")
	bool IsChannelingSpell() const;

	UFUNCTION(BlueprintPure, Category = "MagicLab|MP")
	float GetCurrentMP() const { return CurrentMP; }

	UFUNCTION(BlueprintPure, Category = "MagicLab|MP")
	float GetMaxMP() const { return MaxMP; }

	UFUNCTION(BlueprintPure, Category = "MagicLab|Cooldown")
	float GetSpellCooldownRemaining(EEnzzoMagicLabSpell Spell) const;

	UFUNCTION(BlueprintPure, Category = "MagicLab|Cooldown")
	float GetActiveSpellCooldownRemaining() const;

	/** Owl Mage MP pool (drains on cast / continuous hold, regenerates smoothly over time). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|MP", meta = (ClampMin = "10.0"))
	float MaxMP = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MagicLab|MP")
	float CurrentMP = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|MP", meta = (ClampMin = "0.0"))
	float MPRegenPerSec = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|MP", meta = (ClampMin = "0.0"))
	float MPRegenDelaySec = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|MP", meta = (ClampMin = "0.0"))
	float FireboltMPCost = 10.0f;

	/** Rapid-burst Firebolt settings when holding cast (weaker than single shot, cheaper MP per bolt). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|FireboltBurst", meta = (ClampMin = "0.0"))
	float FireboltBurstMPCost = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|FireboltBurst", meta = (ClampMin = "0.05"))
	float FireboltBurstDelaySec = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|FireboltBurst", meta = (ClampMin = "0.08"))
	float FireboltBurstIntervalSec = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|FireboltBurst", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float FireboltBurstDamageScale = 0.62f;

	/** Hold-to-amplify & Perfect-Timing sweet spot right before MP runs out (opposite of Firebolt burst). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Timing", meta = (ClampMin = "0.05", ClampMax = "0.45"))
	float PerfectTimingMPThresholdRatio = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Timing", meta = (ClampMin = "1.0"))
	float PerfectTimingMultiplier = 1.85f;

	/** Dramatic screen shake amplitude (cm) while in the pre-empty Perfect-Timing window & on Perfect Release. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Timing", meta = (ClampMin = "0.0"))
	float PerfectWindowShakeAmplitudeCm = 3.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Timing", meta = (ClampMin = "0.0"))
	float PerfectReleaseShakeAmplitudeCm = 7.5f;

	/** Incremented by destructible props (Phase 2) for HUD counters. */
	void NotifyPropBroken() { ++BrokenPropCount; }
	void NotifyDummyDamage(int32 Points) { DummyDamageTotal += FMath::Max(0, Points); }
	void ResetArenaCounters() { BrokenPropCount = 0; DummyDamageTotal = 0; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Magic")
	TArray<FEnzzoSpellDefinition> Spells;

	/** Optional stamina costs per Magic Lab spell (0 keeps sandbox feel; >0 integrates with Eden stamina). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Balance", meta = (ClampMin = "0"))
	float FireboltStaminaCost = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Balance", meta = (ClampMin = "0"))
	float ChargedBlastStaminaCost = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Balance", meta = (ClampMin = "0"))
	float GravityThrowStaminaCost = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Balance", meta = (ClampMin = "0"))
	float SingularityStaminaCost = 25.0f;

	/** Five data-driven Singularity upgrade attributes (Strength, Radius, Consumption Speed, Duration, Event Horizon). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Singularity")
	FEdenSingularityUpgradeState SingularityUpgrades;

	/** Configurable aim-assist cone (degrees) for Singularity enemy targeting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Singularity", meta = (ClampMin = "4.0", ClampMax = "45.0"))
	float SingularityAimAssistHalfAngleDeg = 22.0f;

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Singularity")
	void SetSingularityAllUpgradeLevels(int32 Level) { SingularityUpgrades.SetAllLevels(Level); }

	/** 3-tier priority targeting: 1) Enemy under crosshair, 2) Enemy in aim-assist cone (LOS), 3) World point under crosshair. */
	FVector ResolveSingularityAimPoint(TWeakObjectPtr<AActor>* OutLockedEnemy = nullptr) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Balance", meta = (ClampMin = "0"))
	float WindStaminaCost = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Balance", meta = (ClampMin = "0"))
	float FrostStaminaCostPerTick = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Balance", meta = (ClampMin = "0"))
	float ExplosionStaminaCost = 35.0f;

	// ---- Editable Per-Spell Magic Animation Montages (swap with your own custom montages anytime in Details -> Magic|Animations) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> FireboltMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> ChannelLoopMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> DualPalmChannelMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> GravityMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> ChargedBlastMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> SingularityMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> WindMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> FrostMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> ExplosionChargeMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Animations")
	TObjectPtr<UAnimMontage> ExplosionDetonateMontage;

	FOnEnzzoMagicStanceChanged OnMagicStanceChanged;
	FOnEnzzoRuneComboTriggered OnRuneComboTriggered;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void RegisterDefaults();
	void UpdateTickState();
	void EnsureVisualHelpers();
	void HideVisualHelpers();
	void UpdateVisualHelpers(float DeltaTime);

	// Aiming & telekinesis helpers
	FVector GetCastOriginWorld() const;
	void UpdateAim();
	UPrimitiveComponent* FindNearestLiftableToAim(float MaxAlongCm) const;
	bool IsComponentLiftable(const UPrimitiveComponent* Prim) const;
	FVector GetPrimitiveCenterWorld(const UPrimitiveComponent* Prim) const;
	FVector GetPrimitiveHalfExtentsCm(const UPrimitiveComponent* Prim) const;
	FString GetPrimitiveLabel(const UPrimitiveComponent* Prim) const;
	void GrabPrimitive(UPrimitiveComponent* Prim);
	void ReleaseHeldPrimitive(bool bThrow, float PowerMultiplier = 1.0f);
	void TickTelekinesis(float DeltaTime);
	void BeginFireboltHold();
	void EndFireboltHold();
	bool FireFireboltBurstShot();
	float GetHoldPowerMultiplier(bool& bOutPerfectWindow) const;

	bool LaunchLabProjectile(EEnzzoMagicLabSpell Kind, const FEnzzoBlastParams& Params, float LifeSec);
	void FrostStreamTick();
	void DetonateExplosion();
	void SetState(EEnzzoCastState NewState);
	void SyncElementFromLabSpell();

	// Input handlers
	void OnGrimoire(const FInputActionValue& Value);
	void OnCycle(const FInputActionValue& Value);
	void OnCastStarted(const FInputActionValue& Value);
	void OnCastReleased(const FInputActionValue& Value);
	void OnEmberStarted(const FInputActionValue& Value);
	void OnEmberReleased(const FInputActionValue& Value);
	void OnTideStarted(const FInputActionValue& Value);
	void OnTideReleased(const FInputActionValue& Value);
	void OnVoidStarted(const FInputActionValue& Value);

	// Input assets
	UPROPERTY() TObjectPtr<UInputMappingContext> MagicContext;
	UPROPERTY() TObjectPtr<UInputAction> GrimoireAction;
	UPROPERTY() TObjectPtr<UInputAction> CycleAction;
	UPROPERTY() TObjectPtr<UInputAction> CastAction;
	UPROPERTY() TObjectPtr<UInputAction> EmberAction;
	UPROPERTY() TObjectPtr<UInputAction> TideAction;
	UPROPERTY() TObjectPtr<UInputAction> VoidAction;

	// Actors & VFX
	UPROPERTY() TObjectPtr<AEnzzoGrimoireActor> Grimoire;
	UPROPERTY() TObjectPtr<UNiagaraSystem> GatherVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> CircleVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> RuneVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> GravityVfx;

	// Lightweight pooled visual helpers (Charge Orb, Highlight Box, 12-segment Tether, Explosion Sigil)
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ChargeOrbMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> HighlightBoxMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ExplosionSigilMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> TetherNodes;

	// Phase 4 active spell handles (timer-driven / pooled)
	TWeakObjectPtr<AEnzzoGravityField> ActiveSingularity;
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> ActiveFrostStreamVfx;
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> ActiveExplosionSigilVfx;
	FTimerHandle FrostStreamTimer;

	// Core Magic Lab state
	bool bMagicStanceActive = false;
	bool bGrimoireOpen = false;
	EEnzzoMagicLabSpell SelectedLabSpell = EEnzzoMagicLabSpell::Firebolt;
	EEnzzoElement SelectedElement = EEnzzoElement::Fire;
	EEnzzoCastState CastState = EEnzzoCastState::Idle;

	float Cooldowns[FEnzzoMagicLabConfig::NumSpells] = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	bool bCharging = false;
	bool bChargingExplosion = false;
	bool bPouringFrost = false;
	bool bChannelingWind = false;
	bool bHoldingFirebolt = false;
	bool bChannelingFireboltBurst = false;
	float ChargeSeconds = 0.0f;
	float ChannelHoldSeconds = 0.0f;
	float FireboltHoldTimer = 0.0f;
	float FireboltBurstTimer = 0.0f;
	float PerfectReleaseFlashTimer = 0.0f;
	float MPRegenCooldown = 0.0f;
	float WindPulseTimer = 0.0f;
	float FireboltHandCircleTimer = 0.0f;
	FVector ExplosionTargetPoint = FVector::ZeroVector;
	bool bSeeking = false;
	float HoldDistanceCm = 500.0f;
	float VisualTime = 0.0f;
	float KickTimer = 0.0f;

	bool ConsumeMP(float Amount);
	void UpdateMP(float DeltaTime);
	float GetActiveChannelMPDrainPerSec() const;
	FLinearColor GetChannelCircleColor() const;
	FVector ResolveHandWorldPos(bool bRightHand) const;
	void PlayMagicMontage(UAnimMontage* Montage, float PlayRate = 1.0f);
	void StopChannelMontage();
	void UpdateDramaticScreenShake(float DeltaTime);
	void ClearDramaticScreenShake();

	float PerfectReleaseShakeTimer = 0.0f;
	bool bCameraShakeApplied = false;
	FVector SavedCameraBaseRelLoc = FVector::ZeroVector;
	TWeakObjectPtr<class UCameraComponent> ShakenCamera;

	TWeakObjectPtr<UAnimMontage> ActiveChannelMontage;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ActiveChannelCircleFront;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ActiveChannelCircleBack;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ActiveChannelCircleLeftFront;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ActiveChannelCircleLeftBack;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ActiveChannelCircleMid;

	FVector AimOrigin = FVector::ZeroVector;
	FVector AimDir = FVector::ForwardVector;
	FVector AimPoint = FVector::ZeroVector;

	TWeakObjectPtr<UPrimitiveComponent> HeldPrimitive;
	TWeakObjectPtr<UPrimitiveComponent> CandidatePrimitive;
	TWeakObjectPtr<class AEdenMagicVfxActor> ActiveExplosionChargeVfx;

	// Rune recognizer & cast FSM (smallmagic/combo.js)
	FEnzzoRuneRecognizer RuneRecognizer;
	FEnzzoCastStateSnapshot LabCastSnapshot;
	FName LastRecognizedComboId;
	TArray<EEnzzoRune> LegacyRunes;

	// Arena / HUD counters
	int32 BrokenPropCount = 0;
	int32 DummyDamageTotal = 0;
};
