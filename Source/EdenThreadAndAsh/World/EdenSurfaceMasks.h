// Runtime surface masks (snow share, sand weight, snow depth) baked from Blender Builder's v1.4 masks.
// Data: Content/EdenData/EdenSurfaceMasks.bin, written by tools/eden_make_surface_masks.py. Plain C++ (no UObject), unit-testable without a world.
// A new snow_share_mask / sand_weight_mask drops in with no code change: re-run the tool, copy the .bin (tools/eden_v14_apply.sh masks).
// World: X east, Y south, cm, vertex centres 0..3,199,996.8 (landscape actor at XY 0,0). Samples are bilinear between grid cells, clamped at the edges.
#pragma once

#include "CoreMinimal.h"

class EDENTHREADANDASH_API FEdenSurfaceMasks
{
public:
	enum class ELayer : uint8 { SnowShare = 0, SandWeight = 1, SnowDepth = 2, Num = 3 };

	bool LoadFromFile(const FString& FilePath, FString& OutError);
	bool LoadFromBytes(const TArray<uint8>& Bytes, FString& OutError);
	bool IsValid() const { return GridN > 1 && HasLayer(ELayer::SnowShare); }
	bool HasLayer(ELayer Layer) const;

	/** 0..1 value of a layer at a world position (cm). Missing layer or no data = 0. */
	float Sample(ELayer Layer, double XCm, double YCm) const;
	float SampleSnowShare(double XCm, double YCm) const { return Sample(ELayer::SnowShare, XCm, YCm); }
	float SampleSandWeight(double XCm, double YCm) const { return Sample(ELayer::SandWeight, XCm, YCm); }
	float SampleSnowDepth(double XCm, double YCm) const { return Sample(ELayer::SnowDepth, XCm, YCm); }

	int32 GetGridN() const { return GridN; }
	double GetCellCm() const { return CellCm; }
	double GetWorldCm() const { return WorldCm; }

	/** Shared instance, loaded from DefaultPath() on first use (game thread). Never fails hard: IsValid() is false without data. */
	static const FEdenSurfaceMasks& Get();
	/** Reloads the shared instance from disk (console: Eden.ReloadSurfaceMasks). */
	static bool Reload(FString* OutError = nullptr);
	static FString DefaultPath();

private:
	struct FLayer
	{
		TArray<uint8> Data;      // GridN * GridN samples, row-major (row 0 = north / minY), little endian when 2 bytes
		int32 BytesPerSample = 0;
		float Scale = 0.0f;
	};
	float Fetch(const FLayer& L, int32 I, int32 J) const;

	int32 GridN = 0;
	double WorldCm = 0.0;
	double CellCm = 1.0;
	FLayer Layers[static_cast<int32>(ELayer::Num)];
};
