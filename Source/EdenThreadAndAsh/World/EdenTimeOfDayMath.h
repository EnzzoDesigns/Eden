// Pure sun/moon path + light-factor math for the Eden day/night cycle. No Unreal types, so it also builds in a plain
// C++ self-test (impl/selftest/tod_math_test.cpp). Used by UEdenTimeOfDaySubsystem, UEdenTimeOfDayWidget and Eden.TimeOfDay.* tests.
//
// Conventions: Phase 0..1 over one full cycle. Phase 0 = sunrise (sun on the horizon), the day is [0, DayFraction), the night the rest.
// Clock hours (display only): 6.0 = sunrise, 12.0 = noon, 18.0 = sunset, 0.0 = midnight. The day half is stretched to DayFraction of the
// cycle and the night half to the rest (40 min, 0.7 -> 28 min day / 12 min night).
// Azimuth = world yaw (deg) of the direction TO the body. Light rotation for a body is FRotator(-Elev, Az + 180, 0).
#pragma once

#include <cmath>

namespace EdenTOD
{
	constexpr float Pi = 3.14159265358979f;

	inline float Clamp01(float X) { return X < 0.f ? 0.f : (X > 1.f ? 1.f : X); }
	inline float Lerp(float A, float B, float T) { return A + (B - A) * T; }
	inline float SmoothStep(float A, float B, float X) { const float T = Clamp01((X - A) / (B - A)); return T * T * (3.f - 2.f * T); }

	struct FParams
	{
		float DayFraction = 0.7f;           // 28 / 40
		float MaxSunElevDeg = 60.f;         // noon
		float MaxMoonElevDeg = 55.f;        // midnight
		float SunriseAzimuthDeg = 81.f;     // sun comes up here and sets 180 deg further round
		float MoonAzimuthOffsetDeg = 20.f;  // moon path is shifted this much from the sun path
	};

	struct FSkyState
	{
		float Phase = 0.f;
		bool bIsDay = true;
		float SunElevDeg = 0.f, SunAzimuthDeg = 0.f;
		float MoonElevDeg = 0.f, MoonAzimuthDeg = 0.f;
		float DayAlpha = 1.f;       // 1 = full day look, 0 = full night look (sky light / fog / exposure blend)
		float TwilightAlpha = 0.f;  // 1 when the sun is on the horizon, 0 beyond ~14 deg
		float SunFactor = 1.f;      // multiplies the sun's intensity (0 below the horizon)
		float MoonFactor = 0.f;     // multiplies the moon's intensity
	};

	inline float WrapHours(float H) { H = std::fmod(H, 24.f); return H < 0.f ? H + 24.f : H; }

	inline float HoursToPhase(float Hours, float DayFraction)
	{
		const float H = WrapHours(Hours);
		if (H >= 6.f && H < 18.f) { return (H - 6.f) / 12.f * DayFraction; }
		const float N = (H >= 18.f) ? (H - 18.f) : (H + 6.f);   // 0..12 hours into the night
		return DayFraction + N / 12.f * (1.f - DayFraction);
	}

	inline float PhaseToHours(float Phase, float DayFraction)
	{
		Phase -= std::floor(Phase);
		if (Phase < DayFraction) { return 6.f + Phase / DayFraction * 12.f; }
		return WrapHours(18.f + (Phase - DayFraction) / (1.f - DayFraction) * 12.f);
	}

	inline FSkyState Evaluate(float Phase, const FParams& P)
	{
		FSkyState S;
		Phase -= std::floor(Phase);
		S.Phase = Phase;
		const float DF = P.DayFraction < 0.05f ? 0.05f : (P.DayFraction > 0.95f ? 0.95f : P.DayFraction);
		if (Phase < DF)
		{
			const float U = Phase / DF;
			S.bIsDay = true;
			S.SunElevDeg = P.MaxSunElevDeg * std::sin(Pi * U);
			S.SunAzimuthDeg = P.SunriseAzimuthDeg + 180.f * U;
			S.MoonElevDeg = -P.MaxMoonElevDeg * std::sin(Pi * U);           // under the world during the day
			S.MoonAzimuthDeg = P.SunriseAzimuthDeg + P.MoonAzimuthOffsetDeg + 180.f + 180.f * U;
		}
		else
		{
			const float V = (Phase - DF) / (1.f - DF);
			S.bIsDay = false;
			S.SunElevDeg = -P.MaxSunElevDeg * std::sin(Pi * V);
			S.SunAzimuthDeg = P.SunriseAzimuthDeg + 180.f + 180.f * V;
			S.MoonElevDeg = P.MaxMoonElevDeg * std::sin(Pi * V);
			S.MoonAzimuthDeg = P.SunriseAzimuthDeg + P.MoonAzimuthOffsetDeg + 180.f * V;
		}
		const float E = S.SunElevDeg;
		S.DayAlpha = SmoothStep(-8.f, 10.f, E);
		S.TwilightAlpha = 1.f - SmoothStep(0.f, 14.f, std::fabs(E));
		S.SunFactor = SmoothStep(-4.f, 3.f, E);
		S.MoonFactor = SmoothStep(0.f, 8.f, S.MoonElevDeg) * (1.f - SmoothStep(-4.f, 6.f, E));
		return S;
	}
}
