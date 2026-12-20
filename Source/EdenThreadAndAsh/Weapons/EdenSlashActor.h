// Visual + collision actor for the Deer's 3 unique Slash abilities:
// Level 1: Arc Slash (traveling crescent blade)
// Level 2: Spatial Cleave (cutting line through environment & enemies)
// Level 3: Dimensional Slash (dramatic dimensional tear)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Weapons/EdenWeaponTypes.h"
#include "EdenSlashActor.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;

UCLASS()
class EDENTHREADANDASH_API AEdenSlashActor : public AActor
{
	GENERATED_BODY()

public:
	AEdenSlashActor();

	void ConfigureSlash(EEdenSlashAbility InAbility, const FVector& InDirection, AController* InInstigatorCtrl);

protected:
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slash")
	TObjectPtr<UStaticMeshComponent> BladeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slash")
	TObjectPtr<UNiagaraComponent> TrailVfx;

private:
	void ApplyCutAlongBox(const FVector& Center, const FVector& HalfExtent, const FQuat& Rot);

	EEdenSlashAbility Ability = EEdenSlashAbility::ArcSlash;
	FVector MoveDir = FVector::ForwardVector;
	float SpeedCm = 2600.0f;
	float Age = 0.0f;
	float LifeSec = 1.1f;
	bool bTraveling = true;

	TWeakObjectPtr<AController> InstigatorCtrl;
	TSet<TWeakObjectPtr<AActor>> HitActors;

	UPROPERTY() TObjectPtr<UNiagaraSystem> ImpactDistortionVfx;
};
