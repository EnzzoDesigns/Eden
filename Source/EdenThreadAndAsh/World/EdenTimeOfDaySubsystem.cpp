#include "World/EdenTimeOfDaySubsystem.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "UI/EdenTimeOfDayWidget.h"
#include "World/EdenTimeOfDaySettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogEdenTOD, Log, All);

namespace
{
	FLinearColor LerpColor(const FLinearColor& A, const FLinearColor& B, float T) { return FLinearColor(A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T, 1.f); }
	UEdenTimeOfDaySubsystem* Get(UWorld* World) { return World ? World->GetSubsystem<UEdenTimeOfDaySubsystem>() : nullptr; }
}

// ---------------------------------------------------------------- moon actor
AEdenMoonLight::AEdenMoonLight()
{
	PrimaryActorTick.bCanEverTick = false;
	Light = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("MoonLight"));
	RootComponent = Light;
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensity(0.f);
	Light->bUseTemperature = false;
	Light->bAtmosphereSunLight = true;
	Light->AtmosphereSunLightIndex = 1;                 // index 0 is the level's sun
	Light->DynamicShadowCascades = 3;                   // same CSM setup as the sun (apply_eden_perf.py)
	Light->DynamicShadowDistanceMovableLight = 20000.f;
	Light->DynamicShadowDistanceStationaryLight = 20000.f;
	Light->SetCastShadows(false);
	Light->SetVisibility(false);
}

// ---------------------------------------------------------------- subsystem
bool UEdenTimeOfDaySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer)) { return false; }
	const UEdenTimeOfDaySettings* Settings = GetDefault<UEdenTimeOfDaySettings>();
	if (!Settings->bEnabled || FParse::Param(FCommandLine::Get(), TEXT("EdenNoTOD"))) { return false; }
	if (IsRunningCommandlet() || IsRunningDedicatedServer()) { return false; }
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World || !World->IsGameWorld()) { return false; }
	const FString MapName = FPackageName::GetShortName(UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()));
	return MapName.StartsWith(Settings->WorldNamePrefix);
}

void UEdenTimeOfDaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UEdenTimeOfDaySettings* S = GetDefault<UEdenTimeOfDaySettings>();
	DayLengthMinutes = S->DayLengthMinutes;
	FParse::Value(FCommandLine::Get(), TEXT("EdenDayMinutes="), DayLengthMinutes);
	DayLengthMinutes = FMath::Max(0.1f, DayLengthMinutes);
	float StartHours = S->StartTimeHours;
	FParse::Value(FCommandLine::Get(), TEXT("EdenTimeHours="), StartHours);
	Phase = EdenTOD::HoursToPhase(StartHours, S->DayFraction);
	bPaused = S->bPaused || FParse::Param(FCommandLine::Get(), TEXT("EdenTimeFreeze"));
}

void UEdenTimeOfDaySubsystem::Deinitialize()
{
	if (Widget) { Widget->RemoveFromParent(); Widget = nullptr; }
	if (MoonActor) { MoonActor->Destroy(); MoonActor = nullptr; }
	Super::Deinitialize();
}

TStatId UEdenTimeOfDaySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEdenTimeOfDaySubsystem, STATGROUP_Tickables);
}

EdenTOD::FParams UEdenTimeOfDaySubsystem::MakeParams() const
{
	const UEdenTimeOfDaySettings* S = GetDefault<UEdenTimeOfDaySettings>();
	EdenTOD::FParams P;
	P.DayFraction = S->DayFraction;
	P.MaxSunElevDeg = S->MaxSunElevationDeg;
	P.MaxMoonElevDeg = S->MaxMoonElevationDeg;
	P.SunriseAzimuthDeg = S->SunriseAzimuthDeg;
	P.MoonAzimuthOffsetDeg = S->MoonAzimuthOffsetDeg;
	return P;
}

