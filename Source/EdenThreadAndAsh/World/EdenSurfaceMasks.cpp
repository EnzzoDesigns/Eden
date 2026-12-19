#include "World/EdenSurfaceMasks.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogEdenSurfaceMasks, Log, All);

namespace EdenSurfaceMasksPrivate
{
	static FEdenSurfaceMasks GInstance;
	static bool bGTried = false;

	template <typename T>
	static bool Read(const TArray<uint8>& B, int64& Pos, T& Out)
	{
		if (Pos + static_cast<int64>(sizeof(T)) > B.Num()) { return false; }
		FMemory::Memcpy(&Out, B.GetData() + Pos, sizeof(T));   // the file is little endian, like every platform UE ships on
		Pos += sizeof(T);
		return true;
	}
}

FString FEdenSurfaceMasks::DefaultPath()
{
	return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("EdenData/EdenSurfaceMasks.bin"));
}

bool FEdenSurfaceMasks::LoadFromFile(const FString& FilePath, FString& OutError)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FilePath)) { OutError = FString::Printf(TEXT("cannot read %s"), *FilePath); return false; }
	return LoadFromBytes(Bytes, OutError);
}

bool FEdenSurfaceMasks::LoadFromBytes(const TArray<uint8>& B, FString& OutError)
{
	using namespace EdenSurfaceMasksPrivate;
	*this = FEdenSurfaceMasks();
	int64 Pos = 0;
	char Magic[4];
	uint32 Version = 0, LayerCount = 0;
	int32 N = 0, SrcN = 0;
	double World = 0.0, Cell = 0.0;
	if (!Read(B, Pos, Magic) || FMemory::Memcmp(Magic, "EDSM", 4) != 0) { OutError = TEXT("not an EDSM file"); return false; }
	if (!Read(B, Pos, Version) || Version != 1) { OutError = FString::Printf(TEXT("unsupported version %u"), Version); return false; }
	if (!Read(B, Pos, N) || !Read(B, Pos, SrcN) || !Read(B, Pos, World) || !Read(B, Pos, Cell) || !Read(B, Pos, LayerCount)) { OutError = TEXT("truncated header"); return false; }
	if (N < 2 || N > 8192 || World <= 0.0 || Cell <= 0.0 || FMath::Abs(Cell * (N - 1) - World) > 1.0) { OutError = FString::Printf(TEXT("bad grid N=%d world=%.1f cell=%.3f"), N, World, Cell); return false; }
	const int64 Cells = static_cast<int64>(N) * N;
	for (uint32 L = 0; L < LayerCount; ++L)
	{
		char Name[17] = {};
		uint32 Bps = 0;
		float Scale = 0.0f;
		uint64 RawBytes = 0, ZBytes = 0;
		if (Pos + 16 > B.Num()) { OutError = TEXT("truncated layer header"); return false; }
		FMemory::Memcpy(Name, B.GetData() + Pos, 16); Pos += 16;
		if (!Read(B, Pos, Bps) || !Read(B, Pos, Scale) || !Read(B, Pos, RawBytes) || !Read(B, Pos, ZBytes)) { OutError = TEXT("truncated layer header"); return false; }
		if ((Bps != 1 && Bps != 2) || RawBytes != static_cast<uint64>(Cells * Bps) || Pos + static_cast<int64>(ZBytes) > B.Num()) { OutError = FString::Printf(TEXT("bad layer %s"), ANSI_TO_TCHAR(Name)); return false; }
		const FString LayerName = ANSI_TO_TCHAR(Name);
		int32 Slot = -1;
		if (LayerName == TEXT("snow_share")) { Slot = static_cast<int32>(ELayer::SnowShare); }
		else if (LayerName == TEXT("sand_weight")) { Slot = static_cast<int32>(ELayer::SandWeight); }
		else if (LayerName == TEXT("snow_depth")) { Slot = static_cast<int32>(ELayer::SnowDepth); }
		if (Slot >= 0)
		{
			FLayer& Out = Layers[Slot];
			Out.Data.SetNumUninitialized(static_cast<int32>(RawBytes));
			if (!FCompression::UncompressMemory(NAME_Zlib, Out.Data.GetData(), static_cast<int32>(RawBytes), B.GetData() + Pos, static_cast<int32>(ZBytes)))
			{
				OutError = FString::Printf(TEXT("zlib failed for layer %s"), *LayerName);
				*this = FEdenSurfaceMasks();
				return false;
			}
			Out.BytesPerSample = static_cast<int32>(Bps);
			Out.Scale = Scale;
		}
		Pos += static_cast<int64>(ZBytes);             // unknown layers are skipped (forward compatible)
	}
	GridN = N; WorldCm = World; CellCm = Cell;
	if (!HasLayer(ELayer::SnowShare)) { OutError = TEXT("no snow_share layer"); *this = FEdenSurfaceMasks(); return false; }
	return true;
}

