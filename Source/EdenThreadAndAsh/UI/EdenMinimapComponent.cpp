#include "UI/EdenMinimapComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/DataTable.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Scalability.h"
#include "TimerManager.h"

namespace EdenMinimap
{
	// North is world -Y (heightmap row 0). A yaw of -90 points north.
	static constexpr float NorthYawDeg = -90.f;

	static FVector2D RotateCW(const FVector2D& V, float Radians)
	{
		// Clockwise on screen (screen Y points down).
		const float S = FMath::Sin(Radians), C = FMath::Cos(Radians);
		return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C);
	}
}

UEdenMinimapComponent::UEdenMinimapComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ZoomWidthsCm = { 40000.f, 80000.f, 160000.f };
	WorldMapTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Minimap/Textures/T_EdenWorldMap.T_EdenWorldMap")));
	RenderTargetAsset = TSoftObjectPtr<UTextureRenderTarget2D>(FSoftObjectPath(TEXT("/Game/UI/Minimap/RT_Minimap.RT_Minimap")));
	POITable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/UI/Minimap/DT_MapPOI.DT_MapPOI")));
}

void UEdenMinimapComponent::BeginPlay()
{
	Super::BeginPlay();
	LoadedWorldMap = WorldMapTexture.LoadSynchronous();
	LoadPOIs();
	if (Source == EEdenMinimapSource::SceneCapture || !LoadedWorldMap)
	{
		if (!LoadedWorldMap && Source == EEdenMinimapSource::StaticTexture)
		{
			UE_LOG(LogTemp, Warning, TEXT("EdenMinimap: world map texture missing (%s); falling back to SceneCapture."), *WorldMapTexture.ToString());
			Source = EEdenMinimapSource::SceneCapture;
		}
		StartCapture();
	}
	++TextureVersion;
}

void UEdenMinimapComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopCapture();
	Super::EndPlay(EndPlayReason);
}

void UEdenMinimapComponent::LoadPOIs()
{
	CachedPOIs.Reset();
	POILocations.Reset();
	if (UDataTable* Table = POITable.LoadSynchronous())
	{
		if (Table->GetRowStruct() == FEdenMapPOIRow::StaticStruct())
		{
			for (const TPair<FName, uint8*>& It : Table->GetRowMap())
			{
				const FEdenMapPOIRow* Row = reinterpret_cast<const FEdenMapPOIRow*>(It.Value);
				CachedPOIs.Add(*Row);
				POILocations.Add(It.Key, Row->WorldCm);
			}
		}
	}
}

bool UEdenMinimapComponent::FindPOILocation(FName RowName, FVector& OutWorldCm) const
{
	if (const FVector* Found = POILocations.Find(RowName))
	{
		OutWorldCm = *Found;
		return true;
	}
	return false;
}

APawn* UEdenMinimapComponent::GetPawn() const
{
	if (const AHUD* HUD = Cast<AHUD>(GetOwner()))
	{
		if (HUD->PlayerOwner) { return HUD->PlayerOwner->GetPawn(); }
	}
	if (const UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController()) { return PC->GetPawn(); }
	}
	return nullptr;
}

float UEdenMinimapComponent::GetCameraYaw() const
{
	const AHUD* HUD = Cast<AHUD>(GetOwner());
	const APlayerController* PC = HUD ? HUD->PlayerOwner.Get() : (GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr);
	if (PC && PC->PlayerCameraManager) { return PC->PlayerCameraManager->GetCameraRotation().Yaw; }
	if (PC) { return PC->GetControlRotation().Yaw; }
	return EdenMinimap::NorthYawDeg;
}

FVector UEdenMinimapComponent::GetViewCentre() const
{
	if (const APawn* Pawn = GetPawn()) { return Pawn->GetActorLocation(); }
	const AHUD* HUD = Cast<AHUD>(GetOwner());
	if (HUD && HUD->PlayerOwner && HUD->PlayerOwner->PlayerCameraManager) { return HUD->PlayerOwner->PlayerCameraManager->GetCameraLocation(); }
	return FVector::ZeroVector;
}

float UEdenMinimapComponent::GetZoomWidthCm() const
{
	if (ZoomWidthsCm.Num() == 0) { return 80000.f; }
	return ZoomWidthsCm[FMath::Clamp(ZoomIndex, 0, ZoomWidthsCm.Num() - 1)];
}

void UEdenMinimapComponent::ZoomIn() { SetZoomIndex(ZoomIndex - 1); }
void UEdenMinimapComponent::ZoomOut() { SetZoomIndex(ZoomIndex + 1); }