bool UEdenTimeOfDaySubsystem::FindActors(UWorld& World)
{
	// Sun: the directional light that drives the sky atmosphere (index 0), else the first one.
	Sun = nullptr;
	for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
	{
		UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (!C) { continue; }
		const bool bAtmo0 = C->IsUsedAsAtmosphereSunLight() && C->AtmosphereSunLightIndex == 0;
		if (!Sun || bAtmo0) { Sun = C; if (bAtmo0) { break; } }
	}
	for (TActorIterator<ASkyLight> It(&World); It; ++It) { Sky = Cast<USkyLightComponent>(It->GetLightComponent()); if (Sky) { break; } }
	for (TActorIterator<AExponentialHeightFog> It(&World); It; ++It) { Fog = It->GetComponent(); if (Fog) { break; } }
	PostVolume = nullptr;
	for (TActorIterator<APostProcessVolume> It(&World); It; ++It)
	{
		if (It->bUnbound && (!PostVolume || It->Priority > PostVolume->Priority)) { PostVolume = *It; }
	}
	if (!Sun) { return false; }

	if (Sun->Mobility != EComponentMobility::Movable)
	{
		UE_LOG(LogEdenTOD, Error, TEXT("EdenTOD: sun light %s is not Movable; cycle disabled (set Mobility = Movable on the level's DirectionalLight)."), *Sun->GetOwner()->GetName());
		Sun = nullptr;
		return false;
	}

	// Remember today's look as the "day" values.
	Base.SunIntensity = Sun->Intensity;
	if (Sky)
	{
		Base.SkyIntensity = Sky->Intensity;
		Base.SkyColor = FLinearColor(Sky->LightColor);
		Base.SkyLower = Sky->LowerHemisphereColor;
		if (!Sky->bRealTimeCapture)
		{
			// Real-time capture is what keeps the ambient light smooth while the sun moves (no recapture pops). The level already has it on.
			UE_LOG(LogEdenTOD, Warning, TEXT("EdenTOD: SkyLight was not real-time captured; switching it on."));
			Sky->SetRealTimeCapture(true);
		}
	}
	if (Fog)
	{
		Base.FogDensity = Fog->FogDensity;
		Base.FogInscatter = Fog->FogInscatteringLuminance;
		Base.FogDirectional = Fog->DirectionalInscatteringLuminance;
	}
	if (PostVolume && PostVolume->Settings.bOverride_AutoExposureBias) { Base.ExposureBias = PostVolume->Settings.AutoExposureBias; }

	static const auto* CVarExtend = IConsoleManager::Get().FindTConsoleVariableDataInt(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
	UE_LOG(LogEdenTOD, Log, TEXT("EdenTOD: sun=%s (%.2f lux) sky=%s (%.2f, realtime=%d) fog=%s (%.5f) ppv=%s (bias %.2f) extendedLuminanceRange=%d"),
		*Sun->GetOwner()->GetName(), Base.SunIntensity,
		Sky ? *Sky->GetOwner()->GetName() : TEXT("none"), Base.SkyIntensity, Sky ? (int32)Sky->bRealTimeCapture : 0,
		Fog ? *Fog->GetOwner()->GetName() : TEXT("none"), Base.FogDensity,
		PostVolume ? *PostVolume->GetName() : TEXT("none"), Base.ExposureBias, CVarExtend ? CVarExtend->GetValueOnGameThread() : -1);
	return true;
}

void UEdenTimeOfDaySubsystem::SpawnMoon(UWorld& World)
{
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Name = TEXT("EdenMoonLight");
	MoonActor = World.SpawnActor<AEdenMoonLight>(AEdenMoonLight::StaticClass(), FTransform::Identity, Params);
	if (MoonActor && MoonActor->Light)
	{
		const UEdenTimeOfDaySettings* S = GetDefault<UEdenTimeOfDaySettings>();
		MoonActor->Light->SetLightColor(S->MoonColor);
		MoonActor->Light->SetAtmosphereSunDiskColorScale(FLinearColor(S->MoonDiskScale, S->MoonDiskScale, S->MoonDiskScale, 1.f));
	}
}

void UEdenTimeOfDaySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (FindActors(InWorld)) { SpawnMoon(InWorld); bReady = true; bForceApply = true; Apply(); }
	else { UE_LOG(LogEdenTOD, Log, TEXT("EdenTOD: no sun yet, will retry (World Partition may still be loading)")); }
}

void UEdenTimeOfDaySubsystem::Tick(float DeltaTime)
{
	CSV_SCOPED_TIMING_STAT_EXCLUSIVE(EdenTimeOfDay);
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World || bGaveUp) { return; }

	if (!bReady)
	{
		FindRetryAccum += DeltaTime; FindGiveUpAccum += DeltaTime;
		if (FindRetryAccum >= 1.f)
		{
			FindRetryAccum = 0.f;
			if (FindActors(*World)) { SpawnMoon(*World); bReady = true; bForceApply = true; }
			else if (FindGiveUpAccum > 30.f) { bGaveUp = true; UE_LOG(LogEdenTOD, Error, TEXT("EdenTOD: no usable DirectionalLight after 30 s; cycle off.")); }
		}
		if (!bReady) { return; }
	}

	if (!bPaused) { Phase += DeltaTime / (DayLengthMinutes * 60.f); Phase -= FMath::FloorToFloat(Phase); }
	ApplyAccum += DeltaTime;
	if (bForceApply || ApplyAccum >= GetDefault<UEdenTimeOfDaySettings>()->ApplyIntervalSeconds) { ApplyAccum = 0.f; Apply(); }
	if (!Widget) { EnsureWidget(); }
}

