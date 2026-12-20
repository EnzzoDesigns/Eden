// Terrain & ground interaction actor spawned by UEdenDestructionManagerSubsystem::ApplyGroundImpact.
// In Protected/CosmeticOnly regions: renders a temporary cosmetic surface mark only.
// In FullDestruction regions: constructs 3D displaced crater rim / fractured earth chunks + scorch/frost surface.
// Zero Tick, zero dynamic lights (60 FPS safe).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "EdenGroundImpactActor.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UNiagaraSystem;

UCLASS()
class EDENTHREADANDASH_API AEdenGroundImpactActor : public AActor
{
	GENERATED_BODY()

public:
	AEdenGroundImpactActor();

	void ConfigureImpact(
		EEdenGroundImpactKind InKind,
		float InRadiusCm,
		bool bInDeformGeometry,
		FName InRegionId,
		EEdenDestructionResetPolicy InResetPolicy,
		float InLifetimeSec);

	FName GetRegionId() const { return RegionId; }
	EEdenDestructionResetPolicy GetResetPolicy() const { return ResetPolicy; }
	EEdenGroundImpactKind GetImpactKind() const { return Kind; }
	bool HasDisplacedGeometry() const { return bHasDisplacedGeometry; }

private:
	EEdenGroundImpactKind Kind = EEdenGroundImpactKind::FireScorch;
	FName RegionId = NAME_None;
	EEdenDestructionResetPolicy ResetPolicy = EEdenDestructionResetPolicy::ResetAfterTimer;
	bool bHasDisplacedGeometry = false;

	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> RockMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> RockMat;
	UPROPERTY() TObjectPtr<UMaterialInterface> FrostMat;
	UPROPERTY() TObjectPtr<UMaterialInterface> FireSpriteMat;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FireImpactVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FrostImpactVfx;
};
