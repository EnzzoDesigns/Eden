#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnzzoGravityField.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UNiagaraSystem;
class UNiagaraComponent;

/**
 * Gravitational vortex actor used by the Singularity spell (and legacy Gravity field).
 * Timer-driven (zero Tick): pulls nearby physics objects & enemies inward, then launches them outward on release.
 */
UCLASS()
class EDENTHREADANDASH_API AEnzzoGravityField : public AActor
{
	GENERATED_BODY()

public:
	AEnzzoGravityField();

	/** Legacy configure kept for compatibility. */
	void Configure(float InRadius, float InDuration, float InForce, UNiagaraSystem* Vfx);

	/** Phase 4 Singularity configure: holds vortex open until ReleaseAndFling() or MaxDuration expires. */
	void ConfigureSingularity(float InRadiusCm, float InMaxDurationSec, float InPullForce, float InFlingSpeedCm, UNiagaraSystem* Vfx);

	/** Releases accumulated vortex energy, flinging all captured/nearby objects and enemies outward, then destroys self. */
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Singularity")
	void ReleaseAndFling(float PowerMultiplier = 1.0f);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Sphere;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> EnergyRingMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> EnergyRingTopMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> LensingHaloMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> LensingInnerRimMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> InnerPhotonRing;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> InnerPhotonTopMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> UpperRuneRing;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> LowerRuneRing;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> OrbitingDebris;

	UPROPERTY()
	TObjectPtr<UStaticMesh> DebrisRockMesh;

	float OrbitPhase = 0.0f;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UNiagaraComponent> Effect;

private:
	void ApplyPull();
	void HandleAutoRelease();
	void ConsumeAndArchiveActor(AActor* Target);

	TSet<TWeakObjectPtr<AActor>> ArchivedActors;

	float Radius = 800.0f;
	float Duration = 6.0f;
	float Force = 950000.0f;
	float FlingSpeedCm = 2200.0f;
	bool bFlingOnEnd = false;
	bool bReleased = false;

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> DistortionVfx;

	FTimerHandle PullTimer;
	FTimerHandle AutoReleaseTimer;
};
