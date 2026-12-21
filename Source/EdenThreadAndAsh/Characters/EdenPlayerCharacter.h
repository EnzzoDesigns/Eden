#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "EdenPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputMappingContext;
class UInputAction;
class UWorldPartitionStreamingSourceComponent;
class AEdenArrowProjectile;
class AEdenBossCharacter;
class UMaterialInterface;
class UMaterialParameterCollection;
class UDecalComponent;
class UEnzzoMagicComponent;
class UEdenDeerCombatComponent;

UCLASS()
class EDENTHREADANDASH_API AEdenPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEdenPlayerCharacter();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Keeps World Partition cells loaded around the player so the ground is present before movement starts. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World Partition")
	TObjectPtr<UWorldPartitionStreamingSourceComponent> TerrainStreamingSource;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic")
	TObjectPtr<UEnzzoMagicComponent> MagicComponent;

	/** Deer-only Weapon Mastery, Class Switching (Archer/Dagger/Sword), and 3 Slash abilities. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Deer")
	TObjectPtr<UEdenDeerCombatComponent> DeerCombatComponent;

	/** Magic is reserved for the Owl Mage hero (false on Deer Archer, true on AEdenOwlMageCharacter). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Magic")
	bool bCanUseMagic = false;

	// Stats
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Stats")
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float CurrentHealth = 100.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Stats")
	float MaxStamina = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	float CurrentStamina = 100.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Stats")
	float StaminaRegenRate = 15.0f;

	// Combat & Bow
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Bow")
	TSubclassOf<AEdenArrowProjectile> ArrowProjectileClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Bow")
	bool bIsAiming = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Bow")
	float ChargeTime = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Bow")
	float MaxChargeTime = 1.5f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Dodge")
	bool bIsDodging = false;

	/** High stamina cost per Blitz Dash / Zig-Zag Flash (28 = ~3 rapid flashes per full bar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "5.0"))
	float BlitzStaminaCost = 28.0f;

	// Input Actions
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FireBowAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AbilityXAction; // Spread Volley

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AbilityYAction; // Piercing Shot

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FinisherAction; // Finisher

	// Deep Snow & Snow Trail
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Snow")
	float MaxSnowSinkCm = 55.0f; // Waist-high cap (~55cm on 176cm character; never covers chest/head)

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Snow")
	float SnowTrailSpacingCm = 52.0f;

	/** Temporary prototype toggle: swaps character mesh to official UE5 Mannequin (Manny for Deer, Quinn for Owl). Set false to restore custom models. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Placeholder")
	bool bUseMannequinPlaceholder = true;

	UFUNCTION(BlueprintCallable, Category = "Character|Placeholder")
	void ApplyMannequinPlaceholderMesh(bool bOwlStyle);

	virtual float PlayAnimMontage(class UAnimMontage* AnimMontage, float InPlayRate = 1.f, FName StartSectionName = NAME_None) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Snow")
	float CurrentSnowSinkCm = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Snow")
	TObjectPtr<UMaterialInterface> SnowTrailDecalMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Snow")
	TObjectPtr<UMaterialParameterCollection> SnowMPC;

	// Snow only counts where the ground material actually shows mostly Frost Peaks snow (0..1 share of the biome blend).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SnowSurfaceMinShare = 0.5f;

	// Deep-snow slow debuff: max fraction of walk/run speed removed at DeepSnowSlowMaxDepthCm.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float DeepSnowMaxSlow = 0.35f;

	// No slow below this snow depth (cm).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0"))
	float DeepSnowSlowMinDepthCm = 16.0f;

	// Full DeepSnowMaxSlow at this snow depth (cm).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0"))
	float DeepSnowSlowMaxDepthCm = 55.0f;

	// v1.4 snow depth ramp over the snow_share_mask value: SnowDepthMinFraction of the depth at SnowSurfaceMinShare, full depth at SnowDepthFullShare.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SnowDepthFullShare = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SnowDepthMinFraction = 0.6f;

	// Sand slow (v1.4): fraction of walk/run speed removed at sand weight 1 (sand_weight_mask), only on the landscape itself.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float SandMaxSlow = 0.20f;

	// No sand slow below this sand weight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SandSlowMinWeight = 0.05f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sand")
	float CurrentSandWeight = 0.0f;

	void StartFireBow();
	void ReleaseFireBow();
	void PerformDodge();
	void HandleJumpPressed();
	void HandleJumpReleased();
	void HandleBlitzDashPressed();
	void HandleFaceXPressed();
	void HandleFaceXReleased();
	void HandleFaceYPressed();
	void HandleFaceYReleased();
	void CastAbilityX();
	void ReleaseAbilityX();
	void CastAbilityY();
	void ReleaseAbilityY();
	void TryFinisher();

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void ResetDodge();
	void EndBlitzGravityDip();
	FTimerHandle BlitzGravityTimerHandle;
	float SavedGravityScale = 1.0f;
	float SavedGroundFriction = 8.0f;
	FVector LastMoveInputDir = FVector::ZeroVector;
	bool bHoldingFaceX = false;
	bool bHoldingFaceY = false;
	double FaceXPressTime = 0.0;
	double FaceYPressTime = 0.0;

	// Zenitsu-style Zig-Zag Blitz Dash-Roll state
	int32 BlitzComboCount = 0;
	double LastBlitzTime = -10.0;
	bool bBlitzRolling = false;
	float BlitzRollElapsed = 0.0f;
	float BlitzRollDuration = 0.24f;
	float BlitzRollSign = 1.0f;
	FRotator BaseMeshRelRot = FRotator(0.f, -90.f, 0.f);

	void SpawnArrow(float DamageMultiplier, float SpeedMultiplier, float SpreadAngleDeg = 0.0f);
	void UpdateSnowAndTrail(float DeltaTime);
	float ComputeSnowDepthAt(const FVector& WorldPos, const FVector& FloorNormal, const AActor* FloorActor) const;
	float ComputeSandSlowAt(const FVector& WorldPos, const AActor* FloorActor, float* OutWeight = nullptr) const;

	FTimerHandle DodgeTimerHandle;
	bool bTerrainStreamingReady = false;

	FVector BaseMeshRelativeLocation = FVector::ZeroVector;
	bool bCapturedBaseMeshLocation = false;
	FVector LastSnowTrailLocation = FVector::ZeroVector;
	bool bHasLastSnowTrail = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> SnowTrailDecalPool;
	int32 SnowTrailPoolIndex = 0;

	// Deep-snow slow state: eased slow fraction, plus the base walk speed we multiply (so bow-draw / sprint writes are never clobbered).
	float CurrentSnowSlow = 0.0f;
	float SnowBaseWalkSpeed = 0.0f;
	float SnowAppliedWalkSpeed = -1.0f;
};
