#include "World/EdenRegionData.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	double DistanceToSegment(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const double LenSq = AB.SizeSquared();
		const double T = LenSq > UE_DOUBLE_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / LenSq, 0.0, 1.0) : 0.0;
		return FVector2D::Distance(P, A + AB * T);
	}

	double DistanceToPath(const FVector2D& P, const TArray<FVector2D>& Path)
	{
		if (Path.Num() == 0) { return TNumericLimits<double>::Max(); }
		if (Path.Num() == 1) { return FVector2D::Distance(P, Path[0]); }
		double Best = TNumericLimits<double>::Max();
		for (int32 i = 1; i < Path.Num(); ++i) { Best = FMath::Min(Best, DistanceToSegment(P, Path[i - 1], Path[i])); }
		return Best;
	}
}

bool FEdenRegionData::LoadFromFile(const FString& FilePath, FString& OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *FilePath))
	{
		OutError = FString::Printf(TEXT("cannot read %s"), *FilePath);
		return false;
	}
	return LoadFromJsonString(Json, OutError);
}

bool FEdenRegionData::LoadFromJsonString(const FString& Json, FString& OutError)
{
	GridN = 0; Grid.Reset(); Regions.Reset(); Locations.Reset(); TestPoints.Reset();

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = TEXT("json parse failed");
		return false;
	}

	const TSharedPtr<FJsonObject>* GridObj = nullptr;
	if (!Root->TryGetObjectField(TEXT("grid"), GridObj) || !GridObj) { OutError = TEXT("no grid"); return false; }
	const int32 N = static_cast<int32>((*GridObj)->GetNumberField(TEXT("n")));
	WorldCm = (*GridObj)->GetNumberField(TEXT("world_cm"));
	CellCm = (*GridObj)->GetNumberField(TEXT("cell_cm"));
	if (N <= 0 || N > 8192 || CellCm <= 0.0) { OutError = TEXT("bad grid"); return false; }

	// regions (array index == Id)
	int32 MaxId = 0;
	const TArray<TSharedPtr<FJsonValue>>& RegionVals = Root->GetArrayField(TEXT("regions"));
	for (const TSharedPtr<FJsonValue>& V : RegionVals) { MaxId = FMath::Max(MaxId, static_cast<int32>(V->AsObject()->GetNumberField(TEXT("id")))); }
	Regions.SetNum(MaxId + 1);
	for (const TSharedPtr<FJsonValue>& V : RegionVals)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FEdenRegionDef& R = Regions[static_cast<int32>(O->GetNumberField(TEXT("id")))];
		R.Id = static_cast<int32>(O->GetNumberField(TEXT("id")));
		R.Key = FName(*O->GetStringField(TEXT("key")));
		R.Name = FText::FromString(O->GetStringField(TEXT("name")));
		R.Kind = O->GetStringField(TEXT("kind"));
	}

	// run-length encoded id grid: (id u8, run u16 LE) repeated, row-major (row 0 = north / minY)
	TArray<uint8> Bytes;
	if (!FBase64::Decode(Root->GetStringField(TEXT("rle_b64")), Bytes)) { OutError = TEXT("rle base64 decode failed"); return false; }
	const int64 Total = static_cast<int64>(N) * N;
	Grid.SetNumUninitialized(static_cast<int32>(Total));
	int64 Pos = 0;
	for (int32 i = 0; i + 2 < Bytes.Num(); i += 3)
	{
		const int32 Len = static_cast<int32>(Bytes[i + 1]) | (static_cast<int32>(Bytes[i + 2]) << 8);
		if (Pos + Len > Total) { OutError = TEXT("rle overruns the grid"); Grid.Reset(); return false; }
		FMemory::Memset(Grid.GetData() + Pos, Bytes[i], Len);
		Pos += Len;
	}
	if (Pos != Total) { OutError = FString::Printf(TEXT("rle covers %lld of %lld cells"), Pos, Total); Grid.Reset(); return false; }
	GridN = N;

	// locations
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("locations")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FEdenLocationDef L;
		L.Id = FName(*O->GetStringField(TEXT("id")));
		L.NameKey = FName(*O->GetStringField(TEXT("nkey")));
		FString Row; O->TryGetStringField(TEXT("dt_row"), Row);
		L.DtRow = Row.IsEmpty() ? NAME_None : FName(*Row);
		L.Name = FText::FromString(O->GetStringField(TEXT("name")));
		L.Kind = O->GetStringField(TEXT("kind"));
		L.RadiusCm = O->GetNumberField(TEXT("radius_cm"));
		L.bPath = O->GetStringField(TEXT("type")) == TEXT("path");
		if (L.bPath)
		{
			for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("pts")))
			{
				const TArray<TSharedPtr<FJsonValue>>& XY = P->AsArray();
				if (XY.Num() >= 2) { L.Path.Add(FVector2D(XY[0]->AsNumber(), XY[1]->AsNumber())); }
			}
		}
		else
		{
			L.Pos = FVector2D(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("y")));
		}
		Locations.Add(MoveTemp(L));
	}

	// expected samples written by the generator (the automation test compares the C++ lookup with them)
	const TArray<TSharedPtr<FJsonValue>>* TestVals = nullptr;
	if (Root->TryGetArrayField(TEXT("test_points"), TestVals) && TestVals)
	{
		for (const TSharedPtr<FJsonValue>& V : *TestVals)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FEdenRegionTestPoint T;
			T.Name = O->GetStringField(TEXT("name"));
			T.X = O->GetNumberField(TEXT("x"));
			T.Y = O->GetNumberField(TEXT("y"));
			T.RegionId = static_cast<int32>(O->GetNumberField(TEXT("region_id")));
			T.RegionKey = O->GetStringField(TEXT("region_key"));
			TestPoints.Add(MoveTemp(T));
		}
	}
	return true;
}

