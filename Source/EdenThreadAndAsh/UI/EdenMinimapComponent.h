// Minimap state and (optional) slow top-down scene capture. Lives on AEdenHUD.
// World convention: X = east, Y = south (north = -Y), matching the Eden heightmap import.
// Map screen frame: screen right = +X (east), screen down = +Y (south) when north-up.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UI/EdenUITypes.h"
#include "EdenMinimapComponent.generated.h"

class APawn;
class ASceneCapture2D;
class UTexture;
class UTexture2D;
class UTextureRenderTarget2D;
class UDataTable;

UCLASS(ClassGroup = (Eden), meta = (BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEdenMinimapComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEdenMinimapComponent();

	// ---- Source and orientation ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap")
	EEdenMinimapSource Source = EEdenMinimapSource::StaticTexture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap")
	EEdenMinimapOrientation Orientation = EEdenMinimapOrientation::NorthUp;

	/** If true the player arrow shows the camera's facing instead of the character's facing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap")
	bool bArrowFollowsCamera = false;

	/** Map widths (cm) for the zoom steps: 400 / 800 / 1,600 m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap")
	TArray<float> ZoomWidthsCm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap")
	int32 ZoomIndex = 1;

	// ---- Static texture mode ----
	/** Whole-world top-down texture. u = +X, v = +Y, covering WorldMapMinCm .. WorldMapMinCm + WorldMapSizeCm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Static")
	TSoftObjectPtr<UTexture2D> WorldMapTexture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Static")
	FVector2D WorldMapMinCm = FVector2D(0.0, 0.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Static")
	FVector2D WorldMapSizeCm = FVector2D(3200000.0, 3200000.0);

	// ---- Scene capture mode ----
	/** Optional asset RT; if empty one is created at runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	TSoftObjectPtr<UTextureRenderTarget2D> RenderTargetAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	int32 CaptureResolution = 512;

	/** Used when sg.ViewDistanceQuality <= 1 (Low/Medium). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	int32 LowSettingsResolution = 256;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	float CaptureIntervalSeconds = 0.25f;

	/** Re-capture only when the player moved this far (or the zoom changed, or ForcedRecaptureSeconds passed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	float RecaptureDistanceCm = 800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	float ForcedRecaptureSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	float CaptureHeightAbovePlayerCm = 20000.f;

	/** Acts as the far clip of the capture (spec: 40,000 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	float CaptureMaxViewDistanceCm = 40000.f;

	/** Actors with this tag are added to the capture's show-only list (besides landscape and water). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	FName ShowOnlyTag = TEXT("MinimapVisible");

	/** World Partition streams landscape proxies in and out, so the show-only list is rebuilt this often. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Capture")
	float ShowOnlyRefreshSeconds = 10.f;

	// ---- POIs ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|POI")
	TSoftObjectPtr<UDataTable> POITable;

	// ---- API ----
	UFUNCTION(BlueprintCallable, Category = "Minimap") void ZoomIn();
	UFUNCTION(BlueprintCallable, Category = "Minimap") void ZoomOut();
	UFUNCTION(BlueprintCallable, Category = "Minimap") void SetZoomIndex(int32 NewIndex);
	UFUNCTION(BlueprintCallable, Category = "Minimap") void ToggleOrientation();

	UFUNCTION(BlueprintPure, Category = "Minimap") float GetZoomWidthCm() const;

	/** The texture the map material should sample (static world map or the capture RT). */
	UFUNCTION(BlueprintPure, Category = "Minimap") UTexture* GetMapTexture() const;

	/** Material inputs: centre of the view in texture UV, size of the view window in UV, rotation in radians. */
	UFUNCTION(BlueprintPure, Category = "Minimap") void GetMapView(FVector2D& OutCenterUV, float& OutUVWindow, float& OutRotationRad) const;

	/** Clockwise screen rotation of the map in degrees (0 when north-up). */
	UFUNCTION(BlueprintPure, Category = "Minimap") float GetMapRotationDegrees() const;

	/** Clockwise screen angle of the player arrow in degrees (0 = pointing up). */
	UFUNCTION(BlueprintPure, Category = "Minimap") float GetArrowAngleDegrees() const;

	/**
	 * World location -> map position, normalized so 1.0 = the edge of the round map, already rotated.
	 * Returns true if inside the circle.
	 */
	UFUNCTION(BlueprintPure, Category = "Minimap") bool WorldToMinimap(const FVector& WorldCm, FVector2D& OutNormalized) const;

	UFUNCTION(BlueprintPure, Category = "Minimap") FVector GetViewCentre() const;

	/** Looks up a POI row's world location. */
	UFUNCTION(BlueprintPure, Category = "Minimap") bool FindPOILocation(FName RowName, FVector& OutWorldCm) const;

	/** All POI rows (loaded once). */
	const TArray<FEdenMapPOIRow>& GetPOIs() const { return CachedPOIs; }

	/** Bumped when the map texture object changes (widget rebinds its material parameter). */
	int32 GetTextureVersion() const { return TextureVersion; }

	UFUNCTION(BlueprintCallable, Category = "Minimap") void SetSource(EEdenMinimapSource NewSource);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	APawn* GetPawn() const;
	float GetCameraYaw() const;
	void LoadPOIs();
	void StartCapture();
	void StopCapture();
	void TickCapture();
	void RefreshShowOnlyList();

	UPROPERTY(Transient) TObjectPtr<UTexture2D> LoadedWorldMap;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> RenderTarget;
	UPROPERTY(Transient) TObjectPtr<ASceneCapture2D> CaptureActor;

	TArray<FEdenMapPOIRow> CachedPOIs;
	TMap<FName, FVector> POILocations;

	FTimerHandle CaptureTimer;
	FVector LastCaptureCentre = FVector(FLT_MAX);
	int32 LastCaptureZoom = -1;
	double LastCaptureTime = -1000.0;
	double LastShowOnlyRefresh = -1000.0;
	int32 TextureVersion = 0;
};
