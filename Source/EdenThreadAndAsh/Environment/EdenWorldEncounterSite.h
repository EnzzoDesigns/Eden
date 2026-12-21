// Reusable, terrain-snapped, fully destructible World Encounter Site (Enemy Camps, Caves, Dungeons).
// Every structure piece uses UEdenDestructibleComponent + real Eden_World_v1_3 / UndergroundRuins meshes
// and registers a FullDestruction + ResetOnLeave region so sites shatter dynamically and reset cleanly.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "EdenWorldEncounterSite.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UEdenDestructibleComponent;

UENUM(BlueprintType)
enum class EEdenEncounterSiteKind : uint8
{
	EnemyCamp,
	Cave,
	Dungeon
};

USTRUCT(BlueprintType)
struct EDENTHREADANDASH_API FEdenEncounterSiteDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Encounter")
	FName SiteId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Encounter")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Encounter")
	EEdenEncounterSiteKind Kind = EEdenEncounterSiteKind::EnemyCamp;

	/** World XY location (cm); Z is automatically snapped to terrain via downward trace on spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Encounter")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Encounter")
	float RegionRadiusCm = 2400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Encounter")
	bool bSpawned = false;
};

UCLASS()
class EDENTHREADANDASH_API AEdenWorldEncounterSite : public AActor
{
	GENERATED_BODY()

public:
	AEdenWorldEncounterSite();

	/** Builds the full destructible Enemy Camp, Cave, or Dungeon layout snapped to terrain around this actor. */
	UFUNCTION(BlueprintCallable, Category = "World|Encounter")
	void BuildSite(FName InSiteId, EEdenEncounterSiteKind InKind);

	UFUNCTION(BlueprintPure, Category = "World|Encounter")
	EEdenEncounterSiteKind GetSiteKind() const { return SiteKind; }

	UFUNCTION(BlueprintPure, Category = "World|Encounter")
	FName GetSiteId() const { return SiteId; }

	UFUNCTION(BlueprintPure, Category = "World|Encounter")
	int32 GetSpawnedPieceCount() const { return SpawnedActors.Num(); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FVector SnapToTerrain(const FVector& WorldPos, float ZOffset = 0.0f) const;
	AActor* SpawnDestructiblePiece(
		const TCHAR* MeshPath,
		const FVector& LocalOffset,
		const FRotator& LocalRot,
		const FVector& Scale,
		EEdenEnvMaterial Material,
		float MaxHp,
		FIntVector FragGrid,
		bool bSnapGround = true,
		float GroundZOffset = 0.0f);

	void BuildEnemyCamp();
	void BuildCave();
	void BuildDungeon();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World|Encounter", meta = (AllowPrivateAccess = "true"))
	FName SiteId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World|Encounter", meta = (AllowPrivateAccess = "true"))
	EEdenEncounterSiteKind SiteKind = EEdenEncounterSiteKind::EnemyCamp;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> SpawnedActors;
};
