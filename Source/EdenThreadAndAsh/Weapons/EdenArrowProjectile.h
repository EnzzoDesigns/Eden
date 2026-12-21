#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Weapons/EdenWeaponTypes.h"
#include "EdenArrowProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UStaticMeshComponent;
class UNiagaraSystem;

UCLASS()
class EDENTHREADANDASH_API AEdenArrowProjectile : public AActor
{
	GENERATED_BODY()

public:
	AEdenArrowProjectile();

	/** Configures this arrow with a focused Deer elemental enchantment (Fire/Ice/Lightning/Light/Earth). */
	UFUNCTION(BlueprintCallable, Category = "Combat|Arrow")
	void ConfigureElementalArrow(EEdenWeaponElement InElement);

	/** Defers any Blueprint DestroyActor call during FinishSpawningActor so BP_EdenHUD can safely set EffectId & ChargedDamage. */
	virtual void K2_DestroyActor() override;

protected:
	virtual void PreRegisterAllComponents() override;
	virtual void BeginPlay() override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Components")
	TObjectPtr<USphereComponent> CollisionComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Components")
	TObjectPtr<UStaticMeshComponent> ArrowMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Damage")
	float BaseDamage = 35.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Damage")
	float StaggerDamage = 20.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Element")
	EEdenWeaponElement ArrowElement = EEdenWeaponElement::None;

	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:
	void ApplyElementalImpact(AActor* HitActor, UPrimitiveComponent* HitComp, const FHitResult& Hit);

	int32 RemainingPierces = 0;
	bool bSpawnSettled = false;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FireVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FrostVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> SparkVfx;
};
