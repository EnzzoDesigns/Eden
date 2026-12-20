// Reusable environmental destruction component shared by Owl magic, Deer elemental weapons, and Slash abilities.
// Timer-driven (bCanEverTick = false), enforces MAX_FRAGMENTS = 60 via UEnzzoMagicPropSubsystem.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "EdenDestructibleComponent.generated.h"

class UPrimitiveComponent;
class UMaterialInstanceDynamic;
class UNiagaraSystem;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnEdenEnvDestroyed, AActor* /*Owner*/, const FEdenEnvDamageEvent& /*KillingEvent*/);

UCLASS(ClassGroup = (Environment), meta = (BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEdenDestructibleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEdenDestructibleComponent();

	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	FEdenEnvDamageResult ApplyEnvironmentalDamage(const FEdenEnvDamageEvent& Event);

	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	void ConfigureMaterial(EEdenEnvMaterial InMaterial, float InMaxHp, FIntVector InFragmentGrid, bool bInCanBeSliced = true);

	/** Optional restoration for test arenas / resets (re-enables visibility, collision, and full HP). */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	void Restore();

	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	bool IsDestroyed() const { return bDestroyed; }

	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	bool IsBurning() const { return bIsBurning; }

	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	bool IsFrozen() const { return bIsFrozen; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenEnvMaterial MaterialType = EEdenEnvMaterial::Wood;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction", meta = (ClampMin = "0.1"))
	float MaxHp = 2.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Environment|Destruction")
	float CurrentHp = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	FIntVector FragmentGrid = FIntVector(2, 1, 2);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	bool bCanBeSliced = true;

	/** If true, Restore() hides/disables rather than destroying the owner actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	bool bHideInsteadOfDestroy = false;

	/** Asset-level permission override (e.g. destructible barrel inside a Protected city, or quest shrine in Wilderness). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionPolicyOverride PolicyOverride = EEdenDestructionPolicyOverride::InheritFromRegion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionResetPolicy ResetPolicy = EEdenDestructionResetPolicy::PersistUntilReload;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	FName RegionId = NAME_None;

	/** True for structural foundations/walls/beams that support upper sections (e.g. roofs). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	bool bIsLoadBearing = false;

	/** Optional explicit primitive component (enables multi-part modular buildings on one Actor). */
	UPROPERTY(Transient)
	TWeakObjectPtr<UPrimitiveComponent> TargetPrimitive;

	/** Dependent upper components that collapse if their supports are destroyed. */
	TArray<TWeakObjectPtr<UEdenDestructibleComponent>> DependentComponents;

	/** Supporting components keeping this section upright; collapses when all supports are gone. */
	TArray<TWeakObjectPtr<UEdenDestructibleComponent>> SupportingComponents;

	void AddStructuralSupport(UEdenDestructibleComponent* SupportComp);
	void NotifySupportDestroyed(const FEdenEnvDamageEvent& CauseEvent);

	FOnEdenEnvDestroyed OnDestroyed;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Ignite(const FEdenEnvDamageEvent& SourceEvent);
	void BurnTick();
	void FreezeSurface(float DurationSec);
	void ThawSurface();
	void ConductElectricity(const FEdenEnvDamageEvent& SourceEvent);
	void SpawnFragmentsAndDestroy(const FEdenEnvDamageEvent& KillingEvent);
	void UpdateSurfaceVisuals();
	UPrimitiveComponent* ResolvePrimitive() const;

	bool bDestroyed = false;
	bool bIsBurning = false;
	bool bIsFrozen = false;
	float FrostBuildup = 0.0f;
	int32 BurnTicksLeft = 0;

	FTimerHandle BurnTimer;
	FTimerHandle ThawTimer;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CachedDynMat;

	UPROPERTY() TObjectPtr<UNiagaraSystem> FireImpactVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> FrostImpactVfx;
	UPROPERTY() TObjectPtr<UNiagaraSystem> GatherVfx;
};