int32 FEdenRegionData::SampleRegionId(double XCm, double YCm) const
{
	if (!IsValid()) { return 0; }
	const int32 CX = FMath::Clamp(static_cast<int32>(FMath::FloorToDouble(XCm / CellCm)), 0, GridN - 1);
	const int32 CY = FMath::Clamp(static_cast<int32>(FMath::FloorToDouble(YCm / CellCm)), 0, GridN - 1);
	return Grid[CY * GridN + CX];
}

const FEdenLocationDef* FEdenRegionData::FindLocation(double XCm, double YCm, FName CurrentNameKey, double ExitScale) const
{
	const FVector2D P(XCm, YCm);
	const FEdenLocationDef* Best = nullptr;
	double BestRadius = TNumericLimits<double>::Max();
	double BestDist = TNumericLimits<double>::Max();
	for (const FEdenLocationDef& L : Locations)
	{
		const double D = L.bPath ? DistanceToPath(P, L.Path) : FVector2D::Distance(P, L.Pos);
		const double Reach = L.RadiusCm * ((CurrentNameKey != NAME_None && L.NameKey == CurrentNameKey) ? ExitScale : 1.0);
		if (D > Reach) { continue; }
		if (L.RadiusCm < BestRadius - 1.0 || (FMath::Abs(L.RadiusCm - BestRadius) <= 1.0 && D < BestDist))
		{
			Best = &L; BestRadius = L.RadiusCm; BestDist = D;
		}
	}
	return Best;
}

const FEdenLocationDef* FEdenRegionData::FindLocationByNameKey(FName NameKey) const
{
	for (const FEdenLocationDef& L : Locations) { if (L.NameKey == NameKey) { return &L; } }
	return nullptr;
}

void FEdenRegionData::ApplyPoiPositions(const TMap<FName, FVector>& RowPositionsCm)
{
	for (FEdenLocationDef& L : Locations)
	{
		if (L.DtRow.IsNone() || L.bPath) { continue; }
		if (const FVector* Found = RowPositionsCm.Find(L.DtRow)) { L.Pos = FVector2D(Found->X, Found->Y); }
	}
}
