// Modular destructible building actor composed of independent structural sections:
// Foundation, Load-Bearing Walls, Wooden Beams, Glass Windows, and Roof.
// Destroying load-bearing supports cascades structural collapse to the roof while respecting
// regional destruction permissions and the global 60-fragment FIFO cap.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "EdenDestructibleStructure.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UEdenDestructibleComponent;

UCLASS()
class EDENTHREADANDASH_API AEdenDestructibleStructure : public AActor
{
	GENERATED_BODY()

public:
	AEdenDestructibleStructure();

	/** Applies environmental damage to the nearest intact modular part to Event.Origin. */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	FEdenEnvDamageResult DamageNearestSection(const FEdenEnvDamageEvent& Event);

	/** Restores all modular sections to full HP and visibility. */
	UFUNCTION(BlueprintCallable, Category = "Environment|Destruction")
	void RestoreAllSections();

	UFUNCTION(BlueprintPure, Category = "Environment|Destruction")
	int32 GetIntactSectionCount() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Environment|Destruction")
	TArray<TObjectPtr<UEdenDestructibleComponent>> AllSections;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Environment|Destruction")
	TObjectPtr<UEdenDestructibleComponent> RoofSection;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Environment|Destruction")
	TObjectPtr<UEdenDestructibleComponent> WindowSection;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment|Destruction")
	EEdenDestructionPolicyOverride StructurePolicyOverride = EEdenDestructionPolicyOverride::InheritFromRegion;

protected:
	virtual void BeginPlay() override;

private:
	UEdenDestructibleComponent* AddSection(
		const TCHAR* Name,
		const FVector& LocalPos,
		const FVector& Scale,
		EEdenEnvMaterial Material,
		float MaxHp,
		bool bLoadBearing,
		UMaterialInterface* MatOverride);

	UPROPERTY() TObjectPtr<UStaticMesh> BlockMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> StoneMat;
	UPROPERTY() TObjectPtr<UMaterialInterface> WoodMat;
};