void UEdenTimeOfDaySubsystem::Apply()
{
	bForceApply = false;
	const UEdenTimeOfDaySettings* Cfg = GetDefault<UEdenTimeOfDaySettings>();
	const EdenTOD::FSkyState S = EdenTOD::Evaluate(Phase, MakeParams());
	Cur = S;
	const bool bHide = Cfg->bHideInactiveLights;

	// ---- sun
	if (Sun)
	{
		const bool bShow = !bHide || S.SunFactor > 0.003f;
		if (bShow != bSunShown) { Sun->SetVisibility(bShow); bSunShown = bShow; }
		if (bShow)
		{
			Sun->SetWorldRotation(FRotator(-S.SunElevDeg, S.SunAzimuthDeg + 180.f, 0.f));
			Sun->SetIntensity(Base.SunIntensity * S.SunFactor);
			const bool bShadow = S.SunElevDeg > (bSunShadow ? 0.5f : 2.f);   // hysteresis so the shadow pass doesn't flip back and forth
			if (bShadow != bSunShadow) { Sun->SetCastShadows(bShadow); bSunShadow = bShadow; }
		}
	}

	// ---- moon
	if (MoonActor && MoonActor->Light)
	{
		UDirectionalLightComponent* M = MoonActor->Light;
		const bool bShow = !bHide || S.MoonFactor > 0.003f;
		if (bShow != bMoonShown) { M->SetVisibility(bShow); bMoonShown = bShow; }
		if (bShow)
		{
			M->SetWorldRotation(FRotator(-S.MoonElevDeg, S.MoonAzimuthDeg + 180.f, 0.f));
			M->SetIntensity(Cfg->MoonIntensity * S.MoonFactor);
			const bool bShadow = S.MoonElevDeg > (bMoonShadow ? 3.f : 8.f) && S.SunFactor < 0.05f;   // one cascaded shadow pass at a time
			if (bShadow != bMoonShadow) { M->SetCastShadows(bShadow); bMoonShadow = bShadow; }
		}
	}

	// ---- sky light (real-time captured already; we only move its intensity / tint)
	if (Sky)
	{
		Sky->SetIntensity(Base.SkyIntensity * EdenTOD::Lerp(Cfg->NightSkyLightScale, 1.f, S.DayAlpha));
		Sky->SetLightColor(LerpColor(Base.SkyColor * Cfg->NightSkyLightTint, Base.SkyColor, S.DayAlpha));
		Sky->SetLowerHemisphereColor(Base.SkyLower * EdenTOD::Lerp(Cfg->NightLowerHemisphereScale, 1.f, S.DayAlpha));
	}

	// ---- fog
	if (Fog)
	{
		Fog->SetFogDensity(Base.FogDensity * EdenTOD::Lerp(Cfg->NightFogDensityScale, 1.f, S.DayAlpha));
		Fog->SetFogInscatteringColor(LerpColor(Cfg->NightFogInscattering, Base.FogInscatter, S.DayAlpha));
		Fog->SetDirectionalInscatteringColor(LerpColor(Cfg->NightFogDirectional, Base.FogDirectional, S.SunFactor));
	}

	// ---- exposure compensation (the level's unbound PostProcessVolume, bias only; min/max EV left alone)
	if (PostVolume)
	{
		PostVolume->Settings.bOverride_AutoExposureBias = true;
		PostVolume->Settings.AutoExposureBias = Base.ExposureBias
			+ EdenTOD::Lerp(Cfg->NightExposureBiasEV, 0.f, S.DayAlpha)
			+ Cfg->TwilightExposureBiasEV * S.TwilightAlpha;
	}
}

void UEdenTimeOfDaySubsystem::EnsureWidget()
{
	const UEdenTimeOfDaySettings* Cfg = GetDefault<UEdenTimeOfDaySettings>();
	if (!Cfg->bShowIcon) { return; }
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (!PC || !PC->IsLocalController()) { return; }
	Widget = CreateWidget<UEdenTimeOfDayWidget>(PC, UEdenTimeOfDayWidget::StaticClass());
	if (Widget) { Widget->AddToViewport(9); }   // HUD widgets use 10 / 20; the icon never covers them
}

