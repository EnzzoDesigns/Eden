#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Magic/EnzzoMagicRules.h"
#include "EnzzoMagicStatusComponent.generated.h"

class UPrimitiveComponent;

UCLASS(ClassGroup = (Magic), meta = (BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEnzzoMagicStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEnzzoMagicStatusComponent();

	void ApplyBurn(AController* InstigatorController, float DamagePerTick, int32 Ticks, float Interval);
	void ApplySlow(float SpeedScale, float Duration);

	/**
	 * Phase 4 Frost: accumulates chill [0..1]. Applies progressive slow to characters,
	 * and freezes characters or eligible simulating physics objects upon reaching threshold (1.0).
	 */
	void ApplyFrostChill(float ChillDelta, float SlowScale, float FreezeDurationSec, UPrimitiveComponent* TargetPhysicsComp = nullptr);

	UFUNCTION(BlueprintPure, Category = "Magic|Status")
	bool IsFrozen() const { return bIsFrozen; }

	UFUNCTION(BlueprintPure, Category = "Magic|Status")
	float GetFrostChill() const { return FrostChill; }

	/** Configurable per-character gravitational resistance profile (auto-resolved from enemy tier/boss/health if bUseCustomGravityProfile is false). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity")
	bool bUseCustomGravityProfile = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Magic|Singularity", meta = (EditCondition = "bUseCustomGravityProfile"))
	FEdenGravityResistanceProfile GravityResistanceProfile;

	/** Resolves this character's gravitational resistance profile (uses custom profile if set, otherwise classifies automatically). */
	UFUNCTION(BlueprintPure, Category = "Magic|Singularity")
	FEdenGravityResistanceProfile ResolveGravityResistance() const;

	/** Applies visible non-distorting gravitational struggle feedback (bracing lean, strain tremor, slowed walk/anim) and restores cleanly when pull ends. */
	void ApplyGravitationalStruggle(const FVector& PullOrigin, EEdenGravityStruggleState State, float Intensity, float SpeedScale, float DurationSec);

	UFUNCTION(BlueprintPure, Category = "Magic|Singularity")
	EEdenGravityStruggleState GetGravityStruggleState() const { return ActiveStruggleState; }

	UFUNCTION(BlueprintPure, Category = "Magic|Singularity")
	float GetSustainedGravityExposure() const { return SustainedGravityExposureSec; }

	void AddGravityExposure(float DeltaSec) { SustainedGravityExposureSec = FMath::Clamp(SustainedGravityExposureSec + DeltaSec, 0.0f, 12.0f); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BurnTick();
	void EndSlow();
	void DecayFrostTick();
	void EndFreeze();
	void EndGravitationalStruggle();

	TWeakObjectPtr<AController> BurnInstigator;
	float BurnDamage = 0.0f;
	int32 BurnTicksLeft = 0;

	FTimerHandle BurnTimer;
	FTimerHandle SlowTimer;
	FTimerHandle FrostDecayTimer;
	FTimerHandle FreezeTimer;
	FTimerHandle GravityStruggleTimer;

	float OriginalMaxSpeed = 0.0f;
	float FrostChill = 0.0f;
	bool bIsFrozen = false;
	TWeakObjectPtr<UPrimitiveComponent> FrozenPhysicsComp;

	// Visible gravitational struggle state (non-distorting lean, tremor & anim-rate modulation)
	EEdenGravityStruggleState ActiveStruggleState = EEdenGravityStruggleState::None;
	float SustainedGravityExposureSec = 0.0f;
	bool bSavedMeshTransform = false;
	FVector SavedMeshRelLoc = FVector::ZeroVector;
	FRotator SavedMeshRelRot = FRotator::ZeroRotator;
	float StrugglePhase = 0.0f;
};
