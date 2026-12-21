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
	ExplosionCharge,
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

	/** If true, runic circles stay alive & spinning indefinitely until caller calls Destroy(). */
	void SetHoldIndefinitely(bool bInHold);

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

	// Explosion fireball dome + sky-to-ground beam flash
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FireballSphere;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FireballMid;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FireballCoreSphere;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FireballCoreMid;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SkyBeamMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SkyBeamMid;
	float FireballMaxScale = 10.0f;

	EEdenVfxPreset Preset = EEdenVfxPreset::FireboltBurst;
	FVector Dir = FVector::ForwardVector;
	float TargetRadiusCm = 300.0f;
	float Age = 0.0f;
	float Duration = 0.7f;
	bool bHoldIndefinitely = false;

	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BasicShapeMat;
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

/** Pure physical jagged 3D lightning bolt streak for Zig-Zag Blitz (zero magic circles, zero dynamic lights). */
UCLASS()
class EDENTHREADANDASH_API AEdenLightningStreakActor : public AActor
{
	GENERATED_BODY()

public:
	AEdenLightningStreakActor();
	virtual void Tick(float DeltaTime) override;

	static AEdenLightningStreakActor* SpawnStreak(
		UWorld* World,
		const FVector& StartPos,
		const FVector& EndPos,
		float RealLifetimeSec = 0.80f,
		const FLinearColor& CoreColor = FLinearColor(16.0f, 15.0f, 12.0f, 1.0f),
		const FLinearColor& GlowColor = FLinearColor(12.0f, 8.8f, 1.0f, 1.0f));

	/** Spawns live crackling electricity radiating off the character's body (follows actor & re-jitters in real time). */
	static AEdenLightningStreakActor* SpawnBodyAuraArc(
		UWorld* World,
		AActor* FollowActor,
		float RealLifetimeSec = 0.22f,
		const FLinearColor& CoreColor = FLinearColor(18.0f, 17.0f, 14.0f, 1.0f),
		const FLinearColor& GlowColor = FLinearColor(14.0f, 9.5f, 1.2f, 1.0f));

private:
	void BuildBolt(const FVector& StartPos, const FVector& EndPos, const FLinearColor& CoreColor, const FLinearColor& GlowColor);
	void BuildBodyArc(AActor* FollowActor, const FLinearColor& CoreColor, const FLinearColor& GlowColor);

	float RealAge = 0.0f;
	float RealDuration = 0.80f;
	TWeakObjectPtr<AActor> AttachedTarget;
	FVector LocalArcOffset = FVector::ZeroVector;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> BoltMids;
	TArray<FLinearColor> BaseColors;
};
