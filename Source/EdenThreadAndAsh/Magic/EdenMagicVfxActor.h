// Small Magic-inspired layered Niagara + translucent fire/smoke/glow VFX actor (zero dynamic lights, zero opaque blockouts).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EdenMagicVfxActor.generated.h"

class UNiagaraSystem;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

UENUM()
enum class EEdenVfxPreset : uint8
{
	FireboltBurst,
	ExplosionBurst,
	WindGustRings,
	FrostBurst,
	SingularityRelease,
	MeleeSlashArc
};

UCLASS()
class EDENTHREADANDASH_API AEdenMagicVfxActor : public AActor
{
	GENERATED_BODY()

public:
	AEdenMagicVfxActor();

	static AEdenMagicVfxActor* SpawnEffect(
		UWorld* World,
		EEdenVfxPreset Preset,
		const FVector& Location,
		const FVector& Direction,
		float RadiusCm,
		const FLinearColor& AccentColor = FLinearColor(1.f, 0.5f, 0.15f, 1.f));

protected:
	virtual void Tick(float DeltaTime) override;

private:
	void InitPreset(EEdenVfxPreset InPreset, const FVector& InDir, float InRadiusCm, const FLinearColor& InColor);
	void SpawnTranslucentPlumes(UMaterialInterface* Mat, int32 Count, float SpreadCm, float ScaleMin, float ScaleMax, float RiseSpeed);

	struct FPlumeState
	{
		TObjectPtr<UStaticMeshComponent> Comp;
		FVector Velocity;
		float StartScale;
		float EndScale;
	};

	TArray<FPlumeState> Plumes;
	EEdenVfxPreset Preset = EEdenVfxPreset::FireboltBurst;
	FVector Dir = FVector::ForwardVector;
	float TargetRadiusCm = 300.0f;
	float Age = 0.0f;
	float Duration = 0.7f;

	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> FireSpriteMat;
	UPROPERTY() TObjectPtr<UMaterialInterface> SmokeSpriteMat;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FireImpactVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FireTrailVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FrostImpactVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FrostTrailVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> GravityVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> GatherVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> CircleVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> RuneOrbitVfx;
};
