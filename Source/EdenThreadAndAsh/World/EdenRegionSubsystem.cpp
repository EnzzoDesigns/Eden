#include "World/EdenRegionSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UI/EdenUITypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogEdenRegion, Log, All);

bool UEdenRegionSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer)) { return false; }
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World || !World->IsGameWorld()) { return false; }
	const FString MapName = FPackageName::GetShortName(UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()));
	return MapName.StartsWith(WorldNamePrefix);   // ShouldCreateSubsystem runs on the CDO, so this is the class default
}

void UEdenRegionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Error;
	const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), DataFile);
	if (!Data.LoadFromFile(Path, Error))
	{
		UE_LOG(LogEdenRegion, Warning, TEXT("EdenRegion: not active (%s). Expected %s"), *Error, *Path);
		return;
	}
	LoadDataTablePositions();
	UE_LOG(LogEdenRegion, Log, TEXT("EdenRegion: loaded %s (grid %d, %d regions, %d places)"), *Path, Data.GetGridN(), Data.GetRegions().Num() - 1, Data.GetLocations().Num());
}

void UEdenRegionSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(SampleTimer); }
	Super::Deinitialize();
}

void UEdenRegionSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!Data.IsValid()) { return; }
	InWorld.GetTimerManager().SetTimer(SampleTimer, this, &UEdenRegionSubsystem::Sample, FMath::Max(0.05f, SampleIntervalSeconds), true, 0.1f);
}

void UEdenRegionSubsystem::LoadDataTablePositions()
{
	// DT_MapPOI stays the source of truth for pin positions; the json only carries the radii and a fallback position.
	const TSoftObjectPtr<UDataTable> TablePtr = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/UI/Minimap/DT_MapPOI.DT_MapPOI")));
	UDataTable* Table = TablePtr.LoadSynchronous();
	if (!Table || Table->GetRowStruct() != FEdenMapPOIRow::StaticStruct())
	{
		UE_LOG(LogEdenRegion, Warning, TEXT("EdenRegion: DT_MapPOI not usable, using the positions baked in the json"));
		return;
	}
	TMap<FName, FVector> Positions;
	for (const TPair<FName, uint8*>& It : Table->GetRowMap())
	{
		Positions.Add(It.Key, reinterpret_cast<const FEdenMapPOIRow*>(It.Value)->WorldCm);
	}
	Data.ApplyPoiPositions(Positions);
}

FEdenLocationState UEdenRegionSubsystem::MakeState(int32 RegionId, FName LocationKey) const
{
	FEdenLocationState S;
	if (const FEdenRegionDef* R = Data.GetRegion(RegionId); R && RegionId != 0)
	{
		S.RegionKey = R->Key;
		S.RegionName = R->Name;
	}
	if (!LocationKey.IsNone())
	{
		if (const FEdenLocationDef* L = Data.FindLocationByNameKey(LocationKey))
		{
			S.LocationKey = LocationKey;
			S.LocationName = L->Name;
		}
	}
	return S;
}

bool UEdenRegionSubsystem::QueryAt(const FVector& WorldCm, FEdenLocationState& OutState) const
{
	if (!Data.IsValid()) { return false; }
	const FEdenLocationDef* Place = Data.FindLocation(WorldCm.X, WorldCm.Y);
	OutState = MakeState(Data.SampleRegionId(WorldCm.X, WorldCm.Y), Place ? Place->NameKey : NAME_None);
	return true;
}

void UEdenRegionSubsystem::Sample()
{
	const UWorld* World = GetWorld();
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!World || !Pawn)
	{
		if (!bLoggedMissingPawn) { bLoggedMissingPawn = true; UE_LOG(LogEdenRegion, Log, TEXT("EdenRegion: waiting for the player pawn")); }
		return;
	}
	const FVector L = Pawn->GetActorLocation();
	const double Now = World->GetRealTimeSeconds();

	const int32 RegionId = Data.SampleRegionId(L.X, L.Y);
	const FName CurrentPlace = PlaceChannel.bHasCommitted ? PlaceChannel.Committed : FName(NAME_None);
	const FEdenLocationDef* Place = Data.FindLocation(L.X, L.Y, CurrentPlace, PlaceExitScale);

	const bool bRegionChanged = RegionChannel.Update(RegionId, Now, HysteresisSeconds);
	const bool bPlaceChanged = PlaceChannel.Update(Place ? Place->NameKey : FName(NAME_None), Now, HysteresisSeconds);
	if (!bRegionChanged && !bPlaceChanged) { return; }

	FEdenLocationState S = MakeState(RegionChannel.Committed, PlaceChannel.Committed);
	S.bRegionChanged = bRegionChanged;
	S.bLocationChanged = bPlaceChanged;
	CurrentState = S;
	UE_LOG(LogEdenRegion, Log, TEXT("EdenRegion: committed region='%s' place='%s' at (%.0f, %.0f) [raw region=%d place=%s]"),
		*S.RegionName.ToString(), *S.LocationName.ToString(), L.X, L.Y, RegionId, Place ? *Place->Name.ToString() : TEXT("-"));
	OnLocationChanged.Broadcast(S);
}

// ---- console: Eden.Region.Where [X Y]  (prints the instant lookup at the player or at a world X/Y in cm) ----
static void EdenRegionWhere(const TArray<FString>& Args, UWorld* World)
{
	UEdenRegionSubsystem* Sub = World ? World->GetSubsystem<UEdenRegionSubsystem>() : nullptr;
	if (!Sub || !Sub->IsActive()) { UE_LOG(LogEdenRegion, Warning, TEXT("Eden.Region.Where: subsystem not active in this world")); return; }
	FVector P = FVector::ZeroVector;
	if (Args.Num() >= 2) { P.X = FCString::Atod(*Args[0]); P.Y = FCString::Atod(*Args[1]); }
	else if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0)) { P = Pawn->GetActorLocation(); }
	FEdenLocationState S;
	Sub->QueryAt(P, S);
	const FEdenLocationState C = Sub->GetCurrentState();
	UE_LOG(LogEdenRegion, Log, TEXT("Eden.Region.Where (%.0f, %.0f): region='%s' (%s) place='%s' | shown now: '%s' / '%s'"),
		P.X, P.Y, *S.RegionName.ToString(), *S.RegionKey.ToString(), *S.LocationName.ToString(), *C.RegionName.ToString(), *C.LocationName.ToString());
}
static FAutoConsoleCommandWithWorldAndArgs GEdenRegionWhere(TEXT("Eden.Region.Where"),
	TEXT("Eden.Region.Where [X Y] - log the region / place at the player (or at world X Y in cm)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EdenRegionWhere));
