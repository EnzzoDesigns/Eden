// Region + sub-location lookup for the HUD (plain C++, no UObject, so it is unit-testable without a world).
// Data: Content/EdenData/EdenRegions.json, baked by tools/eden_make_region_data.py from Blender Builder's regions.json,
// the Living Canopy layout, DT_MapPOI names/positions, lake / pass / siphon data. World: X east, Y south, cm, 0..3,199,996.8.
#pragma once

#include "CoreMinimal.h"

struct FEdenRegionDef
{
	int32 Id = 0;
	FName Key;
	FText Name;
	FString Kind;
};

struct FEdenLocationDef
{
	FName Id;
	FName NameKey;        // normalised display name; two entries with the same NameKey (DT pin + lake) count as one place
	FName DtRow;          // DT_MapPOI row this entry takes its position from (None = position baked in the json)
	FText Name;
	FString Kind;
	bool bPath = false;   // passes: polyline with RadiusCm = half width
	FVector2D Pos = FVector2D::ZeroVector;
	TArray<FVector2D> Path;
	double RadiusCm = 0.0;
};

struct FEdenRegionTestPoint
{
	FString Name;
	double X = 0.0;
	double Y = 0.0;
	int32 RegionId = 0;
	FString RegionKey;
};

class EDENTHREADANDASH_API FEdenRegionData
{
public:
	bool LoadFromFile(const FString& FilePath, FString& OutError);
	bool LoadFromJsonString(const FString& Json, FString& OutError);
	bool IsValid() const { return GridN > 0 && Grid.Num() == GridN * GridN; }

	/** Region id (index into GetRegions()) at a world position; 0 = none. Positions outside the world clamp to the edge cell. */
	int32 SampleRegionId(double XCm, double YCm) const;
	const FEdenRegionDef* GetRegion(int32 Id) const { return Regions.IsValidIndex(Id) ? &Regions[Id] : nullptr; }

	/** The most specific named place around the point (smallest radius wins). CurrentNameKey gets ExitScale x its radius (leave later than enter). */
	const FEdenLocationDef* FindLocation(double XCm, double YCm, FName CurrentNameKey = NAME_None, double ExitScale = 1.0) const;
	const FEdenLocationDef* FindLocationByNameKey(FName NameKey) const;

	/** Moves every location that has a DT_MapPOI row to that row's position (the table stays the source of truth for pins). */
	void ApplyPoiPositions(const TMap<FName, FVector>& RowPositionsCm);

	const TArray<FEdenRegionDef>& GetRegions() const { return Regions; }
	const TArray<FEdenLocationDef>& GetLocations() const { return Locations; }
	const TArray<FEdenRegionTestPoint>& GetTestPoints() const { return TestPoints; }
	int32 GetGridN() const { return GridN; }
	double GetCellCm() const { return CellCm; }

private:
	int32 GridN = 0;
	double WorldCm = 0.0;
	double CellCm = 1.0;
	TArray<uint8> Grid;
	TArray<FEdenRegionDef> Regions;      // indexed by Id
	TArray<FEdenLocationDef> Locations;
	TArray<FEdenRegionTestPoint> TestPoints;
};

/**
 * Debounce for one value (region id, location key): the first value commits at once, later changes commit only after
 * the new value has been seen continuously for HysteresisSeconds. Update() returns true when the committed value changed.
 */
template <typename T>
struct TEdenHysteresis
{
	T Committed{};
	T Pending{};
	bool bHasCommitted = false;
	bool bHasPending = false;
	double PendingSince = 0.0;

	void Reset() { bHasCommitted = false; bHasPending = false; }

	bool Update(const T& Candidate, double NowSeconds, double HysteresisSeconds)
	{
		if (!bHasCommitted) { Committed = Candidate; bHasCommitted = true; bHasPending = false; return true; }
		if (Candidate == Committed) { bHasPending = false; return false; }
		if (!bHasPending || !(Candidate == Pending)) { Pending = Candidate; bHasPending = true; PendingSince = NowSeconds; return false; }
		if (NowSeconds - PendingSince >= HysteresisSeconds) { Committed = Candidate; bHasPending = false; return true; }
		return false;
	}
};
