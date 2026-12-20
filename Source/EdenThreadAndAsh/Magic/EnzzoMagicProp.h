// Movable and destructible Magic Lab props (crates, pillars, rocks, target dummy, fragments).
// Ported from Enzzo Magic Lab src/game/props.ts with lightweight grid-fragment destruction (MAX_FRAGMENTS = 60).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Magic/EnzzoMagicTypes.h"
#include "EnzzoMagicProp.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UEdenDestructibleComponent;

UENUM(BlueprintType)
enum class EEnzzoMagicPropKind : uint8
{
	Crate,
	Pillar,
	Rock,
	TargetDummy,
	Fragment,
	MetalCrate,
	IceBlock,
	FoliageCluster
};

UCLASS()
class EDENTHREADANDASH_API AEnzzoMagicProp : public AActor, public IEnzzoMagicPropInterface
{
	GENERATED_BODY()

public:
	AEnzzoMagicProp();

	/** Configures this prop as a Crate, Pillar, Rock, or TargetDummy using Magic Lab tuning. */
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Props")
	void ConfigurePreset(EEnzzoMagicPropKind InKind);

	/** Configures this actor as a spawned destruction fragment with exact grid cell dimensions. */
	void ConfigureFragment(
		const FVector& InSizeCm,
		const FLinearColor& InColor,
		float InMassKg,
		const FVector& InitialLinearVel,
		const FVector& ExplosionOrigin);

	/** Returns the grid subdivision (NX, NY, NZ) used when breaking a prop kind apart. */
	static FIntVector FragmentGridForKind(EEnzzoMagicPropKind Kind);

	// ---- IEnzzoMagicPropInterface ----
	virtual FString GetMagicPropLabel() const override { return PropLabel; }
	virtual FVector GetMagicPropHalfExtentsCm() const override { return HalfExtentsCm; }
	virtual FVector GetMagicPropCenterWorld() const override;
	virtual UPrimitiveComponent* GetMagicPropPhysicsPrimitive() const override;
	virtual bool IsMagicPropLiftable() const override { return true; }
	virtual bool ApplyMagicPropDamage(float Amount, const FVector& ExplosionOrigin) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MagicLab|Props")
	EEnzzoMagicPropKind PropKind = EEnzzoMagicPropKind::Crate;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MagicLab|Props")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Shared environmental destruction component (Wood/Stone/Metal/Ice/Earth/Foliage). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Environment|Destruction")
	TObjectPtr<UEdenDestructibleComponent> DestructibleComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Props")
	float CurrentHp = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Props")
	float MaxHp = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MagicLab|Props")
	bool bFragile = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MagicLab|Props")
	int32 AccumulatedDummyDamage = 0;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void BreakApart(const FVector& ExplosionOrigin);
	void UpdateDamageMaterial();

	FString PropLabel = TEXT("Crate");
	FVector HalfExtentsCm = FVector(55.0f, 55.0f, 55.0f);
	FLinearColor BaseColor = FLinearColor(0.71f, 0.50f, 0.25f, 1.0f);
	float FlashRemaining = 0.0f;
	bool bIsBroken = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
};
