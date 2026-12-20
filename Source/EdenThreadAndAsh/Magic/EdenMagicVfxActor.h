// Small Magic-inspired layered Niagara + translucent fire/smoke/glow VFX actor (zero dynamic lights, zero opaque blockouts).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EdenMagicVfxActor.generated.h"

class UNiagaraSystem;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;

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

	/** Cached Small Magic-style unlit translucent glowing runic circle material (HDR tintable, zero disk hitch after first load). */
	static UMaterialInstanceDynamic* CreateRunicCircleMaterial(UObject* Outer, const FString& TextureFileName, const FLinearColor& HdrTint);

protected:
	virtual void Tick(float DeltaTime) override;

private:
	void InitPreset(EEdenVfxPreset InPreset, const FVector& InDir, float InRadiusCm, const FLinearColor& InColor);
	void SpawnTranslucentPlumes(UMaterialInterface* Mat, int32 Count, float SpreadCm, float ScaleMin, float ScaleMax, float RiseSpeed);
	void SpawnRunicDisc(const FString& TexFile, const FVector& LocalOffset, const FRotator& LocalRot, float StartScale, float EndScale, float SpinDegPerSec, const FLinearColor& HdrTint);
	void SpawnRisingRuneRing(int32 Count, float RingRadiusCm, float RiseSpeed, const FLinearColor& HdrTint);

	struct FPlumeState
	{
		TObjectPtr<UStaticMeshComponent> Comp;
		FVector Velocity;
		float StartScale;
		float EndScale;
	};

	struct FRunicDiscState
	{
		TObjectPtr<UStaticMeshComponent> Comp;
		TObjectPtr<UMaterialInstanceDynamic> Mid;
		FLinearColor BaseTint;
		float StartScale = 1.f;
		float EndScale = 2.f;
		float SpinDegPerSec = 45.f;
		float RiseSpeed = 0.f;
		bool bBillboard = false;
	};

	TArray<FPlumeState> Plumes;
	TArray<FRunicDiscState> RunicDiscs;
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