float UEdenTimeOfDaySubsystem::GetHours() const { return EdenTOD::PhaseToHours(Phase, GetDefault<UEdenTimeOfDaySettings>()->DayFraction); }

void UEdenTimeOfDaySubsystem::SetHours(float Hours)
{
	Phase = EdenTOD::HoursToPhase(Hours, GetDefault<UEdenTimeOfDaySettings>()->DayFraction);
	bForceApply = true;
}

void UEdenTimeOfDaySubsystem::SetDayLengthMinutes(float Minutes) { DayLengthMinutes = FMath::Max(0.1f, Minutes); }

FEdenTimeOfDaySave UEdenTimeOfDaySubsystem::GetSaveState() const { FEdenTimeOfDaySave S; S.Hours = GetHours(); S.bPaused = bPaused; return S; }
void UEdenTimeOfDaySubsystem::ApplySaveState(const FEdenTimeOfDaySave& State) { SetHours(State.Hours); bPaused = State.bPaused; }

void UEdenTimeOfDaySubsystem::LookAt(const FString& What)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (!PC) { return; }
	const EdenTOD::FSkyState S = EdenTOD::Evaluate(Phase, MakeParams());
	if (What.Equals(TEXT("sun"), ESearchCase::IgnoreCase)) { PC->SetControlRotation(FRotator(FMath::Clamp(S.SunElevDeg * 0.6f, -5.f, 40.f), S.SunAzimuthDeg, 0.f)); }
	else if (What.Equals(TEXT("moon"), ESearchCase::IgnoreCase)) { PC->SetControlRotation(FRotator(FMath::Clamp(S.MoonElevDeg * 0.6f, -5.f, 40.f), S.MoonAzimuthDeg, 0.f)); }
	else { PC->SetControlRotation(FRotator(5.f, S.SunAzimuthDeg + 180.f, 0.f)); }   // away from the sun: lit scenery
}

void UEdenTimeOfDaySubsystem::DumpState() const
{
	const EdenTOD::FSkyState& S = Cur;
	UE_LOG(LogEdenTOD, Log, TEXT("EdenTOD: hours %.2f phase %.3f day=%d paused=%d len=%.1f min | sun elev %.1f az %.1f f=%.2f | moon elev %.1f az %.1f f=%.2f | dayAlpha %.2f twilight %.2f | sunShadow=%d moonShadow=%d exposureBias=%.2f"),
		GetHours(), Phase, S.bIsDay, bPaused, DayLengthMinutes, S.SunElevDeg, S.SunAzimuthDeg, S.SunFactor, S.MoonElevDeg, S.MoonAzimuthDeg, S.MoonFactor, S.DayAlpha, S.TwilightAlpha,
		bSunShadow, bMoonShadow, PostVolume ? PostVolume->Settings.AutoExposureBias : 0.f);
}

// ---------------------------------------------------------------- console
static FAutoConsoleCommandWithWorldAndArgs GEdenTodSet(TEXT("eden.tod.set"), TEXT("eden.tod.set <hours 0-24>  (6 sunrise, 12 noon, 18 sunset, 0 midnight)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEdenTimeOfDaySubsystem* T = Get(World)) { if (Args.Num() > 0) { T->SetHours(FCString::Atof(*Args[0])); } T->DumpState(); }
	}));
static FAutoConsoleCommandWithWorldAndArgs GEdenTodPause(TEXT("eden.tod.pause"), TEXT("eden.tod.pause [0|1]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEdenTimeOfDaySubsystem* T = Get(World)) { T->SetPaused(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !T->IsPaused()); }
	}));
static FAutoConsoleCommandWithWorldAndArgs GEdenTodLen(TEXT("eden.tod.length"), TEXT("eden.tod.length <minutes per full day>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEdenTimeOfDaySubsystem* T = Get(World)) { if (Args.Num() > 0) { T->SetDayLengthMinutes(FCString::Atof(*Args[0])); } }
	}));
static FAutoConsoleCommandWithWorldAndArgs GEdenTodLook(TEXT("eden.tod.look"), TEXT("eden.tod.look <sun|moon|ahead>  (turns the camera, for screenshots)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEdenTimeOfDaySubsystem* T = Get(World)) { T->LookAt(Args.Num() > 0 ? Args[0] : TEXT("ahead")); }
	}));
static FAutoConsoleCommandWithWorldAndArgs GEdenTodDump(TEXT("eden.tod.dump"), TEXT("eden.tod.dump  (logs the current sky state)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEdenTimeOfDaySubsystem* T = Get(World)) { T->DumpState(); }
	}));
