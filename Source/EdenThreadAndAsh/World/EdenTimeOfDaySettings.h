// Project settings for the day/night cycle: Project Settings > Game > Eden Time of Day (saved to Config/DefaultGame.ini).
// Every default below is used when the ini has no entry, so no config edit is needed.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EdenTimeOfDaySettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Eden Time of Day"))
class EDENTHREADANDASH_API UEdenTimeOfDaySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UEdenTimeOfDaySettings();
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Master switch. Command line -EdenNoTOD also turns it off (used for the A/B fps runs). */
	UPROPERTY(EditAnywhere, Config, Category = "Time") bool bEnabled = true;
	/** Only worlds whose map name starts with this get the cycle. */
	UPROPERTY(EditAnywhere, Config, Category = "Time") FString WorldNamePrefix = TEXT("Eden_World");
	/** One full day + night in real minutes (spec: 40). */
	UPROPERTY(EditAnywhere, Config, Category = "Time", meta = (ClampMin = "1.0")) float DayLengthMinutes = 40.f;
	/** Share of the cycle the sun is up (spec: 28 / 40 = 0.7; the other 12 min are night). */
	UPROPERTY(EditAnywhere, Config, Category = "Time", meta = (ClampMin = "0.2", ClampMax = "0.9")) float DayFraction = 0.7f;
	/** Clock hour at start: 6 = sunrise, 12 = noon, 18 = sunset, 0 = midnight. 8.1 reproduces the current static sun (32 deg up). */
	UPROPERTY(EditAnywhere, Config, Category = "Time", meta = (ClampMin = "0.0", ClampMax = "24.0")) float StartTimeHours = 8.1f;
	UPROPERTY(EditAnywhere, Config, Category = "Time") bool bPaused = false;

	// ---- sun / moon path ----
	UPROPERTY(EditAnywhere, Config, Category = "Path") float MaxSunElevationDeg = 60.f;
	UPROPERTY(EditAnywhere, Config, Category = "Path") float MaxMoonElevationDeg = 55.f;
	/** World yaw (deg) where the sun rises; it sets 180 deg further round. 81 + the 8.1 h start gives today's static sun azimuth (112). */
	UPROPERTY(EditAnywhere, Config, Category = "Path") float SunriseAzimuthDeg = 81.f;
	UPROPERTY(EditAnywhere, Config, Category = "Path") float MoonAzimuthOffsetDeg = 20.f;

	// ---- moon ----
	/** Lux, same scale as the level's sun (11.5 lux today). Real moon is ~1/400000; this is a gameplay value. */
	UPROPERTY(EditAnywhere, Config, Category = "Moon", meta = (ClampMin = "0.0")) float MoonIntensity = 0.7f;
	UPROPERTY(EditAnywhere, Config, Category = "Moon") FLinearColor MoonColor = FLinearColor(0.62f, 0.74f, 1.0f, 1.f);
	/** Brightness of the moon disc drawn by the sky atmosphere. */
	UPROPERTY(EditAnywhere, Config, Category = "Moon") float MoonDiskScale = 3.0f;

	// ---- night look (blend targets; the day values are read from the level's own actors at start) ----
	/** Sky light intensity at night, times the level's value (1.45 today). The sky light is already real-time captured, so this only lifts the floor. */
	UPROPERTY(EditAnywhere, Config, Category = "Night") float NightSkyLightScale = 1.8f;
	UPROPERTY(EditAnywhere, Config, Category = "Night") FLinearColor NightSkyLightTint = FLinearColor(0.55f, 0.70f, 1.0f, 1.f);
	/** Multiplies the sky light's lower hemisphere colour (0.22,0.36,0.45 today) at night. */
	UPROPERTY(EditAnywhere, Config, Category = "Night") float NightLowerHemisphereScale = 0.35f;
	/** Fog colour at night (day value 0.42,0.66,0.92 is a bright blue that would glow in the dark). */
	UPROPERTY(EditAnywhere, Config, Category = "Night") FLinearColor NightFogInscattering = FLinearColor(0.025f, 0.04f, 0.09f, 1.f);
	UPROPERTY(EditAnywhere, Config, Category = "Night") FLinearColor NightFogDirectional = FLinearColor(0.03f, 0.05f, 0.11f, 1.f);
	UPROPERTY(EditAnywhere, Config, Category = "Night") float NightFogDensityScale = 1.0f;
	/** EV added to the level's exposure compensation (+0.15 today) at full night. Negative = darker than auto exposure would make it. */
	UPROPERTY(EditAnywhere, Config, Category = "Night") float NightExposureBiasEV = -2.0f;
	/** EV added around sunrise / sunset (peaks when the sun is on the horizon). */
	UPROPERTY(EditAnywhere, Config, Category = "Night") float TwilightExposureBiasEV = -0.3f;

	// ---- runtime ----
	/** How often the lights are updated (s). The sun moves ~0.1 deg/s, so 0.1 s is invisible and cheap. */
	UPROPERTY(EditAnywhere, Config, Category = "Runtime", meta = (ClampMin = "0.0")) float ApplyIntervalSeconds = 0.1f;
	/** Hide the sun while it is under the horizon and the moon while it is down, so only one directional shadow pass runs. */
	UPROPERTY(EditAnywhere, Config, Category = "Runtime") bool bHideInactiveLights = true;

	// ---- icon next to the minimap ----
	UPROPERTY(EditAnywhere, Config, Category = "Icon") bool bShowIcon = true;
	UPROPERTY(EditAnywhere, Config, Category = "Icon") float IconSize = 44.f;
	/** Icon sits LEFT of the minimap: right edge = screen right - (MinimapMargin + MinimapSize + IconGap), top = MinimapMargin. */
	UPROPERTY(EditAnywhere, Config, Category = "Icon") float MinimapMargin = 24.f;
	UPROPERTY(EditAnywhere, Config, Category = "Icon") float MinimapSize = 256.f;
	UPROPERTY(EditAnywhere, Config, Category = "Icon") float IconGap = 10.f;
};
