// World subsystem: tells the HUD which region / named place the player is in.
// Every SampleIntervalSeconds (0.25 s) it reads the player's X/Y, looks the region up in the baked region-ID grid and the
// named place (POI / oasis / pass / tower) by radius, debounces both with HysteresisSeconds (1.5 s) and broadcasts OnLocationChanged.
// Only created in game / PIE worlds whose map name starts with WorldNamePrefix ("Eden_World"). Data: Content/EdenData/EdenRegions.json.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/EdenRegionData.h"
#include "EdenRegionSubsystem.generated.h"

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenLocationState
{
	GENERATED_BODY()

	/** regions.json key, e.g. "suncrest", "living_canopy". None = no region (outside the data). */
	UPROPERTY(BlueprintReadOnly, Category = "Location") FName RegionKey;
	/** Line 1 under the minimap. */
	UPROPERTY(BlueprintReadOnly, Category = "Location") FText RegionName;
	UPROPERTY(BlueprintReadOnly, Category = "Location") FName LocationKey;
	/** Line 2 (smaller). Empty in the wilderness. */
	UPROPERTY(BlueprintReadOnly, Category = "Location") FText LocationName;
	/** Which line(s) changed in this broadcast (the widget fades only those). */
	UPROPERTY(BlueprintReadOnly, Category = "Location") bool bRegionChanged = false;
	UPROPERTY(BlueprintReadOnly, Category = "Location") bool bLocationChanged = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEdenLocationChanged, const FEdenLocationState&, State);

UCLASS()
class EDENTHREADANDASH_API UEdenRegionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Broadcast when line 1 and / or line 2 changed (also once right after the first sample). */
	UPROPERTY(BlueprintAssignable, Category = "Eden|Region")
	FOnEdenLocationChanged OnLocationChanged;

	/** The committed (debounced) state. */
	UFUNCTION(BlueprintPure, Category = "Eden|Region")
	FEdenLocationState GetCurrentState() const { return CurrentState; }

	/** Instant lookup at any world position, no debounce (tests, other systems). Returns false if the data failed to load. */
	UFUNCTION(BlueprintCallable, Category = "Eden|Region")
	bool QueryAt(const FVector& WorldCm, FEdenLocationState& OutState) const;

	UFUNCTION(BlueprintPure, Category = "Eden|Region")
	bool IsActive() const { return Data.IsValid(); }

	const FEdenRegionData& GetData() const { return Data; }

	/** Content-relative json path. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Eden|Region")
	FString DataFile = TEXT("EdenData/EdenRegions.json");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Eden|Region")
	FString WorldNamePrefix = TEXT("Eden_World");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Eden|Region")
	float SampleIntervalSeconds = 0.25f;

	/** A new region / place must hold this long before the label changes (no flicker on borders). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Eden|Region")
	float HysteresisSeconds = 1.5f;

	/** A named place is left at this x its radius (entered at 1.0 x). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Eden|Region")
	float PlaceExitScale = 1.15f;

private:
	void Sample();
	void LoadDataTablePositions();
	FEdenLocationState MakeState(int32 RegionId, FName LocationKey) const;

	FEdenRegionData Data;
	TEdenHysteresis<int32> RegionChannel;
	TEdenHysteresis<FName> PlaceChannel;
	FEdenLocationState CurrentState;
	FTimerHandle SampleTimer;
	bool bLoggedMissingPawn = false;
};
