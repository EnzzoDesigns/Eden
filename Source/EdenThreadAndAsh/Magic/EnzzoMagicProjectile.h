#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Magic/EnzzoMagicTypes.h"
#include "Magic/EnzzoMagicRules.h"
#include "EnzzoMagicProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UNiagaraSystem;
class UNiagaraComponent;

UCLASS()
class EDENTHREADANDASH_API AEnzzoMagicProjectile : public AActor
{
	GENERATED_BODY()

public:
	AEnzzoMagicProjectile();

	/** Legacy configure kept for Blueprint/compatibility callers. */
	void Configure(EEnzzoElement InElement, float InDamage, float InCharge, UNiagaraSystem* InTrail, UNiagaraSystem* InImpact);

	/** Enzzo Magic Lab projectile configuration (Firebolt or Charged Blast). */
	void ConfigureLabProjectile(
		EEnzzoMagicLabSpell InKind,
		const FEnzzoBlastParams& InParams,
		const FVector& InLaunchDirection,
		float InLifeSeconds,
		UNiagaraSystem* InTrail,
		UNiagaraSystem* InImpact,
		float InPawnDamageScale = 20.0f);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void LifeSpanExpired() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic")
	TObjectPtr<UStaticMeshComponent> OrbMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic")
	TObjectPtr<UNiagaraComponent> TrailComponent;

	/** Expanding shockwave mesh shown for SHOCKWAVE_TIME (0.35s) upon detonation. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic")
	TObjectPtr<UStaticMeshComponent> ShockwaveMesh;

private:
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	void Explode(const FVector& Point, const FVector& Normal, AActor* DirectActor, UPrimitiveComponent* DirectComponent);

	EEnzzoElement Element = EEnzzoElement::Fire;
	EEnzzoMagicLabSpell LabKind = EEnzzoMagicLabSpell::Firebolt;
	FEnzzoBlastParams LabParams = FEnzzoMagicLabConfig::FireboltParams();
	float LegacyDamage = 30.0f;
	float Charge = 0.0f;
	float PawnDamageScale = 20.0f;
	bool bUseLabRules = false;
	bool bExploded = false;
	float ShockwaveAge = 0.0f;

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> ImpactSystem;
};
