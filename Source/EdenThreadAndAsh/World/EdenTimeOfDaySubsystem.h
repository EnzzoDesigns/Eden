// World subsystem: the day/night cycle. NO level edit needed: at BeginPlay it finds the level's own DirectionalLight (sun), SkyLight,
// ExponentialHeightFog and PostProcessVolume, remembers their current values as the "day" look, spawns a transient moon light (never saved)
// and drives them from one clock. Only created in game / PIE worlds whose map starts with the settings' WorldNamePrefix, so the editor
// viewport and the saved map are never touched (PIE edits are on a duplicate world).
// Console: eden.tod.set <hours>, eden.tod.pause [0|1], eden.tod.length <minutes>, eden.tod.look <sun|moon|ahead>, eden.tod.dump
// Command line: -EdenTimeHours=12.5 (start time), -EdenTimeFreeze (don't advance), -EdenNoTOD (subsystem off = baseline run)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/EdenTimeOfDayMath.h"
#include "EdenTimeOfDaySubsystem.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class APostProcessVolume;
class UEdenTimeOfDayWidget;

/** Moon light holder. A plain actor (not an ADirectionalLight) so code that grabs "the first directional light" (AEdenCloudDeck) still gets the sun. Transient, spawned at runtime. */
UCLASS(NotPlaceable, Transient)
class EDENTHREADANDASH_API AEdenMoonLight : public AActor
{
	GENERATED_BODY()
public:
	AEdenMoonLight();
	UPROPERTY(VisibleAnywhere, Category = "Moon") TObjectPtr<UDirectionalLightComponent> Light;
};

/** For a future save system (none exists yet): store this, call ApplySaveState on load. */
USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenTimeOfDaySave
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadWrite, SaveGame, Category = "TimeOfDay") float Hours = 8.1f;
	UPROPERTY(BlueprintReadWrite, SaveGame, Category = "TimeOfDay") bool bPaused = false;
};

UCLASS()
class EDENTHREADANDASH_API UEdenTimeOfDaySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Clock hour 0..24 (6 = sunrise, 12 = noon, 18 = sunset). */
	UFUNCTION(BlueprintPure, Category = "Eden|TimeOfDay") float GetHours() const;
	UFUNCTION(BlueprintCallable, Category = "Eden|TimeOfDay") void SetHours(float Hours);
	UFUNCTION(BlueprintCallable, Category = "Eden|TimeOfDay") void SetPaused(bool bInPaused) { bPaused = bInPaused; }
	UFUNCTION(BlueprintPure, Category = "Eden|TimeOfDay") bool IsPaused() const { return bPaused; }
	UFUNCTION(BlueprintCallable, Category = "Eden|TimeOfDay") void SetDayLengthMinutes(float Minutes);
	UFUNCTION(BlueprintPure, Category = "Eden|TimeOfDay") float GetDayLengthMinutes() const { return DayLengthMinutes; }
	UFUNCTION(BlueprintPure, Category = "Eden|TimeOfDay") bool IsDay() const { return Cur.bIsDay; }
	UFUNCTION(BlueprintPure, Category = "Eden|TimeOfDay") FEdenTimeOfDaySave GetSaveState() const;
	UFUNCTION(BlueprintCallable, Category = "Eden|TimeOfDay") void ApplySaveState(const FEdenTimeOfDaySave& State);

	const EdenTOD::FSkyState& GetSkyState() const { return Cur; }
	bool IsActive() const { return bReady; }

	/** Console helpers (also usable from -EdenUICmds). */
	void LookAt(const FString& What);
	void DumpState() const;

private:
	struct FBaseline
	{
		float SunIntensity = 11.5f;
		float SkyIntensity = 1.45f;
		FLinearColor SkyColor = FLinearColor::White;
		FLinearColor SkyLower = FLinearColor(0.22f, 0.36f, 0.45f, 1.f);
		float FogDensity = 0.0014f;
		FLinearColor FogInscatter = FLinearColor(0.42f, 0.66f, 0.92f, 1.f);
		FLinearColor FogDirectional = FLinearColor(0.95f, 0.86f, 0.68f, 1.f);
		float ExposureBias = 0.15f;
	};

	bool FindActors(UWorld& World);
	void SpawnMoon(UWorld& World);
	void Apply();
	void EnsureWidget();
	EdenTOD::FParams MakeParams() const;

	UPROPERTY(Transient) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(Transient) TObjectPtr<AEdenMoonLight> MoonActor;
	UPROPERTY(Transient) TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY(Transient) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(Transient) TObjectPtr<APostProcessVolume> PostVolume;
	UPROPERTY(Transient) TObjectPtr<UEdenTimeOfDayWidget> Widget;

	FBaseline Base;
	EdenTOD::FSkyState Cur;
	float Phase = 0.f;
	float DayLengthMinutes = 40.f;
	float ApplyAccum = 0.f;
	float FindRetryAccum = 0.f;
	float FindGiveUpAccum = 0.f;
	bool bPaused = false;
	bool bReady = false;
	bool bGaveUp = false;
	bool bSunShown = true;
	bool bMoonShown = false;
	bool bSunShadow = true;
	bool bMoonShadow = false;
	bool bForceApply = true;
};
