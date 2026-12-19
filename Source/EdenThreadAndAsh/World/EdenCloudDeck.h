// OPTIONAL fog-plane-only cloud deck (no volumetric clouds, works with Lumen off).
//
// Game Director decision (Dec 9 2026): Blender Builder owns the Living Canopy clouds, i.e. its 564 cloud cards and
// its 3 cloud layers. This actor therefore has NO cloud cards and NO far ring, and it is DISABLED BY DEFAULT
// (bDeckEnabled = false): it adds no visible geometry and starts no timer unless it is switched on on purpose.
//
// When enabled it draws up to 3 large translucent unlit planes with panning noise (M_CloudDeck / _Masked):
// depth fade where they meet pillars, radial edge fade, camera-below fade. Excluded from the minimap capture.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EdenCloudDeck.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UDataTable;

UCLASS()
class EDENTHREADANDASH_API AEdenCloudDeck : public AActor
{
	GENERATED_BODY()

public:
	AEdenCloudDeck();

	/** Off by default: Blender Builder's clouds are the ones used. Turn on only if its layers leave a gap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CloudDeck")
	bool bDeckEnabled = false;

	// ---- Data ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Data")
	TSoftObjectPtr<UDataTable> ZonesTable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Data")
	FName ZoneRowName = TEXT("LivingCanopy");

	/** At BeginPlay move to the row's centre (X,Y) and CloudDeckZCm. Turn off for test levels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Data")
	bool bUseRowValues = true;

	// ---- Assets ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Assets") TSoftObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Assets") TSoftObjectPtr<UMaterialInterface> DeckMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Assets") TSoftObjectPtr<UMaterialInterface> DeckMaterialMasked;

	/** Use the dithered Masked deck material (cheaper with TSR if translucency overdraws). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Assets") bool bUseMaskedFallback = false;

	// ---- Layers ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Layers") float PlaneSizeCm = 600000.f;
	/** Z offsets of layers 0/1/2 from the deck Z. Defaults match Blender Builder's cloud_deck.layers (-14 / 0 / +22 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Layers") FVector LayerZOffsetsCm = FVector(-1400.f, 0.f, 2200.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Layers") FVector LayerYawDeg = FVector(0.f, 37.f, -61.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Layers") FVector LayerOpacity = FVector(0.30f, 0.22f, 0.25f);

	// ---- Activation / scalability ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Perf") float ActivationRadiusCm = 600000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloudDeck|Perf") float ActivationCheckSeconds = 1.0f;

	UPROPERTY(VisibleAnywhere, Category = "CloudDeck") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "CloudDeck") TObjectPtr<UStaticMeshComponent> Layer0;
	UPROPERTY(VisibleAnywhere, Category = "CloudDeck") TObjectPtr<UStaticMeshComponent> Layer1;
	UPROPERTY(VisibleAnywhere, Category = "CloudDeck") TObjectPtr<UStaticMeshComponent> Layer2;

	/** Applies bDeckEnabled, layers and materials (called from OnConstruction and BeginPlay). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "CloudDeck")
	void RebuildDeck();

	UFUNCTION(BlueprintCallable, Category = "CloudDeck")
	void SetDeckEnabled(bool bEnabled);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void SetupLayer(UStaticMeshComponent* Layer, int32 Index, UStaticMesh* Mesh, UMaterialInterface* Mat);
	void UpdateSun();
	void CheckActivation();
	bool ReadRow(FVector2D& OutCentre, float& OutDeckZ) const;

	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> MIDs;
	FTimerHandle ActivationTimer;
	bool bLowQuality = false;
	bool bActive = true;
};
