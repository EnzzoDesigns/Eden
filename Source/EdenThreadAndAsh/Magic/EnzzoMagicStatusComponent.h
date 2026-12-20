#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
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

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BurnTick();
	void EndSlow();
	void DecayFrostTick();
	void EndFreeze();

	TWeakObjectPtr<AController> BurnInstigator;
	float BurnDamage = 0.0f;
	int32 BurnTicksLeft = 0;

	FTimerHandle BurnTimer;
	FTimerHandle SlowTimer;
	FTimerHandle FrostDecayTimer;
	FTimerHandle FreezeTimer;

	float OriginalMaxSpeed = 0.0f;
	float FrostChill = 0.0f;
	bool bIsFrozen = false;
	TWeakObjectPtr<UPrimitiveComponent> FrozenPhysicsComp;
};
