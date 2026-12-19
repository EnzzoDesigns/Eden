// Shared data types for the Eden HUD: zone rows (DT_Zones), map POI rows (DT_MapPOI), minimap enums.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "EdenUITypes.generated.h"

/** Where the minimap image comes from. */
UENUM(BlueprintType)
enum class EEdenMinimapSource : uint8
{
	/** Pre-rendered whole-world texture, UV-panned in the material. No scene capture at all (cheapest). */
	StaticTexture,
	/** Top-down orthographic SceneCapture2D into a small render target, captured on a slow timer. */
	SceneCapture
};

/** How the minimap is oriented. */
UENUM(BlueprintType)
enum class EEdenMinimapOrientation : uint8
{
	/** North (world -Y) is always up; the player arrow rotates. Default, matches the concept. */
	NorthUp,
	/** The map rotates so the camera's forward is up; the compass ring turns with it. */
	RotateWithCamera
};

/**
 * One zone (row of DT_Zones). World convention (from the Eden heightmap import):
 * X = east, Y = south (image row 0 = north), Z up, landscape corner at (0,0).
 */
USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenZoneRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	FName ZoneId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	FText Subtitle;

	/** Zone centre in world cm (X, Y). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	FVector2D CentreCm = FVector2D::ZeroVector;

	/** 2D radius of the zone in cm (2.5 km for the Living Canopy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	float RadiusCm = 250000.f;

	/** Height of the cloud deck for this zone in world cm (Site A 56,000; Site S 25,000). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	float CloudDeckZCm = 56000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	FName MusicId;

	/** The title popup shows again only after the player has been out of the zone this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	float ReentryCooldownSeconds = 120.f;

	/** Optional quest line to show when entering (placeholder until a quest system exists). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Quest")
	FText QuestTitle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Quest")
	FText QuestObjective;

	/** Row name in DT_MapPOI that the objective marker points at (None = no marker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone|Quest")
	FName QuestObjectivePOI;

	/** Alternate-site rows (e.g. LivingCanopy_SiteS) stay in the table but are disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
	bool bEnabled = true;
};

/** One map pin (row of DT_MapPOI). */
USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenMapPOIRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "POI")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "POI")
	FVector WorldCm = FVector::ZeroVector;

	/** Optional icon; when empty the pin is a tinted dot (M_MinimapPin). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "POI")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "POI")
	FName ZoneId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "POI")
	FLinearColor Tint = FLinearColor(0.4f, 0.25f, 0.1f, 1.f);
};
