// Automation tests for the day/night maths (no world, no rendering). Run (editor closed, headless):
//   UnrealEditor-Cmd <uproject> -ExecCmds="Automation RunTests Eden.TimeOfDay; Quit" -nullrhi -unattended -nosplash -nopause -stdout -FullStdOutLogOutput
#include "Misc/AutomationTest.h"
#include "World/EdenTimeOfDayMath.h"
#include "World/EdenTimeOfDaySettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenTodPathTest, "Eden.TimeOfDay.Path", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenTodPathTest::RunTest(const FString& Parameters)
{
	const UEdenTimeOfDaySettings* C = GetDefault<UEdenTimeOfDaySettings>();
	TestEqual(TEXT("cycle is 40 min"), C->DayLengthMinutes, 40.f);
	TestEqual(TEXT("28/40 day share"), C->DayFraction, 0.7f);
	EdenTOD::FParams P;
	P.DayFraction = C->DayFraction; P.MaxSunElevDeg = C->MaxSunElevationDeg; P.MaxMoonElevDeg = C->MaxMoonElevationDeg;
	P.SunriseAzimuthDeg = C->SunriseAzimuthDeg; P.MoonAzimuthOffsetDeg = C->MoonAzimuthOffsetDeg;

	const auto At = [&](float H) { return EdenTOD::Evaluate(EdenTOD::HoursToPhase(H, P.DayFraction), P); };
	TestNearlyEqual(TEXT("sunrise on horizon"), At(6.f).SunElevDeg, 0.f, 0.05f);
	TestNearlyEqual(TEXT("noon is highest"), At(12.f).SunElevDeg, P.MaxSunElevDeg, 0.05f);
	TestTrue(TEXT("sun hidden at midnight"), At(0.f).SunFactor < 0.001f);
	TestTrue(TEXT("moon lit at midnight"), At(0.f).MoonFactor > 0.99f && At(0.f).MoonElevDeg > 40.f);
	TestTrue(TEXT("moon off at noon"), At(12.f).MoonFactor < 0.001f);
	const EdenTOD::FSkyState Start = At(C->StartTimeHours);
	TestTrue(TEXT("start matches today's static sun (32 deg up, yaw 112)"), FMath::Abs(Start.SunElevDeg - 32.f) < 2.f && FMath::Abs(Start.SunAzimuthDeg - 112.f) < 3.f);
	// never fully dark: some light source or sky-light floor must exist at every minute of the cycle
	int32 Dark = 0;
	for (int32 i = 0; i < 2400; ++i) { const EdenTOD::FSkyState S = EdenTOD::Evaluate(i / 2400.f, P); if (S.SunFactor < 0.001f && S.MoonFactor < 0.05f) { ++Dark; } }
	TestEqual(TEXT("no second with neither sun nor moon"), Dark, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenTodClockTest, "Eden.TimeOfDay.Clock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenTodClockTest::RunTest(const FString& Parameters)
{
	for (float H = 0.f; H < 24.f; H += 0.37f)
	{
		TestNearlyEqual(*FString::Printf(TEXT("hours round trip %.2f"), H), EdenTOD::PhaseToHours(EdenTOD::HoursToPhase(H, 0.7f), 0.7f), H, 0.002f);
	}
	int32 DaySeconds = 0;
	EdenTOD::FParams P;
	for (int32 i = 0; i < 2400; ++i) { if (EdenTOD::Evaluate(i / 2400.f, P).bIsDay) { ++DaySeconds; } }
	TestEqual(TEXT("28 of 40 minutes are day"), DaySeconds, 1680);
	return true;
}

#endif
