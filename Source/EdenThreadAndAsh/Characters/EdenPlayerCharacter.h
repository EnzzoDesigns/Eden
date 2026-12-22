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
class UEdenTargetingComponent;
class ACameraActor;

UENUM(BlueprintType)
enum class EEdenBlitzMode : uint8
{
	None,
	FreeTraversal,
	CombatHostile
};

UENUM(BlueprintType)
enum class EEdenBlitzState : uint8
{
	Idle,
	Charging,
	SlowMoInput,
	Executing
};

USTRUCT(BlueprintType)
struct FEdenZigZagBlitzHudState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EEdenBlitzState State = EEdenBlitzState::Idle;

	UPROPERTY(BlueprintReadOnly)
	EEdenBlitzMode Mode = EEdenBlitzMode::None;

	UPROPERTY(BlueprintReadOnly)
	float ChargeProgress = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	int32 RequiredSteps = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 CompletedSteps = 0;

	/** -1 = Left, +1 = Right for the current step the player must press. */
	UPROPERTY(BlueprintReadOnly)
	int32 ExpectedDirection = -1;

	UPROPERTY(BlueprintReadOnly)
	float SlowMoTimeRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	float SlowMoTimeMax = 1.0f;

	UPROPERTY(BlueprintReadOnly)
	float TargetDistanceCm = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	bool bHasEnemyTarget = false;

	UPROPERTY(BlueprintReadOnly)
	FVector TargetWorldLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly)
	FString TargetDisplayName;

	UPROPERTY(BlueprintReadOnly)
	bool bIsMovingStep = false;

	UPROPERTY(BlueprintReadOnly)
	float LowStaminaBannerRemaining = 0.0f;
};

UCLASS()
class EDENTHREADANDASH_API AEdenPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEdenPlayerCharacter();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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

	/** Reusable camera-based Universal Targeting component (Detected -> Selected -> Locked). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Targeting")
	TObjectPtr<UEdenTargetingComponent> TargetingComponent;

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

	/** High stamina cost per normal Blitz Dash (28 = ~3 rapid dashes per full bar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "5.0"))
	float BlitzStaminaCost = 28.0f;

	/** Heavy stamina cost for the Hold-B Slow-Motion Zig-Zag Blitz Finisher (60 = cannot be spammed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "20.0"))
	float ZigZagBlitzStaminaCost = 60.0f;

	/** Distance covered per Left/Right zig-zag step (~3.5 ft = 105 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "40.0"))
	float ZigZagStepDistanceCm = 105.0f;

	/** Tuned controller look sensitivity (prevents overshooting targets). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sensitivity", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float BaseLookYawScale = 0.48f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sensitivity", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float BaseLookPitchScale = 0.40f;

	/** Precision look sensitivity while aiming (LT / bow draw / charging). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sensitivity", meta = (ClampMin = "0.05", ClampMax = "1.5"))
	float AimLookYawScale = 0.24f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sensitivity", meta = (ClampMin = "0.05", ClampMax = "1.5"))
	float AimLookPitchScale = 0.20f;

	UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
	static int32 ComputeBlitzStepCount(float DistCm);

	/** Drives one Left (-1) or Right (+1) Zig-Zag Blitz step (used by gameplay input & automated loop tests). */
	bool TryAdvanceZigZagStep(int32 DirectionSign);

	/** Forces an immediate target scan & waypoint build for automated testing / live lock-on. */
	void FindZigZagBlitzTarget(FVector& OutTargetPos, TWeakObjectPtr<AActor>& OutTargetActor, float& OutDistCm) const;

	/** Runs one camera-based Universal Targeting query via TargetingComponent. */
	void QueryUniversalTarget(FVector& OutAimOrigin, FVector& OutAimDir) const;

	UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
	EEdenBlitzMode GetActiveBlitzMode() const { return ActiveBlitzMode; }

	UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
	FEdenZigZagBlitzHudState GetZigZagBlitzHudState() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
	bool IsZigZagBlitzSlowMoActive() const { return BlitzState == EEdenBlitzState::SlowMoInput; }

	UFUNCTION(BlueprintCallable, Category = "Combat|Dodge")
	void CancelZigZagBlitz();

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
	void HandleBlitzDashReleased();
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

	// Zenitsu-style Hold-B Slow-Motion Zig-Zag Blitz state (Dual-Mode: CombatHostile & FreeTraversal)
	int32 BlitzComboCount = 0;
	double LastBlitzTime = -10.0;
	EEdenBlitzState BlitzState = EEdenBlitzState::Idle;
	EEdenBlitzMode ActiveBlitzMode = EEdenBlitzMode::None;
	bool bHoldingBlitzButton = false;
	float BlitzHoldElapsed = 0.0f;
	float BlitzChargeElapsed = 0.0f;
	float SlowMoRealTimeRemaining = 0.0f;
	float SlowMoRealTimeMax = 3.0f;
	int32 ZigZagRequiredSteps = 0;
	int32 ZigZagCompletedSteps = 0;
	int32 ZigZagLastInputSide = 0; // -1 left, 0 neutral, +1 right
	float LowStaminaBannerRemaining = 0.0f;
	TWeakObjectPtr<AActor> ZigZagTargetActor;
	FVector ZigZagTargetLocation = FVector::ZeroVector;
	float ZigZagTargetDistanceCm = 0.0f;
	TArray<FVector> ZigZagWaypoints;
	int32 ZigZagWaypointIndex = 0;
	FVector ZigZagSegmentStart = FVector::ZeroVector;
	FVector ZigZagActiveTargetWp = FVector::ZeroVector;
	float ZigZagSegmentAlpha = 0.0f;
	bool bZigZagStepMoving = false;
	bool bPaidZigZagStamina = false;
	float ZigZagFinishBannerRemaining = 0.0f;
	float SavedCameraFOV = 90.0f;
	bool bSavedCameraFOV = false;
	bool bSavedCameraLag = false;
	float SavedCameraLagSpeed = 10.0f;
	bool bHasSavedCameraLag = false;
	FVector SavedCameraSocketOffset = FVector(0.f, 65.f, 25.f);
	float SavedCameraArmLength = 400.0f;
	bool bHasSavedCameraBoomPose = false;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> BlitzFixedCamera;
	FVector BlitzCamStartLoc = FVector::ZeroVector;
	FRotator BlitzCamStartRot = FRotator::ZeroRotator;
	FVector BlitzCamTargetLoc = FVector::ZeroVector;
	FRotator BlitzCamTargetRot = FRotator::ZeroRotator;
	float BlitzCamBlendAlpha = 1.0f;
	float SavedMinGlobalTimeDilation = 0.0001f;
	bool bSavedMinTimeDilation = false;
	bool bInBlitzCrouchPose = false;
	float BlitzArcSpawnAccum = 0.0f;

	void SetBlitzCrouchPose(bool bEnable, float LeanAngleDeg = 26.0f);
	void SetBlitzSpeedBlur(bool bEnable, float Intensity = 1.0f);
	void UpdateZigZagBlitz(float DeltaTime);
	void BuildZigZagWaypoints();
	void BeginZigZagSlowMo();
	void BeginZigZagExecution();
	void ExecuteZigZagFinisherStrike();
	void CompleteFreeBlitzArrival();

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
