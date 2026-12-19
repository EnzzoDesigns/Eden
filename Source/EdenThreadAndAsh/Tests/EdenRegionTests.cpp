// Automation tests for the region lookup. Run (editor closed, headless):
//   UnrealEditor-Cmd <uproject> -ExecCmds="Automation RunTests Eden.Regions; Quit" -nullrhi -unattended -nosplash -nopause -stdout -FullStdOutLogOutput
// They read Content/EdenData/EdenRegions.json and need no world.
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "World/EdenRegionData.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EdenRegionTests
{
	static bool Load(FEdenRegionData& Data, FAutomationTestBase& Test)
	{
		FString Error;
		const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("EdenData/EdenRegions.json"));
		const bool bOk = Data.LoadFromFile(Path, Error);
		Test.TestTrue(FString::Printf(TEXT("load %s (%s)"), *Path, *Error), bOk);
		return bOk;
	}

	static FString RegionKeyAt(const FEdenRegionData& D, double X, double Y)
	{
		const FEdenRegionDef* R = D.GetRegion(D.SampleRegionId(X, Y));
		return R ? R->Key.ToString() : FString();
	}
	static FString PlaceAt(const FEdenRegionData& D, double X, double Y)
	{
		const FEdenLocationDef* L = D.FindLocation(X, Y);
		return L ? L->Name.ToString() : FString();
	}
}

// 1. the file loads, has the expected shape
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenRegionDataTest, "Eden.Regions.Data", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenRegionDataTest::RunTest(const FString& Parameters)
{
	FEdenRegionData D;
	if (!EdenRegionTests::Load(D, *this)) { return false; }
	TestTrue(TEXT("grid is valid"), D.IsValid());
	TestEqual(TEXT("grid n"), D.GetGridN(), 2048);
	TestTrue(TEXT("at least 20 regions"), D.GetRegions().Num() - 1 >= 20);
	TestTrue(TEXT("at least 60 places"), D.GetLocations().Num() >= 60);
	for (const FEdenRegionDef& R : D.GetRegions()) { if (R.Id != 0) { TestFalse(FString::Printf(TEXT("region %d has a name"), R.Id), R.Name.IsEmpty()); } }
	for (const FEdenLocationDef& L : D.GetLocations()) { TestTrue(FString::Printf(TEXT("place %s has a radius"), *L.Id.ToString()), L.RadiusCm > 0.0); }
	return true;
}

// 2. the four known points (task spec) + every point the generator wrote into the json (python <-> C++ parity)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenRegionSamplePointsTest, "Eden.Regions.SamplePoints", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenRegionSamplePointsTest::RunTest(const FString& Parameters)
{
	FEdenRegionData D;
	if (!EdenRegionTests::Load(D, *this)) { return false; }
	struct FCase { const TCHAR* Name; double X, Y; const TCHAR* Region; const TCHAR* Place; };
	const FCase Cases[] = {
		{ TEXT("spawn"),          1384007.0, 1386292.0, TEXT("dawnbloom"), TEXT("Reclaimed Haven") },
		{ TEXT("Crescent Oasis"), 2248414.0, 1227947.0, TEXT("suncrest"),  TEXT("Crescent Oasis") },
		{ TEXT("frost core"),     1780000.0,  610000.0, TEXT("glacial"),   TEXT("Whiteveil Pass") },
		{ TEXT("Silver Oasis"),   2565114.0,  957239.0, TEXT("suncrest"),  TEXT("Silver Oasis") },
	};
	for (const FCase& C : Cases)
	{
		TestEqual(FString::Printf(TEXT("%s region"), C.Name), EdenRegionTests::RegionKeyAt(D, C.X, C.Y), FString(C.Region));
		TestEqual(FString::Printf(TEXT("%s place"), C.Name), EdenRegionTests::PlaceAt(D, C.X, C.Y), FString(C.Place));
	}
	TestTrue(TEXT("json carries test points"), D.GetTestPoints().Num() > 0);
	for (const FEdenRegionTestPoint& T : D.GetTestPoints())
	{
		TestEqual(FString::Printf(TEXT("parity %s"), *T.Name), D.SampleRegionId(T.X, T.Y), T.RegionId);
	}
	// outside the world clamps to the edge cell instead of crashing
	TestTrue(TEXT("far outside does not crash"), D.SampleRegionId(-5.0e6, 9.0e6) >= 0);
	return true;
}

// 3. hysteresis: first value commits at once, a 1.0 s blip never commits, a 2 s hold commits 1.5 s after the first sighting
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenRegionHysteresisTest, "Eden.Regions.Hysteresis", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenRegionHysteresisTest::RunTest(const FString& Parameters)
{
	{
		TEdenHysteresis<int32> H;
		TestTrue(TEXT("first value commits immediately"), H.Update(10, 0.0, 1.5));
		bool bAny = false;
		for (int32 i = 1; i <= 4; ++i) { bAny |= H.Update(11, 0.25 * i, 1.5); }   // 1.0 s on the other side
		for (int32 i = 5; i <= 8; ++i) { bAny |= H.Update(10, 0.25 * i, 1.5); }   // and back
		TestFalse(TEXT("1 s blip never commits"), bAny);
		TestEqual(TEXT("still the old value"), H.Committed, 10);
	}
	{
		TEdenHysteresis<int32> H;
		H.Update(10, 0.0, 1.5);
		int32 CommitSample = 0;
		for (int32 i = 1; i <= 8 && CommitSample == 0; ++i) { if (H.Update(11, 0.25 * i, 1.5)) { CommitSample = i; } }
		TestEqual(TEXT("commits at the 7th sample (1.5 s after the first sighting)"), CommitSample, 7);
		TestEqual(TEXT("new value"), H.Committed, 11);
	}
	{
		TEdenHysteresis<FName> H;   // places: A -> none must also be debounced
		H.Update(FName(TEXT("A")), 0.0, 1.5);
		TestFalse(TEXT("A -> none not at once"), H.Update(NAME_None, 0.25, 1.5));
		TestFalse(TEXT("A -> none not after 1 s"), H.Update(NAME_None, 1.25, 1.5));
		TestTrue(TEXT("A -> none after 1.5 s"), H.Update(NAME_None, 1.75, 1.5));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
