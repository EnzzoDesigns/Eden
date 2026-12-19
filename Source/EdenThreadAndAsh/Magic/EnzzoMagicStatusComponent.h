#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EnzzoMagicStatusComponent.generated.h"
UCLASS(ClassGroup=(Magic), meta=(BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEnzzoMagicStatusComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UEnzzoMagicStatusComponent();
 void ApplyBurn(AController* InstigatorController, float DamagePerTick, int32 Ticks, float Interval);
 void ApplySlow(float SpeedScale, float Duration);
protected:
 virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
 void BurnTick(); void EndSlow();
 TWeakObjectPtr<AController> BurnInstigator;
 float BurnDamage = 0.f; int32 BurnTicksLeft = 0;
 FTimerHandle BurnTimer; FTimerHandle SlowTimer;
 float OriginalMaxSpeed = 0.f;
};