void UEdenMinimapComponent::SetZoomIndex(int32 NewIndex)
{
	ZoomIndex = FMath::Clamp(NewIndex, 0, FMath::Max(0, ZoomWidthsCm.Num() - 1));
	if (CaptureActor) { TickCapture(); } // zoom change forces a capture
}

void UEdenMinimapComponent::ToggleOrientation()
{
	Orientation = (Orientation == EEdenMinimapOrientation::NorthUp) ? EEdenMinimapOrientation::RotateWithCamera : EEdenMinimapOrientation::NorthUp;
}

void UEdenMinimapComponent::SetSource(EEdenMinimapSource NewSource)
{
	if (NewSource == Source) { return; }
	Source = NewSource;
	if (Source == EEdenMinimapSource::SceneCapture) { StartCapture(); } else { StopCapture(); }
	++TextureVersion;
}

UTexture* UEdenMinimapComponent::GetMapTexture() const
{
	if (Source == EEdenMinimapSource::SceneCapture && RenderTarget) { return RenderTarget; }
	return LoadedWorldMap;
}

float UEdenMinimapComponent::GetMapRotationDegrees() const
{
	if (Orientation == EEdenMinimapOrientation::RotateWithCamera)
	{
		return -(GetCameraYaw() - EdenMinimap::NorthYawDeg);
	}
	return 0.f;
}

float UEdenMinimapComponent::GetArrowAngleDegrees() const
{
	float Yaw = EdenMinimap::NorthYawDeg;
	if (bArrowFollowsCamera) { Yaw = GetCameraYaw(); }
	else if (const APawn* Pawn = GetPawn()) { Yaw = Pawn->GetActorRotation().Yaw; }
	return FRotator::NormalizeAxis((Yaw - EdenMinimap::NorthYawDeg) + GetMapRotationDegrees());
}

void UEdenMinimapComponent::GetMapView(FVector2D& OutCenterUV, float& OutUVWindow, float& OutRotationRad) const
{
	const FVector Centre = GetViewCentre();
	const float Width = GetZoomWidthCm();
	OutRotationRad = FMath::DegreesToRadians(GetMapRotationDegrees());

	if (Source == EEdenMinimapSource::SceneCapture && RenderTarget && LastCaptureCentre.X < FLT_MAX * 0.5f)
	{
		// The RT covers [LastCaptureCentre +/- Width/2]; offset by how far the player moved since that capture.
		const FVector2D Delta(Centre.X - LastCaptureCentre.X, Centre.Y - LastCaptureCentre.Y);
		OutCenterUV = FVector2D(0.5, 0.5) + Delta / Width;
		OutUVWindow = 1.f;
		return;
	}

	const FVector2D Size(FMath::Max(1.0, WorldMapSizeCm.X), FMath::Max(1.0, WorldMapSizeCm.Y));
	OutCenterUV = FVector2D((Centre.X - WorldMapMinCm.X) / Size.X, (Centre.Y - WorldMapMinCm.Y) / Size.Y);
	OutUVWindow = Width / Size.X; // square world assumed (32 x 32 km)
}

bool UEdenMinimapComponent::WorldToMinimap(const FVector& WorldCm, FVector2D& OutNormalized) const
{
	const FVector Centre = GetViewCentre();
	const float HalfWidth = GetZoomWidthCm() * 0.5f;
	const FVector2D Delta((WorldCm.X - Centre.X) / HalfWidth, (WorldCm.Y - Centre.Y) / HalfWidth);
	OutNormalized = EdenMinimap::RotateCW(Delta, FMath::DegreesToRadians(GetMapRotationDegrees()));
	return OutNormalized.SizeSquared() <= 1.f;
}

// ---------------- Scene capture ----------------

