// Placeable region volume defining destruction permissions (Protected, CosmeticOnly, PartialDestruction, FullDestruction)
// and reset policies (ResetOnLeave, ResetAfterTimer, PersistUntilReload, PermanentSave, QuestControlled).
// Compatible with World Partition and level streaming via automatic BeginPlay/EndPlay registration.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "EdenDestructionRegionVolume.generated.h"

class UBoxComponent;
class UPrimitiveComponent;

UCLASS()
class EDENTHREADANDASH_API AEdenDestructionRegionVolume : public AActor
{
	GENERATED_BODY()

public:
	AEdenDestructionRegionVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Environment|Destruction")
	TObjectPtr<UBoxComponent> Bounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	FName RegionId = TEXT("CustomRegion");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionPolicy Policy = EEdenDestructionPolicy::Protected;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionResetPolicy ResetPolicy = EEdenDestructionResetPolicy::ResetOnLeave;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction", meta = (ClampMin = "1.0"))
	float ResetDelaySec = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	int32 Priority = 50;

	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	bool ContainsWorldPoint(const FVector& WorldPoint) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};
