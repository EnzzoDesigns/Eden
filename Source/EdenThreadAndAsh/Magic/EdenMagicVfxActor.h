// Lightweight, 60 FPS-safe dramatic VFX burst actor (zero dynamic lights).
// Provides visible layered shockwaves, ground blast rings, advancing wind rings, frost rings, and slash arcs.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EdenMagicVfxActor.generated.h"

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

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> CoreMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RingMeshA;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RingMeshB;

	EEdenVfxPreset Preset = EEdenVfxPreset::FireboltBurst;
	FVector Dir = FVector::ForwardVector;
	float TargetRadiusCm = 300.0f;
	float Age = 0.0f;
	float Duration = 0.45f;
};