bool FEdenSurfaceMasks::HasLayer(ELayer Layer) const
{
	const FLayer& L = Layers[static_cast<int32>(Layer)];
	return GridN > 1 && L.BytesPerSample > 0 && L.Data.Num() == GridN * GridN * L.BytesPerSample;
}

float FEdenSurfaceMasks::Fetch(const FLayer& L, int32 I, int32 J) const
{
	const int32 Idx = J * GridN + I;
	if (L.BytesPerSample == 2)
	{
		const uint8* P = L.Data.GetData() + Idx * 2;
		return static_cast<float>(static_cast<uint16>(P[0]) | (static_cast<uint16>(P[1]) << 8)) * L.Scale;
	}
	return static_cast<float>(L.Data[Idx]) * L.Scale;
}

float FEdenSurfaceMasks::Sample(ELayer Layer, double XCm, double YCm) const
{
	if (!HasLayer(Layer)) { return 0.0f; }
	const FLayer& L = Layers[static_cast<int32>(Layer)];
	const double U = FMath::Clamp(XCm / CellCm, 0.0, static_cast<double>(GridN - 1));
	const double V = FMath::Clamp(YCm / CellCm, 0.0, static_cast<double>(GridN - 1));
	const int32 I = FMath::Min(static_cast<int32>(U), GridN - 2);
	const int32 J = FMath::Min(static_cast<int32>(V), GridN - 2);
	const float FU = static_cast<float>(U - I);
	const float FV = static_cast<float>(V - J);
	const float Top = FMath::Lerp(Fetch(L, I, J), Fetch(L, I + 1, J), FU);
	const float Bot = FMath::Lerp(Fetch(L, I, J + 1), Fetch(L, I + 1, J + 1), FU);
	return FMath::Clamp(FMath::Lerp(Top, Bot, FV), 0.0f, 1.0f);
}

const FEdenSurfaceMasks& FEdenSurfaceMasks::Get()
{
	using namespace EdenSurfaceMasksPrivate;
	if (!bGTried) { Reload(); }
	return GInstance;
}

bool FEdenSurfaceMasks::Reload(FString* OutError)
{
	using namespace EdenSurfaceMasksPrivate;
	bGTried = true;
	FString Error;
	const FString Path = DefaultPath();
	FEdenSurfaceMasks Fresh;
	const bool bOk = Fresh.LoadFromFile(Path, Error);
	if (bOk)
	{
		GInstance = MoveTemp(Fresh);
		UE_LOG(LogEdenSurfaceMasks, Log, TEXT("EdenSurfaceMasks: loaded %s (grid %d, %.2f m cells, sand %d, depth %d)"), *Path, GInstance.GridN, GInstance.CellCm / 100.0,
			GInstance.HasLayer(ELayer::SandWeight) ? 1 : 0, GInstance.HasLayer(ELayer::SnowDepth) ? 1 : 0);
	}
	else
	{
		UE_LOG(LogEdenSurfaceMasks, Warning, TEXT("EdenSurfaceMasks: not loaded (%s) - no snow sink / snow slow / sand slow until the file exists"), *Error);
	}
	if (OutError) { *OutError = Error; }
	return bOk;
}

static FAutoConsoleCommand GEdenReloadSurfaceMasks(
	TEXT("Eden.ReloadSurfaceMasks"),
	TEXT("Reloads Content/EdenData/EdenSurfaceMasks.bin (snow share / sand weight / snow depth)."),
	FConsoleCommandDelegate::CreateLambda([]() { FEdenSurfaceMasks::Reload(); }));

static FAutoConsoleCommandWithWorld GEdenSurfaceProbe(
	TEXT("Eden.SurfaceProbe"),
	TEXT("Logs the snow share, sand weight and snow depth mask values under the local player."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn) { UE_LOG(LogEdenSurfaceMasks, Warning, TEXT("Eden.SurfaceProbe: no player pawn")); return; }
		const FVector P = Pawn->GetActorLocation();
		const FEdenSurfaceMasks& M = FEdenSurfaceMasks::Get();
		UE_LOG(LogEdenSurfaceMasks, Display, TEXT("EDEN_PROBE x=%.0f y=%.0f z=%.0f valid=%d snow=%.3f sand=%.3f depth=%.3f"), P.X, P.Y, P.Z, M.IsValid() ? 1 : 0,
			M.SampleSnowShare(P.X, P.Y), M.SampleSandWeight(P.X, P.Y), M.SampleSnowDepth(P.X, P.Y));
	}));
