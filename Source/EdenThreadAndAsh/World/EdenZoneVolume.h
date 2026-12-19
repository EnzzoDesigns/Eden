// Zone actor: reads one row of DT_Zones and shows the zone-name banner when the player enters the zone's
// 2D radius. Shown once per entry; shown again only after ReentryCooldownSeconds (120 s) out of the zone.
// Uses a 0.5 s timer + 2D distance instead of a physics overlap: no collision cost on a 2.5 km volume,
// and it works while World Partition streams the terrain. Placed by tools/eden_ui_05_place_canopy_v1_3.py.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UI/EdenUITypes.h"
#include "EdenZoneVolume.generated.h"

class USphereComponent;
class UDataTable;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEdenZoneEvent, FName, ZoneId);

UCLASS()
class EDENTHREADANDASH_API AEdenZoneVolume : public AActor
{
	GENERATED_BODY()

public:
	AEdenZoneVolume();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	TSoftObjectPtr<UDataTable> ZonesTable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	FName ZoneRowName = TEXT("LivingCanopy");

	/** Use the row's CentreCm instead of this actor's X/Y. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	bool bUseRowCentre = true;

	/** > 0 overrides the row radius (test levels). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	float RadiusOverrideCm = 0.f;

	/** Leaving needs RadiusCm * this, so standing on the border does not flicker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	float ExitRadiusScale = 1.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	float CheckIntervalSeconds = 0.5f;

	/** Optional zone outline in world cm (X, Y), 3+ points, any winding. When set it replaces the circle:
	    the player is inside when the 2D point is inside the polygon (Eden_World_v1_3: hull of the 8 Living Canopy areas). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Polygon")
	TArray<FVector2D> PolygonCm;

	/** Polygon zones: the player must be this far outside the outline before the zone counts as left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Polygon")
	float PolygonExitMarginCm = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	bool bApplyQuestOnEnter = true;

	UPROPERTY(BlueprintAssignable, Category = "Zone")
	FOnEdenZoneEvent OnZoneEntered;

	UPROPERTY(BlueprintAssignable, Category = "Zone")
	FOnEdenZoneEvent OnZoneExited;

	UFUNCTION(BlueprintPure, Category = "Zone")
	bool IsPlayerInside() const { return bInside; }

	UFUNCTION(BlueprintPure, Category = "Zone")
	bool GetZoneRow(FEdenZoneRow& OutRow) const;

	/** Editor-only visual of the radius (no collision). */
	UPROPERTY(VisibleAnywhere, Category = "Zone")
	TObjectPtr<USphereComponent> RadiusPreview;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void CheckPlayer();
	void HandleEnter();
	float GetRadius() const;
	FVector2D GetCentre() const;
	bool LoadRow();
	bool UsesPolygon() const { return PolygonCm.Num() >= 3; }
	bool IsInsidePolygon(const FVector2D& P) const;
	float DistanceToPolygonEdge(const FVector2D& P) const;

	FEdenZoneRow Row;
	bool bHasRow = false;
	bool bInside = false;
	bool bLoggedFirstCheck = false;
	bool bEverShown = false;
	double LastExitTime = -1.0e9;
	FTimerHandle CheckTimer;
};