void UEdenMinimapComponent::StartCapture()
{
	UWorld* World = GetWorld();
	if (!World || CaptureActor) { return; }

	const Scalability::FQualityLevels Q = Scalability::GetQualityLevels();
	const int32 Res = (Q.ViewDistanceQuality <= 1) ? LowSettingsResolution : CaptureResolution;

	RenderTarget = RenderTargetAsset.LoadSynchronous();
	if (!RenderTarget)
	{
		RenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("RT_MinimapRuntime"));
		RenderTarget->RenderTargetFormat = RTF_RGBA8;
		RenderTarget->ClearColor = FLinearColor(0.86f, 0.78f, 0.62f, 1.f);
		RenderTarget->bAutoGenerateMips = false;
		RenderTarget->InitAutoFormat(Res, Res);
	}
	else if (RenderTarget->SizeX != Res)
	{
		RenderTarget->ResizeTarget(Res, Res);
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CaptureActor = World->SpawnActor<ASceneCapture2D>(ASceneCapture2D::StaticClass(), FTransform::Identity, Params);
	if (!CaptureActor) { return; }

	USceneCaptureComponent2D* Cap = CaptureActor->GetCaptureComponent2D();
	Cap->ProjectionType = ECameraProjectionMode::Orthographic;
	Cap->OrthoWidth = GetZoomWidthCm();
	Cap->TextureTarget = RenderTarget;
	Cap->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
	Cap->bCaptureEveryFrame = false;
	Cap->bCaptureOnMovement = false;
	Cap->bAlwaysPersistRenderingState = false;
	Cap->MaxViewDistanceOverride = CaptureMaxViewDistanceCm;
	Cap->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;

	FEngineShowFlags& SF = Cap->ShowFlags;
	SF.SetLighting(false);
	SF.SetFog(false);
	SF.SetAtmosphere(false);
	SF.SetVolumetricFog(false);
	SF.SetCloud(false);
	SF.SetPostProcessing(false);
	SF.SetAntiAliasing(false);
	SF.SetBloom(false);
	SF.SetMotionBlur(false);
	SF.SetTranslucency(false);
	SF.SetDecals(false);
	SF.SetParticles(false);
	SF.SetSkeletalMeshes(false);
	SF.SetDynamicShadows(false);
	SF.SetLandscape(true);
	SF.SetStaticMeshes(true);

	RefreshShowOnlyList();
	LastCaptureCentre = FVector(FLT_MAX);
	World->GetTimerManager().SetTimer(CaptureTimer, this, &UEdenMinimapComponent::TickCapture, FMath::Max(0.05f, CaptureIntervalSeconds), true, 0.f);
	++TextureVersion;
}

void UEdenMinimapComponent::StopCapture()
{
	if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(CaptureTimer); }
	if (CaptureActor) { CaptureActor->Destroy(); CaptureActor = nullptr; }
	LastCaptureCentre = FVector(FLT_MAX);
}

void UEdenMinimapComponent::RefreshShowOnlyList()
{
	if (!CaptureActor) { return; }
	USceneCaptureComponent2D* Cap = CaptureActor->GetCaptureComponent2D();
	Cap->ShowOnlyActors.Reset();

	// Resolved by path so the module does not need the Landscape / Water modules.
	static UClass* LandscapeProxyClass = FindObject<UClass>(nullptr, TEXT("/Script/Landscape.LandscapeProxy"));
	static UClass* WaterBodyClass = FindObject<UClass>(nullptr, TEXT("/Script/Water.WaterBody"));

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		const bool bLandscape = LandscapeProxyClass && A->IsA(LandscapeProxyClass);
		const bool bWater = WaterBodyClass && A->IsA(WaterBodyClass);
		if (bLandscape || bWater || (!ShowOnlyTag.IsNone() && A->ActorHasTag(ShowOnlyTag)))
		{
			Cap->ShowOnlyActors.Add(A);
		}
	}
	LastShowOnlyRefresh = GetWorld()->GetTimeSeconds();
}

void UEdenMinimapComponent::TickCapture()
{
	if (!CaptureActor) { return; }
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();

	if (Now - LastShowOnlyRefresh > ShowOnlyRefreshSeconds) { RefreshShowOnlyList(); }

	FVector Centre = GetViewCentre();
	// Snap to a 1 m grid to avoid shimmer.
	Centre.X = FMath::GridSnap(Centre.X, 100.0);
	Centre.Y = FMath::GridSnap(Centre.Y, 100.0);

	const bool bMoved = FVector::Dist2D(Centre, LastCaptureCentre) > RecaptureDistanceCm;
	const bool bZoom = LastCaptureZoom != ZoomIndex;
	const bool bForced = (Now - LastCaptureTime) > ForcedRecaptureSeconds;
	if (!bMoved && !bZoom && !bForced) { return; }

	USceneCaptureComponent2D* Cap = CaptureActor->GetCaptureComponent2D();
	Cap->OrthoWidth = GetZoomWidthCm();
	// Pitch -90 looks down; yaw = north so image-up is north (-Y) and image-right is east (+X).
	CaptureActor->SetActorLocationAndRotation(
		FVector(Centre.X, Centre.Y, Centre.Z + CaptureHeightAbovePlayerCm),
		FRotator(-90.f, EdenMinimap::NorthYawDeg, 0.f));
	Cap->CaptureScene();

	LastCaptureCentre = Centre;
	LastCaptureZoom = ZoomIndex;
	LastCaptureTime = Now;
}
