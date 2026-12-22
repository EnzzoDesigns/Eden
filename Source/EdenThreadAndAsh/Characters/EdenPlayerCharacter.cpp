#include "Characters/EdenPlayerCharacter.h"
#include "Characters/EdenTargetingComponent.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Weapons/EdenDeerCombatComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenDestructibleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Animation/AnimMontage.h"
#include "Misc/App.h"
#include "Input/EdenHaptics.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/WorldPartitionStreamingSourceComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Weapons/EdenArrowProjectile.h"
#include "Bosses/EdenBossCharacter.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimInstance.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "UObject/ConstructorHelpers.h"
#include "World/EdenSurfaceMasks.h"

AEdenPlayerCharacter::AEdenPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	TerrainStreamingSource = CreateDefaultSubobject<UWorldPartitionStreamingSourceComponent>(TEXT("TerrainStreamingSource"));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->SocketOffset = FVector(0.f, 65.f, 25.f); // Over-the-shoulder for archery

	if (GetMesh())
	{
		GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		GetMesh()->bReceivesDecals = false; // snow-trail decals must not paint the character body
	}

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	CurrentHealth = MaxHealth;
	CurrentStamina = MaxStamina;
	ArrowProjectileClass = AEdenArrowProjectile::StaticClass();
	MagicComponent = CreateDefaultSubobject<UEnzzoMagicComponent>(TEXT("EnzzoMagic"));
	DeerCombatComponent = CreateDefaultSubobject<UEdenDeerCombatComponent>(TEXT("DeerCombat"));
	TargetingComponent = CreateDefaultSubobject<UEdenTargetingComponent>(TEXT("TargetingComponent"));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SnowDecalFinder(TEXT("/Game/Maps/Eden_World_v1_3_Assets/FrostPeaks/M_SnowTrailDecal.M_SnowTrailDecal"));
	if (SnowDecalFinder.Succeeded())
	{
		SnowTrailDecalMaterial = SnowDecalFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> SnowMPCFinder(TEXT("/Game/Maps/Eden_World_v1_3_Assets/FrostPeaks/MPC_EdenSnow.MPC_EdenSnow"));
	if (SnowMPCFinder.Succeeded())
	{
		SnowMPC = SnowMPCFinder.Object;
	}
}

void AEdenPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Keep the pawn stationary while its streaming source loads the surrounding terrain.
	bTerrainStreamingReady = false;
	GetCharacterMovement()->SetMovementMode(MOVE_None);

	if (bUseMannequinPlaceholder)
	{
		ApplyMannequinPlaceholderMesh(bCanUseMagic);
	}

	if (USkeletalMeshComponent* CharMesh = GetMesh())
	{
		BaseMeshRelativeLocation = CharMesh->GetRelativeLocation();
		bCapturedBaseMeshLocation = true;
	}
	bHasLastSnowTrail = false;
	CurrentSnowSinkCm = 0.0f;

	// Keep snow-trail decals off the character body and the bow (BowMesh is a Blueprint component).
	if (USkeletalMeshComponent* DecalMesh = GetMesh())
	{
		DecalMesh->SetReceivesDecals(false);
	}
	TArray<UPrimitiveComponent*> PrimComps;
	GetComponents<UPrimitiveComponent>(PrimComps);
	for (UPrimitiveComponent* Prim : PrimComps)
	{
		if (Prim && Prim->GetName().Contains(TEXT("BowMesh")))
		{
			Prim->SetReceivesDecals(false);
		}
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
			if (MagicComponent && bCanUseMagic)
			{
				MagicComponent->AddMagicMappingContext(Subsystem);
			}
		}
	}
}

void AEdenPlayerCharacter::ApplyMannequinPlaceholderMesh(bool bOwlStyle)
{
	if (!bUseMannequinPlaceholder)
	{
		return;
	}
	USkeletalMeshComponent* CharMesh = GetMesh();
	if (!CharMesh)
	{
		return;
	}

	const TCHAR* MeshPath = bOwlStyle
		? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")
		: TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");

	if (USkeletalMesh* MannequinMesh = LoadObject<USkeletalMesh>(nullptr, MeshPath))
	{
		CharMesh->SetSkeletalMeshAsset(MannequinMesh);
		CharMesh->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
		CharMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		CharMesh->SetRelativeScale3D(FVector(1.f));
		BaseMeshRelativeLocation = CharMesh->GetRelativeLocation();
		bCapturedBaseMeshLocation = true;
	}

	if (UClass* AnimBPClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
	{
		CharMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		CharMesh->SetAnimInstanceClass(AnimBPClass);
	}
}

float AEdenPlayerCharacter::PlayAnimMontage(UAnimMontage* AnimMontage, float InPlayRate, FName StartSectionName)
{
	// Block incompatible DeerArcher/Blueprint montages from ever playing on the UE5 Mannequin (prevents limb distortion!)
	if (bUseMannequinPlaceholder && AnimMontage)
	{
		if (USkeletalMeshComponent* CharMesh = GetMesh())
		{
			if (USkeletalMesh* SkelMesh = CharMesh->GetSkeletalMeshAsset())
			{
				if (AnimMontage->GetSkeleton() != SkelMesh->GetSkeleton())
				{
					return 0.0f;
				}
			}
		}
	}
	return Super::PlayAnimMontage(AnimMontage, InPlayRate, StartSectionName);
}

void AEdenPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelZigZagBlitz();
	Super::EndPlay(EndPlayReason);
}

void AEdenPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bTerrainStreamingReady)
	{
		if (TerrainStreamingSource && TerrainStreamingSource->IsStreamingCompleted())
		{
			bTerrainStreamingReady = true;
			ConsumeMovementInputVector();
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		else
		{
			return;
		}
	}

	UpdateZigZagBlitz(DeltaTime);

	// Stamina regeneration (paused during dodge, charging, slow-mo, or executing blitz)
	if (!bIsDodging && BlitzState == EEdenBlitzState::Idle && CurrentStamina < MaxStamina)
	{
		CurrentStamina = FMath::Min(MaxStamina, CurrentStamina + (StaminaRegenRate * DeltaTime));
	}

	// Bow charging
	if (bIsAiming)
	{
		ChargeTime = FMath::Min(MaxChargeTime, ChargeTime + DeltaTime);
	}

	UpdateSnowAndTrail(DeltaTime);
}

void AEdenPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
		{
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AEdenPlayerCharacter::Move);
		}
		if (LookAction)
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AEdenPlayerCharacter::Look);
		}
		if (FireBowAction)
		{
			EnhancedInputComponent->BindAction(FireBowAction, ETriggerEvent::Started, this, &AEdenPlayerCharacter::StartFireBow);
			EnhancedInputComponent->BindAction(FireBowAction, ETriggerEvent::Completed, this, &AEdenPlayerCharacter::ReleaseFireBow);
		}
		if (DodgeAction)
		{
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &AEdenPlayerCharacter::HandleBlitzDashPressed);
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Completed, this, &AEdenPlayerCharacter::HandleBlitzDashReleased);
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Canceled, this, &AEdenPlayerCharacter::HandleBlitzDashReleased);
		}
		if (AbilityXAction)
		{
			EnhancedInputComponent->BindAction(AbilityXAction, ETriggerEvent::Started, this, &AEdenPlayerCharacter::CastAbilityX);
			EnhancedInputComponent->BindAction(AbilityXAction, ETriggerEvent::Completed, this, &AEdenPlayerCharacter::ReleaseAbilityX);
			EnhancedInputComponent->BindAction(AbilityXAction, ETriggerEvent::Canceled, this, &AEdenPlayerCharacter::ReleaseAbilityX);
		}
		if (AbilityYAction)
		{
			EnhancedInputComponent->BindAction(AbilityYAction, ETriggerEvent::Started, this, &AEdenPlayerCharacter::CastAbilityY);
			EnhancedInputComponent->BindAction(AbilityYAction, ETriggerEvent::Completed, this, &AEdenPlayerCharacter::ReleaseAbilityY);
			EnhancedInputComponent->BindAction(AbilityYAction, ETriggerEvent::Canceled, this, &AEdenPlayerCharacter::ReleaseAbilityY);
		}
		if (FinisherAction)
		{
			EnhancedInputComponent->BindAction(FinisherAction, ETriggerEvent::Started, this, &AEdenPlayerCharacter::TryFinisher);
		}
		if (MagicComponent)
		{
			MagicComponent->BindMagicInput(EnhancedInputComponent);
		}
	}

	// Direct gamepad & keyboard bindings:
	// A / Space = Jump ONLY | B = 360-degree Blitz Dash ONLY | X & Y = Hold-to-Charge -> Release-to-Attack
	if (PlayerInputComponent)
	{
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AEdenPlayerCharacter::HandleJumpPressed);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Released, this, &AEdenPlayerCharacter::HandleJumpReleased);
		PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AEdenPlayerCharacter::HandleJumpPressed);
		PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &AEdenPlayerCharacter::HandleJumpReleased);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AEdenPlayerCharacter::HandleBlitzDashPressed);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Released, this, &AEdenPlayerCharacter::HandleBlitzDashReleased);
		PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &AEdenPlayerCharacter::HandleBlitzDashPressed);
		PlayerInputComponent->BindKey(EKeys::C, IE_Released, this, &AEdenPlayerCharacter::HandleBlitzDashReleased);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AEdenPlayerCharacter::HandleFaceXPressed);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Released, this, &AEdenPlayerCharacter::HandleFaceXReleased);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AEdenPlayerCharacter::HandleFaceYPressed);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Released, this, &AEdenPlayerCharacter::HandleFaceYReleased);
	}
}

void AEdenPlayerCharacter::HandleJumpPressed()
{
	if (bIsDodging || BlitzState != EEdenBlitzState::Idle) { return; }
	Jump();
}

void AEdenPlayerCharacter::HandleJumpReleased()
{
	StopJumping();
}

void AEdenPlayerCharacter::HandleBlitzDashPressed()
{
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->IsPaused()) { return; }
	}
	if (bHoldingBlitzButton || BlitzState == EEdenBlitzState::SlowMoInput || BlitzState == EEdenBlitzState::Executing)
	{
		return;
	}
	bHoldingBlitzButton = true;
	BlitzHoldElapsed = 0.0f;
	BlitzChargeElapsed = 0.0f;
}

void AEdenPlayerCharacter::HandleBlitzDashReleased()
{
	if (!bHoldingBlitzButton) { return; }
	bHoldingBlitzButton = false;

	if (BlitzState == EEdenBlitzState::Idle)
	{
		// Short tap of B / C -> normal directional Blitz Dash!
		PerformDodge();
	}
	else if (BlitzState == EEdenBlitzState::Charging)
	{
		const float HeldTotal = BlitzHoldElapsed;
		CancelZigZagBlitz();
		// If released very quickly right at the threshold, still grant a snappy normal dash
		if (HeldTotal < 0.36f)
		{
			PerformDodge();
		}
	}
	// Note: releasing B during SlowMoInput does NOT cancel the slow-mo QTE so the player can freely input Left/Right!
}

FEdenZigZagBlitzHudState AEdenPlayerCharacter::GetZigZagBlitzHudState() const
{
	FEdenZigZagBlitzHudState Out;
	Out.State = BlitzState;
	Out.Mode = ActiveBlitzMode;
	Out.ChargeProgress = FMath::Clamp(BlitzChargeElapsed / 0.50f, 0.0f, 1.0f);
	Out.RequiredSteps = ZigZagRequiredSteps;
	Out.CompletedSteps = ZigZagCompletedSteps;
	Out.ExpectedDirection = (ZigZagCompletedSteps % 2 == 0) ? -1 : 1;
	Out.SlowMoTimeRemaining = SlowMoRealTimeRemaining;
	Out.SlowMoTimeMax = FMath::Max(0.1f, SlowMoRealTimeMax);
	Out.TargetDistanceCm = ZigZagTargetDistanceCm;
	Out.bHasEnemyTarget = (ActiveBlitzMode == EEdenBlitzMode::CombatHostile) && ZigZagTargetActor.IsValid();
	Out.TargetWorldLocation = ZigZagTargetActor.IsValid() ? ZigZagTargetActor->GetActorLocation() : ZigZagTargetLocation;
	if (TargetingComponent)
	{
		const FEdenTargetInfo& Info = TargetingComponent->HasLockedTarget()
			? TargetingComponent->GetLockedTarget()
			: TargetingComponent->GetSelectedTarget();
		Out.TargetDisplayName = Info.DisplayName;
		if (!Out.bHasEnemyTarget && Info.IsValid())
		{
			Out.TargetWorldLocation = Info.SafeDestination;
		}
	}
	Out.bIsMovingStep = bZigZagStepMoving || (BlitzState == EEdenBlitzState::Executing);
	Out.LowStaminaBannerRemaining = LowStaminaBannerRemaining;
	return Out;
}

void AEdenPlayerCharacter::SetBlitzSpeedBlur(bool bEnable, float Intensity)
{
	if (!FollowCamera) { return; }
	if (bEnable)
	{
		FollowCamera->PostProcessBlendWeight = FMath::Clamp(Intensity, 0.0f, 1.0f);
		FollowCamera->PostProcessSettings.bOverride_MotionBlurAmount = true;
		FollowCamera->PostProcessSettings.MotionBlurAmount = 1.0f;
		FollowCamera->PostProcessSettings.bOverride_MotionBlurMax = true;
		FollowCamera->PostProcessSettings.MotionBlurMax = 14.0f;
		FollowCamera->PostProcessSettings.bOverride_SceneFringeIntensity = true;
		FollowCamera->PostProcessSettings.SceneFringeIntensity = 3.0f * Intensity;
		FollowCamera->PostProcessSettings.bOverride_VignetteIntensity = true;
		FollowCamera->PostProcessSettings.VignetteIntensity = 0.65f * Intensity;
	}
	else
	{
		FollowCamera->PostProcessBlendWeight = 0.0f;
		FollowCamera->PostProcessSettings.bOverride_MotionBlurAmount = false;
		FollowCamera->PostProcessSettings.bOverride_MotionBlurMax = false;
		FollowCamera->PostProcessSettings.bOverride_SceneFringeIntensity = false;
		FollowCamera->PostProcessSettings.bOverride_VignetteIntensity = false;
	}
}

void AEdenPlayerCharacter::SetBlitzCrouchPose(bool bEnable, float LeanAngleDeg)
{
	USkeletalMeshComponent* CharMesh = GetMesh();
	if (!CharMesh) { return; }

	if (bEnable)
	{
		if (!bCapturedBaseMeshLocation)
		{
			BaseMeshRelativeLocation = CharMesh->GetRelativeLocation();
			bCapturedBaseMeshLocation = true;
		}
		bInBlitzCrouchPose = true;
		// Positive Roll on -90 Yaw Mannequin leans FORWARD into an athletic sprinter launch crouch!
		CharMesh->SetRelativeLocation(BaseMeshRelativeLocation + FVector(0.f, 0.f, -24.f));
		CharMesh->SetRelativeRotation(FRotator(0.f, -90.f, LeanAngleDeg));
		if (UAnimMontage* CoilMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Combat/AM_Mannequin_ChargedAttack.AM_Mannequin_ChargedAttack")))
		{
			if (!GetCurrentMontage() || GetCurrentMontage() != CoilMontage)
			{
				PlayAnimMontage(CoilMontage, 0.16f);
			}
		}
	}
	else if (bInBlitzCrouchPose)
	{
		bInBlitzCrouchPose = false;
		CharMesh->SetRelativeLocation(BaseMeshRelativeLocation);
		CharMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		StopAnimMontage();
	}
}

void AEdenPlayerCharacter::CancelZigZagBlitz()
{
	SetBlitzCrouchPose(false);
	SetBlitzSpeedBlur(false);
	CustomTimeDilation = 1.0f;
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (BlitzFixedCamera && PC->GetViewTarget() == BlitzFixedCamera)
		{
			PC->SetViewTargetWithBlend(this, 0.30f, VTBlend_Cubic);
		}
	}
	if (BlitzFixedCamera)
	{
		BlitzFixedCamera->SetLifeSpan(0.40f);
		BlitzFixedCamera = nullptr;
	}
	if (UWorld* W = GetWorld())
	{
		if (W->GetWorldSettings())
		{
			if (bSavedMinTimeDilation)
			{
				W->GetWorldSettings()->MinGlobalTimeDilation = SavedMinGlobalTimeDilation;
				bSavedMinTimeDilation = false;
			}
			if (!FMath::IsNearlyEqual(W->GetWorldSettings()->TimeDilation, 1.0f, 0.005f))
			{
				UGameplayStatics::SetGlobalTimeDilation(W, 1.0f);
			}
		}
	}
	// Smoothly blend back from the fixed Blitz camera to the player camera right on finisher impact!
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (BlitzFixedCamera && PC->GetViewTarget() == BlitzFixedCamera)
		{
			PC->SetViewTargetWithBlend(this, 0.35f, VTBlend_Cubic);
		}
	}
	if (BlitzFixedCamera)
	{
		BlitzFixedCamera->SetLifeSpan(0.45f);
		BlitzFixedCamera = nullptr;
	}
	if (bSavedCameraFOV && FollowCamera)
	{
		FollowCamera->SetFieldOfView(SavedCameraFOV);
		bSavedCameraFOV = false;
	}
	if (bHasSavedCameraLag && CameraBoom)
	{
		CameraBoom->bEnableCameraLag = bSavedCameraLag;
		CameraBoom->CameraLagSpeed = SavedCameraLagSpeed;
		bHasSavedCameraLag = false;
	}
	if (bHasSavedCameraBoomPose && CameraBoom)
	{
		CameraBoom->SocketOffset = SavedCameraSocketOffset;
		CameraBoom->TargetArmLength = SavedCameraArmLength;
		bHasSavedCameraBoomPose = false;
	}
	if (BlitzState != EEdenBlitzState::Idle)
	{
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->MaxWalkSpeed = 500.0f;
			Move->GravityScale = SavedGravityScale > 0.05f ? SavedGravityScale : 1.0f;
			Move->GroundFriction = SavedGroundFriction > 0.5f ? SavedGroundFriction : 8.0f;
		}
	}
	BlitzState = EEdenBlitzState::Idle;
	ActiveBlitzMode = EEdenBlitzMode::None;
	if (TargetingComponent) { TargetingComponent->UnlockTarget(); }
	bIsDodging = false;
	bZigZagStepMoving = false;
	bPaidZigZagStamina = false;
	BlitzHoldElapsed = 0.0f;
	BlitzChargeElapsed = 0.0f;
	SlowMoRealTimeRemaining = 0.0f;
	ZigZagRequiredSteps = 0;
	ZigZagCompletedSteps = 0;
	ZigZagLastInputSide = 0;
	ZigZagWaypoints.Reset();
	ZigZagWaypointIndex = 0;
	ZigZagTargetActor.Reset();
}

void AEdenPlayerCharacter::QueryUniversalTarget(FVector& OutAimOrigin, FVector& OutAimDir) const
{
	OutAimOrigin = GetActorLocation() + FVector(0.f, 0.f, 70.f);
	OutAimDir = GetActorForwardVector();
	if (FollowCamera)
	{
		OutAimOrigin = FollowCamera->GetComponentLocation();
		OutAimDir = FollowCamera->GetForwardVector().GetSafeNormal();
	}
	else if (Controller)
	{
		OutAimDir = Controller->GetControlRotation().Vector().GetSafeNormal();
	}
}

int32 AEdenPlayerCharacter::ComputeBlitzStepCount(float DistCm)
{
	// Dynamic distance-based button count (~300-400 cm per step): closer = 2 buttons, farther = up to 10 buttons!
	if (DistCm < 350.0f)  { return 2; }
	if (DistCm < 650.0f)  { return 3; }
	if (DistCm < 950.0f)  { return 4; }
	if (DistCm < 1300.0f) { return 5; }
	if (DistCm < 1700.0f) { return 6; }
	if (DistCm < 2150.0f) { return 7; }
	if (DistCm < 2650.0f) { return 8; }
	if (DistCm < 3200.0f) { return 9; }
	return 10;
}

void AEdenPlayerCharacter::FindZigZagBlitzTarget(FVector& OutTargetPos, TWeakObjectPtr<AActor>& OutTargetActor, float& OutDistCm) const
{
	OutTargetActor.Reset();
	FVector AimOrigin, AimDir;
	QueryUniversalTarget(AimOrigin, AimDir);

	if (TargetingComponent)
	{
		const FEdenTargetInfo Selected = TargetingComponent->UpdateTargeting(AimOrigin, AimDir);
		if (Selected.IsHostileEnemy())
		{
			OutTargetActor = Selected.Actor;
			OutTargetPos = Selected.TargetLocation;
			OutDistCm = Selected.DistanceCm;
			return;
		}
		if (Selected.IsValid())
		{
			// Free Blitz: actual world geometry / terrain / object safe destination (NEVER a fake enemy!)
			OutTargetActor.Reset();
			OutTargetPos = Selected.SafeDestination;
			OutDistCm = Selected.DistanceCm;
			return;
		}
	}

	OutTargetPos = GetActorLocation() + GetActorForwardVector().GetSafeNormal2D() * 900.0f;
	OutDistCm = 900.0f;
}

void AEdenPlayerCharacter::BuildZigZagWaypoints()
{
	UWorld* W = GetWorld();
	if (ZigZagTargetActor.IsValid())
	{
		ZigZagTargetLocation = ZigZagTargetActor->GetActorLocation();
	}

	const FVector StartLoc = GetActorLocation();
	FVector Destination = ZigZagTargetLocation;
	if (ActiveBlitzMode == EEdenBlitzMode::CombatHostile && ZigZagTargetActor.IsValid())
	{
		const FVector TLoc = ZigZagTargetActor->GetActorLocation();
		FVector ToT = TLoc - StartLoc;
		ToT.Z = 0.0f;
		const float Dist2D = ToT.Size();
		const FVector Fwd = Dist2D > 10.0f ? (ToT / Dist2D) : GetActorForwardVector().GetSafeNormal2D();
		Destination = StartLoc + Fwd * FMath::Max(0.0f, Dist2D - 95.0f);
	}
	else if (TargetingComponent && TargetingComponent->HasLockedTarget())
	{
		Destination = TargetingComponent->GetLockedTarget().SafeDestination;
	}

	FVector ToDest = Destination - StartLoc;
	ToDest.Z = 0.0f;
	const float TravelDist = ToDest.Size();
	const FVector FwdDir = TravelDist > 10.0f ? (ToDest / TravelDist) : GetActorForwardVector().GetSafeNormal2D();
	const FVector RightDir = FVector::CrossProduct(FVector::UpVector, FwdDir).GetSafeNormal();
	const FVector EndLoc = StartLoc + FwdDir * TravelDist;
	const float LateralWidth = FMath::Clamp(TravelDist * 0.14f, 45.0f, 195.0f);

	ZigZagWaypoints.Reset();
	const int32 Steps = FMath::Max(2, ZigZagRequiredSteps);
	const float CapHalf = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ZigZagGround), false, this);
	if (ZigZagTargetActor.IsValid()) { TraceParams.AddIgnoredActor(ZigZagTargetActor.Get()); }

	for (int32 i = 0; i < Steps; ++i)
	{
		const bool bIsFinalStep = (i == Steps - 1);
		// Final step lands DIRECTLY 95cm in front of the enemy (zero extra jump after the last input!)
		const float Alpha = bIsFinalStep ? 1.0f : (static_cast<float>(i + 1) / static_cast<float>(Steps));
		const float SideSign = (i % 2 == 0) ? -1.0f : 1.0f; // Left, Right, Left, Right...
		const float SideOffset = bIsFinalStep ? 0.0f : (SideSign * LateralWidth);
		FVector Point = FMath::Lerp(StartLoc, EndLoc, Alpha) + RightDir * SideOffset;

		if (W)
		{
			FHitResult Hit;
			if (W->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 350.f), Point - FVector(0, 0, 500.f), ECC_Visibility, TraceParams))
			{
				Point.Z = Hit.ImpactPoint.Z + CapHalf + 4.0f;
			}
			else
			{
				Point.Z = StartLoc.Z;
			}
		}
		ZigZagWaypoints.Add(Point);
	}
}

void AEdenPlayerCharacter::BeginZigZagSlowMo()
{
	UWorld* W = GetWorld();
	if (!W) { CancelZigZagBlitz(); return; }

	// Commit Universal Target lock (CombatHostile when hostile enemy selected, FreeTraversal otherwise!)
	FindZigZagBlitzTarget(ZigZagTargetLocation, ZigZagTargetActor, ZigZagTargetDistanceCm);
	if (TargetingComponent)
	{
		TargetingComponent->LockSelectedTarget();
	}
	ActiveBlitzMode = ZigZagTargetActor.IsValid() ? EEdenBlitzMode::CombatHostile : EEdenBlitzMode::FreeTraversal;
	ZigZagRequiredSteps = ComputeBlitzStepCount(ZigZagTargetDistanceCm);
	if (ActiveBlitzMode == EEdenBlitzMode::FreeTraversal)
	{
		ZigZagRequiredSteps = FMath::Clamp(ZigZagRequiredSteps, 2, 8);
	}
	ZigZagCompletedSteps = 0;
	ZigZagLastInputSide = 0;
	bZigZagStepMoving = false;
	bPaidZigZagStamina = false;
	ZigZagSegmentAlpha = 1.0f;

	// Pre-build alternating Forward-Left / Forward-Right waypoints so EACH Left/Right input immediately dashes in slow-mo!
	BuildZigZagWaypoints();

	BlitzState = EEdenBlitzState::SlowMoInput;
	bIsDodging = true;
	BlitzArcSpawnAccum = 0.0f;
	SlowMoRealTimeMax = FMath::Clamp(4.8f + ZigZagRequiredSteps * 0.85f, 6.0f, 10.5f);
	SlowMoRealTimeRemaining = SlowMoRealTimeMax;

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		SavedGravityScale = Move->GravityScale;
		SavedGroundFriction = Move->GroundFriction;
		Move->StopMovementImmediately();
		Move->GravityScale = 0.0f;
	}

	// Almost-stopped time (0.04x = 4% speed!) + speed-blur post-process + smooth slow-mo animation on player (0.14x)!
	if (W->GetWorldSettings())
	{
		if (!bSavedMinTimeDilation)
		{
			SavedMinGlobalTimeDilation = W->GetWorldSettings()->MinGlobalTimeDilation;
			bSavedMinTimeDilation = true;
		}
		W->GetWorldSettings()->MinGlobalTimeDilation = 0.005f;
	}
	UGameplayStatics::SetGlobalTimeDilation(W, 0.04f);
	CustomTimeDilation = 3.5f; // 0.04 * 3.5 = 0.14x smooth slow-motion animation on player!
	SetBlitzCrouchPose(true, 32.0f);
	SetBlitzSpeedBlur(true, 0.85f);

	// Initial burst of live crackling lightning off the character's body + deep slow-mo haptic thump!
	FEdenHaptics::PlayForActor(this, EEdenHapticProfile::ZigZagSlowMoEngage);
	for (int32 k = 0; k < 4; ++k)
	{
		AEdenLightningStreakActor::SpawnBodyAuraArc(W, this, 0.28f);
	}
	// COMBAT BLITZ ONLY: spawn the motionless elevated dual-subject camera framing BOTH player & enemy!
	// FREE BLITZ: keep the player's normal smooth follow camera (do NOT force combat camera framing!).
	if (ActiveBlitzMode == EEdenBlitzMode::CombatHostile)
	{
		if (APlayerController* PC = Cast<APlayerController>(Controller))
		{
			if (BlitzFixedCamera)
			{
				BlitzFixedCamera->Destroy();
				BlitzFixedCamera = nullptr;
			}
			const FVector StartCamLoc = FollowCamera ? FollowCamera->GetComponentLocation() : (GetActorLocation() - GetActorForwardVector() * 350.f + FVector(0.f, 0.f, 60.f));
			const FRotator StartCamRot = FollowCamera ? FollowCamera->GetComponentRotation() : PC->GetControlRotation();

			FActorSpawnParameters CamParams;
			CamParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			BlitzFixedCamera = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), StartCamLoc, StartCamRot, CamParams);
			if (BlitzFixedCamera)
			{
				const FVector MyLoc = GetActorLocation();
				const FVector TargetLoc = ZigZagTargetActor.IsValid() ? ZigZagTargetActor->GetActorLocation() : ZigZagTargetLocation;
				FVector Axis = TargetLoc - MyLoc;
				Axis.Z = 0.0f;
				const float Dist2D = Axis.Size();
				const FVector AxisDir = Dist2D > 10.0f ? (Axis / Dist2D) : GetActorForwardVector().GetSafeNormal2D();

				const float BackDist = FMath::Clamp(460.0f + Dist2D * 0.16f, 460.0f, 820.0f);
				const float HeightUp = FMath::Clamp(210.0f + Dist2D * 0.075f, 210.0f, 380.0f);
				BlitzCamStartLoc = StartCamLoc;
				BlitzCamStartRot = StartCamRot;
				BlitzCamTargetLoc = MyLoc - AxisDir * BackDist + FVector(0.f, 0.f, HeightUp);
				const FVector MidFocus = FMath::Lerp(MyLoc + FVector(0.f, 0.f, 55.f), TargetLoc + FVector(0.f, 0.f, 75.f), 0.50f);
				BlitzCamTargetRot = (MidFocus - BlitzCamTargetLoc).Rotation();
				BlitzCamTargetRot.Pitch = FMath::Clamp(BlitzCamTargetRot.Pitch, -22.0f, -10.0f);
				BlitzCamTargetRot.Roll = 0.0f;
				BlitzCamBlendAlpha = 0.0f;

				if (UCameraComponent* FixCamComp = BlitzFixedCamera->GetCameraComponent())
				{
					FixCamComp->SetFieldOfView(84.0f);
					FixCamComp->PostProcessBlendWeight = 0.85f;
					FixCamComp->PostProcessSettings.bOverride_MotionBlurAmount = true;
					FixCamComp->PostProcessSettings.MotionBlurAmount = 1.0f;
					FixCamComp->PostProcessSettings.bOverride_MotionBlurMax = true;
					FixCamComp->PostProcessSettings.MotionBlurMax = 14.0f;
					FixCamComp->PostProcessSettings.bOverride_SceneFringeIntensity = true;
					FixCamComp->PostProcessSettings.SceneFringeIntensity = 2.6f;
					FixCamComp->PostProcessSettings.bOverride_VignetteIntensity = true;
					FixCamComp->PostProcessSettings.VignetteIntensity = 0.60f;
				}
				PC->SetViewTarget(BlitzFixedCamera);
			}
		}
	}

	// Face the locked target immediately (natural physical skill — zero magic circles!)
	FVector FaceDir = ZigZagTargetLocation - GetActorLocation();
	FaceDir.Z = 0.0f;
	if (!FaceDir.IsNearlyZero())
	{
		SetActorRotation(FaceDir.GetSafeNormal().Rotation());
	}
}

void AEdenPlayerCharacter::BeginZigZagExecution()
{
	UWorld* W = GetWorld();
	if (!W) { CancelZigZagBlitz(); return; }

	// Keep slow-motion active during the final rush right into the enemy so the camera tracks the strike cleanly!
	if (!bPaidZigZagStamina)
	{
		CurrentStamina = FMath::Max(0.0f, CurrentStamina - ZigZagBlitzStaminaCost);
		bPaidZigZagStamina = true;
	}
	BlitzState = EEdenBlitzState::Executing;
	ZigZagSegmentStart = GetActorLocation();
	ZigZagSegmentAlpha = 0.0f;

	// Refresh final target position right before the closing lunge
	if (ZigZagTargetActor.IsValid() && ZigZagWaypoints.Num() > 0)
	{
		const FVector TLoc = ZigZagTargetActor->GetActorLocation();
		FVector ToT = TLoc - ZigZagSegmentStart;
		ToT.Z = 0.0f;
		const float Dist = ToT.Size();
		const FVector Dir = Dist > 10.0f ? (ToT / Dist) : GetActorForwardVector().GetSafeNormal2D();
		ZigZagActiveTargetWp = TLoc - Dir * 105.0f;
		ZigZagActiveTargetWp.Z = ZigZagSegmentStart.Z;
	}
	else if (ZigZagWaypoints.Num() > 0)
	{
		ZigZagActiveTargetWp = ZigZagWaypoints.Last();
	}
	else
	{
		ZigZagActiveTargetWp = ZigZagSegmentStart + GetActorForwardVector() * 140.0f;
	}

	// Smoothly blend back from the fixed Blitz camera to the player camera right on finisher impact!
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (BlitzFixedCamera && PC->GetViewTarget() == BlitzFixedCamera)
		{
			PC->SetViewTargetWithBlend(this, 0.35f, VTBlend_Cubic);
		}
	}
	if (BlitzFixedCamera)
	{
		BlitzFixedCamera->SetLifeSpan(0.45f);
		BlitzFixedCamera = nullptr;
	}
	if (bSavedCameraFOV && FollowCamera)
	{
		FollowCamera->SetFieldOfView(FMath::Min(102.0f, SavedCameraFOV + 8.0f));
	}
}

void AEdenPlayerCharacter::ExecuteZigZagFinisherStrike()
{
	UWorld* W = GetWorld();
	const FVector StrikeOrigin = GetActorLocation();
	FVector StrikeDir = GetActorForwardVector();
	if (ZigZagTargetActor.IsValid())
	{
		FVector ToT = ZigZagTargetActor->GetActorLocation() - StrikeOrigin;
		ToT.Z = 0.0f;
		if (!ToT.IsNearlyZero())
		{
			StrikeDir = ToT.GetSafeNormal();
			SetActorRotation(StrikeDir.Rotation());
		}
	}

	// Restore upright pose, speed blur, normal time, camera FOV & boom BEFORE playing the finisher slash montage!
	SetBlitzCrouchPose(false);
	SetBlitzSpeedBlur(false);
	CustomTimeDilation = 1.0f;
	if (W)
	{
		if (W->GetWorldSettings() && bSavedMinTimeDilation)
		{
			W->GetWorldSettings()->MinGlobalTimeDilation = SavedMinGlobalTimeDilation;
			bSavedMinTimeDilation = false;
		}
		UGameplayStatics::SetGlobalTimeDilation(W, 1.0f);
	}
	// Smoothly blend back from the fixed Blitz camera to the player camera right on finisher impact!
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (BlitzFixedCamera && PC->GetViewTarget() == BlitzFixedCamera)
		{
			PC->SetViewTargetWithBlend(this, 0.35f, VTBlend_Cubic);
		}
	}
	if (BlitzFixedCamera)
	{
		BlitzFixedCamera->SetLifeSpan(0.45f);
		BlitzFixedCamera = nullptr;
	}
	if (bSavedCameraFOV && FollowCamera)
	{
		FollowCamera->SetFieldOfView(SavedCameraFOV);
		bSavedCameraFOV = false;
	}
	if (bHasSavedCameraLag && CameraBoom)
	{
		CameraBoom->bEnableCameraLag = bSavedCameraLag;
		CameraBoom->CameraLagSpeed = SavedCameraLagSpeed;
		bHasSavedCameraLag = false;
	}
	if (bHasSavedCameraBoomPose && CameraBoom)
	{
		CameraBoom->SocketOffset = SavedCameraSocketOffset;
		CameraBoom->TargetArmLength = SavedCameraArmLength;
		bHasSavedCameraBoomPose = false;
	}

	// Play heavy Sword / Dagger Slash Attack montage (native SK_Mannequin) + heavy thunderclap haptic!
	FEdenHaptics::PlayForActor(this, EEdenHapticProfile::ZigZagFinisher);
	if (UAnimMontage* HeavyMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Combat/AM_Mannequin_ChargedAttack.AM_Mannequin_ChargedAttack")))
	{
		PlayAnimMontage(HeavyMontage, 1.35f);
	}
	else if (DeerCombatComponent && !bCanUseMagic)
	{
		DeerCombatComponent->PerformMeleeStrike();
	}

	const FVector ImpactPoint = StrikeOrigin + StrikeDir * 130.0f;
	const float FinisherDamage = 165.0f + ZigZagRequiredSteps * 15.0f;
	const float CleaveRadius = 340.0f;

	if (W)
	{
		// Apply heavy physical Sword/Dagger finisher damage + boss stagger to all enemies in cleave radius (zero magic circles!)
		TArray<AActor*> HitActors;
		TArray<TEnumAsByte<EObjectTypeQuery>> ObjTypes;
		ObjTypes.Add(UEngineTypes::ConvertToObjectType(ECC_Pawn));
		ObjTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldDynamic));
		UKismetSystemLibrary::SphereOverlapActors(W, ImpactPoint, CleaveRadius, ObjTypes, AActor::StaticClass(), TArray<AActor*>{ this }, HitActors);

		if (ZigZagTargetActor.IsValid() && !HitActors.Contains(ZigZagTargetActor.Get()))
		{
			HitActors.Add(ZigZagTargetActor.Get());
		}

		for (AActor* Target : HitActors)
		{
			if (!Target || Target == this || Target->IsA(AEdenPlayerCharacter::StaticClass())) { continue; }
			UGameplayStatics::ApplyDamage(Target, FinisherDamage, GetController(), this, nullptr);
			if (AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(Target))
			{
				Boss->ApplyStaggerDamage(65.0f);
			}
			if (ACharacter* EnemyChar = Cast<ACharacter>(Target))
			{
				EnemyChar->LaunchCharacter(StrikeDir * 680.0f + FVector(0.f, 0.f, 220.f), true, true);
			}
		}

		// Route environmental destruction impact cleanly through Destruction Manager
		if (UEdenDestructionManagerSubsystem* DestMgr = W->GetSubsystem<UEdenDestructionManagerSubsystem>())
		{
			FEdenEnvDamageEvent EnvEvt;
			EnvEvt.Channel = EEdenDamageChannel::Lightning;
			EnvEvt.RawAmount = FinisherDamage;
			EnvEvt.Origin = ImpactPoint;
			EnvEvt.Direction = StrikeDir;
			EnvEvt.ImpulseCm = 1200.0f;
			EnvEvt.bCanSlice = true;
			EnvEvt.CutTier = 2;
			EnvEvt.InstigatorController = GetController();
			EnvEvt.DamageCauser = this;

			if (ZigZagTargetActor.IsValid())
			{
				DestMgr->ApplyMagicOrWeaponImpact(ZigZagTargetActor.Get(), EnvEvt);
			}
			DestMgr->ApplyRadialInstancedDestruction(ImpactPoint, CleaveRadius, EnvEvt);
			DestMgr->ApplyGroundImpact(ImpactPoint, EEdenGroundImpactKind::LightningBurn, 220.0f);
		}
	}

	// Restore movement & state cleanly (pose, camera & time already restored above so the slash montage plays in full!)
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->GravityScale = SavedGravityScale > 0.05f ? SavedGravityScale : 1.0f;
		Move->GroundFriction = SavedGroundFriction > 0.5f ? SavedGroundFriction : 8.0f;
		Move->MaxWalkSpeed = 500.0f;
	}
	BlitzState = EEdenBlitzState::Idle;
	ActiveBlitzMode = EEdenBlitzMode::None;
	if (TargetingComponent) { TargetingComponent->UnlockTarget(); }
	bIsDodging = false;
	bZigZagStepMoving = false;
	bPaidZigZagStamina = false;
	ZigZagWaypoints.Reset();
	ZigZagWaypointIndex = 0;
	ZigZagTargetActor.Reset();
}

void AEdenPlayerCharacter::CompleteFreeBlitzArrival()
{
	// Free Blitz ends cleanly at the collision-safe destination: NO combat finisher, NO environmental damage/destruction!
	SetBlitzCrouchPose(false);
	SetBlitzSpeedBlur(false);
	CustomTimeDilation = 1.0f;
	if (UWorld* W = GetWorld())
	{
		if (W->GetWorldSettings() && bSavedMinTimeDilation)
		{
			W->GetWorldSettings()->MinGlobalTimeDilation = SavedMinGlobalTimeDilation;
			bSavedMinTimeDilation = false;
		}
		UGameplayStatics::SetGlobalTimeDilation(W, 1.0f);
	}
	if (bSavedCameraFOV && FollowCamera)
	{
		FollowCamera->SetFieldOfView(SavedCameraFOV);
		bSavedCameraFOV = false;
	}
	if (bHasSavedCameraLag && CameraBoom)
	{
		CameraBoom->bEnableCameraLag = bSavedCameraLag;
		CameraBoom->CameraLagSpeed = SavedCameraLagSpeed;
		bHasSavedCameraLag = false;
	}
	if (bHasSavedCameraBoomPose && CameraBoom)
	{
		CameraBoom->SocketOffset = SavedCameraSocketOffset;
		CameraBoom->TargetArmLength = SavedCameraArmLength;
		bHasSavedCameraBoomPose = false;
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->GravityScale = SavedGravityScale > 0.05f ? SavedGravityScale : 1.0f;
		Move->GroundFriction = SavedGroundFriction > 0.5f ? SavedGroundFriction : 8.0f;
		Move->MaxWalkSpeed = 500.0f;
	}
	FEdenHaptics::PlayForActor(this, EEdenHapticProfile::BlitzDash, 1.15f);
	BlitzState = EEdenBlitzState::Idle;
	ActiveBlitzMode = EEdenBlitzMode::None;
	if (TargetingComponent) { TargetingComponent->UnlockTarget(); }
	bIsDodging = false;
	bZigZagStepMoving = false;
	bPaidZigZagStamina = false;
	ZigZagWaypoints.Reset();
	ZigZagWaypointIndex = 0;
	ZigZagTargetActor.Reset();
}

void AEdenPlayerCharacter::UpdateZigZagBlitz(float DeltaTime)
{
	UWorld* W = GetWorld();
	// Always use exact real-world frame delta (independent of GlobalTimeDilation AND CustomTimeDilation so timers never speed up!)
	const float RealDelta = FMath::Clamp(static_cast<float>(FApp::GetDeltaTime()), 0.001f, 0.05f);

	if (LowStaminaBannerRemaining > 0.0f)
	{
		LowStaminaBannerRemaining = FMath::Max(0.0f, LowStaminaBannerRemaining - RealDelta);
	}

	// 1) Waiting to transition from Tap -> Hold Charge
	if (bHoldingBlitzButton && BlitzState == EEdenBlitzState::Idle)
	{
		BlitzHoldElapsed += RealDelta;
		if (BlitzHoldElapsed >= 0.25f)
		{
			if (CurrentStamina < ZigZagBlitzStaminaCost)
			{
				bHoldingBlitzButton = false;
				LowStaminaBannerRemaining = 1.6f;
				return;
			}
			if (MagicComponent) { MagicComponent->InterruptCast(); }
			BlitzState = EEdenBlitzState::Charging;
			BlitzChargeElapsed = 0.0f;
			BlitzArcSpawnAccum = 0.0f;
			bIsAiming = false;
			if (UCharacterMovementComponent* Move = GetCharacterMovement())
			{
				Move->MaxWalkSpeed = 140.0f;
			}
			// Drop into a forward-leaning athletic sprinter crouch stance + low charge camera angle!
			SetBlitzCrouchPose(true, 26.0f);
			if (CameraBoom && !bHasSavedCameraBoomPose)
			{
				SavedCameraSocketOffset = CameraBoom->SocketOffset;
				SavedCameraArmLength = CameraBoom->TargetArmLength;
				bHasSavedCameraBoomPose = true;
			}
		}
		return;
	}

	// 2) Charging phase (0.50s to reach full charge -> triggers Slow-Mo QTE!)
	if (BlitzState == EEdenBlitzState::Charging)
	{
		if (!bHoldingBlitzButton)
		{
			CancelZigZagBlitz();
			return;
		}
		BlitzChargeElapsed += RealDelta;
		if (CameraBoom)
		{
			// Low dramatic crouch-charge camera angle before rising on blitz activation
			CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, FVector(0.f, 55.f, -10.f), RealDelta, 8.0f);
			CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, 345.0f, RealDelta, 8.0f);
		}
		BlitzArcSpawnAccum += RealDelta;
		if (W && BlitzArcSpawnAccum >= 0.08f)
		{
			BlitzArcSpawnAccum = 0.0f;
			AEdenLightningStreakActor::SpawnBodyAuraArc(W, this, 0.18f);
			FEdenHaptics::PlayForActor(this, EEdenHapticProfile::ZigZagChargePulse, FMath::Lerp(0.55f, 1.35f, FMath::Clamp(BlitzChargeElapsed / 0.50f, 0.0f, 1.0f)));
		}
		FindZigZagBlitzTarget(ZigZagTargetLocation, ZigZagTargetActor, ZigZagTargetDistanceCm);
		ActiveBlitzMode = ZigZagTargetActor.IsValid() ? EEdenBlitzMode::CombatHostile : EEdenBlitzMode::FreeTraversal;
		ZigZagRequiredSteps = ComputeBlitzStepCount(ZigZagTargetDistanceCm);
		if (ActiveBlitzMode == EEdenBlitzMode::FreeTraversal)
		{
			ZigZagRequiredSteps = FMath::Clamp(ZigZagRequiredSteps, 2, 8);
		}

		if (BlitzChargeElapsed >= 0.50f)
		{
			BeginZigZagSlowMo();
		}
		return;
	}

	// 3) Interactive Slow-Motion Left/Right Zig-Zag Blitz:
	//    Each Left flick immediately blitzes Forward-Left in slow-motion; each Right flick blitzes Forward-Right
	//    while live lightning crackles off the character and the camera follows with speed blur!
	if (BlitzState == EEdenBlitzState::SlowMoInput)
	{
		SlowMoRealTimeRemaining -= RealDelta;
		if (SlowMoRealTimeRemaining <= 0.0f)
		{
			// Timed out before completing the combo -> restore time & apply small stamina penalty if unpaid
			if (!bPaidZigZagStamina)
			{
				CurrentStamina = FMath::Max(0.0f, CurrentStamina - 15.0f);
			}
			CancelZigZagBlitz();
			return;
		}

		// Continuous live lightning crackling off the character's body during activation & every dash!
		BlitzArcSpawnAccum += RealDelta;
		const float ArcCadence = bZigZagStepMoving ? 0.045f : 0.09f;
		if (W && BlitzArcSpawnAccum >= ArcCadence)
		{
			BlitzArcSpawnAccum = 0.0f;
			AEdenLightningStreakActor::SpawnBodyAuraArc(W, this, bZigZagStepMoving ? 0.24f : 0.18f);
		}
		SetBlitzSpeedBlur(true, bZigZagStepMoving ? 1.0f : 0.65f);

		// Smoothly ease the fixed Blitz camera from low crouch angle -> elevated motionless frame over 0.45s real-time,
		// then hold it 100% STILL so the player zig-zags cleanly inside the locked frame without the camera turning!
		if (BlitzFixedCamera && BlitzCamBlendAlpha < 1.0f)
		{
			BlitzCamBlendAlpha = FMath::Min(1.0f, BlitzCamBlendAlpha + RealDelta / 0.45f);
			const float SmoothT = FMath::SmoothStep(0.0f, 1.0f, BlitzCamBlendAlpha);
			const FVector CamPos = FMath::Lerp(BlitzCamStartLoc, BlitzCamTargetLoc, SmoothT);
			const FRotator CamRot = FQuat::Slerp(BlitzCamStartRot.Quaternion(), BlitzCamTargetRot.Quaternion(), SmoothT).Rotator();
			BlitzFixedCamera->SetActorLocationAndRotation(CamPos, CamRot);
		}

		// Smoothly glide the character along the current slow-motion Forward-Left / Forward-Right dash leg
		if (bZigZagStepMoving)
		{
			const float StepRealDuration = 0.36f; // Deliberate slow-motion glide through almost-stopped time!
			ZigZagSegmentAlpha += RealDelta / StepRealDuration;
			const float T = FMath::Clamp(ZigZagSegmentAlpha, 0.0f, 1.0f);
			const float EasedT = 1.0f - FMath::Pow(1.0f - T, 3.0f); // Fast burst out, smooth slow-mo settle

			FVector SegDir = ZigZagActiveTargetWp - ZigZagSegmentStart;
			SegDir.Z = 0.0f;
			if (!SegDir.IsNearlyZero())
			{
				SetActorRotation(SegDir.GetSafeNormal().Rotation());
			}

			FVector NewLoc = FMath::Lerp(ZigZagSegmentStart, ZigZagActiveTargetWp, EasedT);
			if (W)
			{
				// Collision-aware horizontal obstacle check (prevents clipping through solid walls/buildings/rocks!)
				FCollisionQueryParams ObsParams(SCENE_QUERY_STAT(ZigZagObstacleCheck), false, this);
				if (ZigZagTargetActor.IsValid()) { ObsParams.AddIgnoredActor(ZigZagTargetActor.Get()); }
				FHitResult ObsHit;
				const FVector CurChest = GetActorLocation() + FVector(0.f, 0.f, 45.f);
				const FVector NextChest = NewLoc + FVector(0.f, 0.f, 45.f);
				if (FVector::DistSquared2D(CurChest, NextChest) > 16.0f &&
					W->LineTraceSingleByChannel(ObsHit, CurChest, NextChest, ECC_WorldStatic, ObsParams))
				{
					if (FMath::Abs(ObsHit.ImpactNormal.Z) < 0.45f)
					{
						NewLoc.X = ObsHit.ImpactPoint.X + ObsHit.ImpactNormal.X * 48.0f;
						NewLoc.Y = ObsHit.ImpactPoint.Y + ObsHit.ImpactNormal.Y * 48.0f;
					}
				}

				FCollisionQueryParams GndParams(SCENE_QUERY_STAT(ZigZagStepGround), false, this);
				if (ZigZagTargetActor.IsValid()) { GndParams.AddIgnoredActor(ZigZagTargetActor.Get()); }
				FHitResult GndHit;
				if (W->LineTraceSingleByChannel(GndHit, FVector(NewLoc.X, NewLoc.Y, NewLoc.Z + 260.f), FVector(NewLoc.X, NewLoc.Y, NewLoc.Z - 420.f), ECC_Visibility, GndParams))
				{
					const float CapHalf = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
					NewLoc.Z = GndHit.ImpactPoint.Z + CapHalf + 4.0f;
				}
			}
			SetActorLocation(NewLoc, false, nullptr, ETeleportType::TeleportPhysics);

			if (ZigZagSegmentAlpha >= 1.0f)
			{
				bZigZagStepMoving = false;
				if (ZigZagCompletedSteps >= ZigZagRequiredSteps)
				{
					if (ActiveBlitzMode == EEdenBlitzMode::CombatHostile)
					{
						ExecuteZigZagFinisherStrike();
					}
					else
					{
						CompleteFreeBlitzArrival();
					}
					return;
				}
			}
		}

		// Accept next Left / Right input as soon as current step is >= 45% done (responsive rhythmic chaining!)
		int32 CurrentSide = 0; // -1 = Left, +1 = Right, 0 = Neutral
		if (const APlayerController* PC = Cast<APlayerController>(Controller))
		{
			float StickX = 0.0f, StickY = 0.0f;
			PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_LeftStick, StickX, StickY);
			if (StickX < -0.50f || PC->IsInputKeyDown(EKeys::Gamepad_DPad_Left) || PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))
			{
				CurrentSide = -1;
			}
			else if (StickX > 0.50f || PC->IsInputKeyDown(EKeys::Gamepad_DPad_Right) || PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right))
			{
				CurrentSide = 1;
			}
			else if (FMath::Abs(StickX) < 0.24f)
			{
				ZigZagLastInputSide = 0;
			}
		}

		const bool bReadyForNextInput = !bZigZagStepMoving || (ZigZagSegmentAlpha >= 0.45f);
		if (bReadyForNextInput && ZigZagCompletedSteps < ZigZagRequiredSteps && CurrentSide != 0 && CurrentSide != ZigZagLastInputSide)
		{
			ZigZagLastInputSide = CurrentSide;
			TryAdvanceZigZagStep(CurrentSide);
		}
		return;
	}

	// 4) Final Slow-Motion Lunge into the Locked Target -> Heavy Sword/Dagger Finisher!
	if (BlitzState == EEdenBlitzState::Executing)
	{
		SetBlitzSpeedBlur(true, 1.0f);
		BlitzArcSpawnAccum += RealDelta;
		if (W && BlitzArcSpawnAccum >= 0.04f)
		{
			BlitzArcSpawnAccum = 0.0f;
			AEdenLightningStreakActor::SpawnBodyAuraArc(W, this, 0.25f);
		}
		if (ZigZagSegmentAlpha == 0.0f && W)
		{
			AEdenLightningStreakActor::SpawnStreak(
				W,
				ZigZagSegmentStart + FVector(0.f, 0.f, 25.f),
				ZigZagActiveTargetWp + FVector(0.f, 0.f, 25.f),
				0.90f);
		}
		const float FinalLungeRealDuration = 0.30f;
		ZigZagSegmentAlpha += RealDelta / FinalLungeRealDuration;

		FVector SegDir = ZigZagActiveTargetWp - ZigZagSegmentStart;
		SegDir.Z = 0.0f;
		if (!SegDir.IsNearlyZero())
		{
			SetActorRotation(SegDir.GetSafeNormal().Rotation());
		}

		const float T = FMath::Clamp(ZigZagSegmentAlpha, 0.0f, 1.0f);
		FVector NewLoc = FMath::Lerp(ZigZagSegmentStart, ZigZagActiveTargetWp, T);
		if (W)
		{
			FCollisionQueryParams GndParams(SCENE_QUERY_STAT(ZigZagFinalGround), false, this);
			if (ZigZagTargetActor.IsValid()) { GndParams.AddIgnoredActor(ZigZagTargetActor.Get()); }
			FHitResult GndHit;
			if (W->LineTraceSingleByChannel(GndHit, FVector(NewLoc.X, NewLoc.Y, NewLoc.Z + 260.f), FVector(NewLoc.X, NewLoc.Y, NewLoc.Z - 420.f), ECC_Visibility, GndParams))
			{
				const float CapHalf = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
				NewLoc.Z = GndHit.ImpactPoint.Z + CapHalf + 4.0f;
			}
		}
		SetActorLocation(NewLoc, false, nullptr, ETeleportType::TeleportPhysics);

		if (ZigZagSegmentAlpha >= 1.0f)
		{
			ExecuteZigZagFinisherStrike();
		}
	}
}

void AEdenPlayerCharacter::HandleFaceXPressed()
{
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->IsPaused()) { return; }
	}
	if (bIsDodging || bHoldingFaceX) { return; }
	bHoldingFaceX = true;
	FaceXPressTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	if (bCanUseMagic && MagicComponent)
	{
		if (!MagicComponent->IsMagicStanceActive()) { MagicComponent->SetMagicStanceActive(true); }
		MagicComponent->SelectLabSpell(EEnzzoMagicLabSpell::ChargedBlast);
		MagicComponent->BeginCharge();
		return;
	}
	// Deer Warden: hold to draw Volley (Archer) or wind up Arc Slash (Dagger/Sword), release to unleash!
	bIsAiming = true;
	ChargeTime = 0.0f;
	GetCharacterMovement()->MaxWalkSpeed = 280.f;
}

void AEdenPlayerCharacter::HandleFaceXReleased()
{
	if (!bHoldingFaceX) { return; }
	bHoldingFaceX = false;

	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->EndCharge();
		return;
	}
	bIsAiming = false;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	const float HeldSec = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds() - FaceXPressTime) : 0.0f;
	const float ChargeMult = FMath::Lerp(1.0f, 1.55f, FMath::Clamp(HeldSec / 1.2f, 0.0f, 1.0f));

	if (DeerCombatComponent && DeerCombatComponent->GetActiveClass() != EEdenDeerClass::Archer)
	{
		DeerCombatComponent->CastSlashAbility(EEdenSlashAbility::ArcSlash);
		return;
	}
	if (CurrentStamina < 30.0f) { return; }
	CurrentStamina -= 30.0f;
	FEdenHaptics::PlayForActor(this, EEdenHapticProfile::BowHeavyShot);
	SpawnArrow(0.8f * ChargeMult, 1.0f, -12.0f);
	SpawnArrow(1.0f * ChargeMult, 1.0f, 0.0f);
	SpawnArrow(0.8f * ChargeMult, 1.0f, 12.0f);
}

void AEdenPlayerCharacter::HandleFaceYPressed()
{
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->IsPaused()) { return; }
	}
	if (bIsDodging || bHoldingFaceY) { return; }
	bHoldingFaceY = true;
	FaceYPressTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	if (bCanUseMagic && MagicComponent)
	{
		if (!MagicComponent->IsMagicStanceActive()) { MagicComponent->SetMagicStanceActive(true); }
		MagicComponent->SelectLabSpell(EEnzzoMagicLabSpell::Gravity);
		MagicComponent->BeginGravity();
		return;
	}
	// Deer Warden: hold to charge Piercing Shot (Archer) or Spatial Cleave (Dagger/Sword), release to unleash!
	bIsAiming = true;
	ChargeTime = 0.0f;
	GetCharacterMovement()->MaxWalkSpeed = 280.f;
}

void AEdenPlayerCharacter::HandleFaceYReleased()
{
	if (!bHoldingFaceY) { return; }
	bHoldingFaceY = false;

	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->EndGravity();
		return;
	}
	bIsAiming = false;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	const float HeldSec = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds() - FaceYPressTime) : 0.0f;
	const float ChargeMult = FMath::Lerp(1.0f, 1.60f, FMath::Clamp(HeldSec / 1.2f, 0.0f, 1.0f));

	if (DeerCombatComponent && DeerCombatComponent->GetActiveClass() != EEdenDeerClass::Archer)
	{
		if (!DeerCombatComponent->CastSlashAbility(EEdenSlashAbility::SpatialCleave))
		{
			DeerCombatComponent->CastSlashAbility(EEdenSlashAbility::ArcSlash);
		}
		return;
	}
	if (CurrentStamina < 40.0f) { return; }
	CurrentStamina -= 40.0f;
	FEdenHaptics::PlayForActor(this, EEdenHapticProfile::BowHeavyShot, 1.15f);
	SpawnArrow(2.5f * ChargeMult, 1.5f, 0.0f);
}

void AEdenPlayerCharacter::Move(const FInputActionValue& Value)
{
	if (bIsDodging || BlitzState == EEdenBlitzState::SlowMoInput || BlitzState == EEdenBlitzState::Executing) return;

	FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		const FVector Combined = (ForwardDirection * MovementVector.Y + RightDirection * MovementVector.X);
		LastMoveInputDir = Combined.IsNearlyZero() ? FVector::ZeroVector : Combined.GetSafeNormal();

		AddMovementInput(ForwardDirection, MovementVector.Y);
		AddMovementInput(RightDirection, MovementVector.X);
	}
}

void AEdenPlayerCharacter::Look(const FInputActionValue& Value)
{
	// Keep the elevated dual-subject camera frame locked during Combat Blitz; allow smooth aiming in Free Blitz
	if (BlitzState == EEdenBlitzState::SlowMoInput && ActiveBlitzMode == EEdenBlitzMode::CombatHostile) { return; }

	FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		bool bPrecisionAim = bIsAiming || (BlitzState == EEdenBlitzState::Charging);
		if (!bPrecisionAim)
		{
			if (const APlayerController* PC = Cast<APlayerController>(Controller))
			{
				bPrecisionAim = PC->IsInputKeyDown(EKeys::Gamepad_LeftTrigger) || PC->IsInputKeyDown(EKeys::RightMouseButton);
			}
		}

		float YawScale = bPrecisionAim ? AimLookYawScale : BaseLookYawScale;
		float PitchScale = bPrecisionAim ? AimLookPitchScale : BaseLookPitchScale;

		// Soft Aim-Assist Magnetism (sticky slowdown when crosshair is near an enemy — never rips camera control!)
		if (bPrecisionAim && FollowCamera)
		{
			FVector TargetPos;
			TWeakObjectPtr<AActor> TargetActor;
			float DistCm = 0.0f;
			FindZigZagBlitzTarget(TargetPos, TargetActor, DistCm);
			if (TargetActor.IsValid())
			{
				const FVector ToTarget = ((TargetPos + FVector(0.f, 0.f, 55.f)) - FollowCamera->GetComponentLocation()).GetSafeNormal();
				const float Dot = FVector::DotProduct(FollowCamera->GetForwardVector().GetSafeNormal(), ToTarget);
				if (Dot > 0.965f) // Within ~15 deg of target -> gentle aim slowdown so you don't overshoot!
				{
					YawScale *= 0.55f;
					PitchScale *= 0.55f;
				}
			}
		}

		AddControllerYawInput(LookAxisVector.X * YawScale);
		AddControllerPitchInput(LookAxisVector.Y * PitchScale);
	}
}

bool AEdenPlayerCharacter::TryAdvanceZigZagStep(int32 DirectionSign)
{
	if (BlitzState != EEdenBlitzState::SlowMoInput || ZigZagCompletedSteps >= ZigZagRequiredSteps)
	{
		return false;
	}
	const int32 ExpectedDir = (ZigZagCompletedSteps % 2 == 0) ? -1 : 1;
	if (DirectionSign != ExpectedDir)
	{
		return false;
	}

	if (!bPaidZigZagStamina)
	{
		CurrentStamina = FMath::Max(0.0f, CurrentStamina - ZigZagBlitzStaminaCost);
		bPaidZigZagStamina = true;
	}

	FEdenHaptics::PlayForActor(this, DirectionSign < 0 ? EEdenHapticProfile::ZigZagStepLeft : EEdenHapticProfile::ZigZagStepRight);
	ZigZagSegmentStart = GetActorLocation();
	const bool bIsFinalStep = (ZigZagCompletedSteps == ZigZagRequiredSteps - 1);
	if (bIsFinalStep && ActiveBlitzMode == EEdenBlitzMode::CombatHostile)
	{
		if (TargetingComponent && TargetingComponent->RefreshLockedTarget())
		{
			ZigZagActiveTargetWp = TargetingComponent->GetLockedTarget().SafeDestination;
		}
		else if (ZigZagTargetActor.IsValid() && !UEdenTargetingComponent::IsActorDead(ZigZagTargetActor.Get()))
		{
			const FVector TLoc = ZigZagTargetActor->GetActorLocation();
			FVector ToT = TLoc - ZigZagSegmentStart;
			ToT.Z = 0.0f;
			const FVector Dir = ToT.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : ToT.GetSafeNormal();
			const float StopDist = FMath::Min(95.0f, ToT.Size());
			ZigZagActiveTargetWp = TLoc - Dir * StopDist;
			ZigZagActiveTargetWp.Z = ZigZagSegmentStart.Z;
		}
		else
		{
			ZigZagActiveTargetWp = ZigZagWaypoints.Num() > 0 ? ZigZagWaypoints.Last() : ZigZagSegmentStart;
		}
	}
	else
	{
		ZigZagActiveTargetWp = ZigZagWaypoints.IsValidIndex(ZigZagCompletedSteps)
			? ZigZagWaypoints[ZigZagCompletedSteps]
			: (ZigZagSegmentStart + GetActorForwardVector() * 420.0f + GetActorRightVector() * (DirectionSign * 180.0f));
	}
	ZigZagSegmentAlpha = 0.0f;
	bZigZagStepMoving = true;

	if (UWorld* W = GetWorld())
	{
		AEdenLightningStreakActor::SpawnStreak(
			W,
			ZigZagSegmentStart + FVector(0.f, 0.f, 25.f),
			ZigZagActiveTargetWp + FVector(0.f, 0.f, 25.f),
			0.85f);
	}

	++ZigZagCompletedSteps;
	SlowMoRealTimeRemaining = FMath::Min(SlowMoRealTimeMax, SlowMoRealTimeRemaining + 0.70f);
	return true;
}

void AEdenPlayerCharacter::StartFireBow()
{
	if (bIsDodging) return;
	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->BeginCast();
		return;
	}
	if (!bCanUseMagic && DeerCombatComponent && DeerCombatComponent->GetActiveClass() != EEdenDeerClass::Archer)
	{
		DeerCombatComponent->PerformMeleeStrike();
		return;
	}
	bIsAiming = true;
	ChargeTime = 0.0f;
	GetCharacterMovement()->MaxWalkSpeed = 250.f; // Slower movement while drawing bow
}

void AEdenPlayerCharacter::ReleaseFireBow()
{
	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->ReleaseCast();
		return;
	}
	if (!bIsAiming) return;
	bIsAiming = false;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;

	const float ChargePercent = FMath::Clamp(ChargeTime / MaxChargeTime, 0.2f, 1.0f);
	SpawnArrow(1.0f * ChargePercent, 1.0f * ChargePercent, 0.0f);
	FEdenHaptics::PlayForActor(this, ChargePercent > 0.75f ? EEdenHapticProfile::BowHeavyShot : EEdenHapticProfile::BowRelease, FMath::Lerp(0.65f, 1.0f, ChargePercent));
	ChargeTime = 0.0f;
}

void AEdenPlayerCharacter::PerformDodge()
{
	if (bIsDodging || CurrentStamina < BlitzStaminaCost) return;
	if (MagicComponent) MagicComponent->InterruptCast();

	CurrentStamina = FMath::Max(0.0f, CurrentStamina - BlitzStaminaCost);
	bIsDodging = true;
	bIsAiming = false;

	// Track Zenitsu-style Zig-Zag Blitz chain (chaining within 0.85s escalates flash speed!)
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now - LastBlitzTime <= 0.85)
	{
		BlitzComboCount = FMath::Min(BlitzComboCount + 1, 4);
	}
	else
	{
		BlitzComboCount = 1;
	}
	LastBlitzTime = Now;

	// 360-degree Blitz Dash direction: read live Left Stick & WASD input relative to camera yaw
	const FRotator YawRot = Controller ? FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f) : FRotator(0.f, GetActorRotation().Yaw, 0.f);
	const FVector CamFwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector CamRight = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);

	float InputFwd = 0.0f;
	float InputRight = 0.0f;
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		float StickX = 0.0f, StickY = 0.0f;
		PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_LeftStick, StickX, StickY);
		if (FMath::Abs(StickX) > 0.18f || FMath::Abs(StickY) > 0.18f)
		{
			InputRight += StickX;
			InputFwd += StickY;
		}
		if (PC->IsInputKeyDown(EKeys::W)) { InputFwd += 1.0f; }
		if (PC->IsInputKeyDown(EKeys::S)) { InputFwd -= 1.0f; }
		if (PC->IsInputKeyDown(EKeys::D)) { InputRight += 1.0f; }
		if (PC->IsInputKeyDown(EKeys::A)) { InputRight -= 1.0f; }
	}

	const bool bSidewaysBlitz = FMath::Abs(InputRight) > 0.25f;
	FVector BlitzDir = FVector::ZeroVector;
	if (bSidewaysBlitz && InputFwd >= -0.25f)
	{
		// Zenitsu Zig-Zag Flash: sideways B+Left / B+Right launches diagonally FORWARD + SIDEWAYS
		// so spamming Left -> Right -> Left -> Right zig-zags rapidly toward the enemy while dodging!
		const float SideSign = (InputRight >= 0.0f) ? 1.0f : -1.0f;
		BlitzDir = CamFwd * 0.72f + CamRight * (SideSign * 0.88f);
	}
	else if (!FMath::IsNearlyZero(InputFwd) || !FMath::IsNearlyZero(InputRight))
	{
		BlitzDir = CamFwd * InputFwd + CamRight * InputRight;
	}
	else if (UCharacterMovementComponent* MoveComp = GetCharacterMovement(); MoveComp && !MoveComp->GetLastInputVector().IsNearlyZero())
	{
		BlitzDir = MoveComp->GetLastInputVector();
	}
	else
	{
		BlitzDir = CamFwd;
	}

	BlitzDir.Z = 0.0f;
	if (!BlitzDir.Normalize())
	{
		BlitzDir = GetActorForwardVector();
	}
	if (!bUseControllerRotationYaw)
	{
		SetActorRotation(BlitzDir.Rotation());
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		SavedGravityScale = Move->GravityScale;
		SavedGroundFriction = Move->GroundFriction;
		Move->GravityScale = 0.12f;
		Move->GroundFriction = 0.4f;
	}

	// Escalating Blitz Dash burst speed (1950 -> 2450 cm/s on chained dashes; natural physical skill, zero magic circles)
	FEdenHaptics::PlayForActor(this, EEdenHapticProfile::BlitzDash);
	const float BlitzSpeed = 1950.0f + (BlitzComboCount - 1) * 165.0f;
	const FVector LaunchVelocity = BlitzDir * BlitzSpeed + FVector(0.f, 0.f, 95.f);
	LaunchCharacter(LaunchVelocity, true, true);

	GetWorldTimerManager().SetTimer(BlitzGravityTimerHandle, this, &AEdenPlayerCharacter::EndBlitzGravityDip, 0.20f, false);
	// Snappy 0.28s cadence so spamming B+Left -> B+Right zig-zags fluidly until stamina runs low!
	GetWorldTimerManager().SetTimer(DodgeTimerHandle, this, &AEdenPlayerCharacter::ResetDodge, 0.28f, false);
}

void AEdenPlayerCharacter::EndBlitzGravityDip()
{
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->GravityScale = SavedGravityScale > 0.05f ? SavedGravityScale : 1.0f;
		Move->GroundFriction = SavedGroundFriction > 0.5f ? SavedGroundFriction : 8.0f;
		// Dampen excess horizontal burst smoothly so the Blitz stops on a dime!
		Move->Velocity.X *= 0.42f;
		Move->Velocity.Y *= 0.42f;
	}
}

void AEdenPlayerCharacter::ResetDodge()
{
	bIsDodging = false;
}

void AEdenPlayerCharacter::CastAbilityX() // Volley (Archer) — Arc Slash (Dagger/Sword) — Hold Q Charged Blast (Owl)
{
	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->BeginCharge();
		return;
	}
	if (!bCanUseMagic && DeerCombatComponent && DeerCombatComponent->GetActiveClass() != EEdenDeerClass::Archer)
	{
		DeerCombatComponent->CastSlashAbility(EEdenSlashAbility::ArcSlash);
		return;
	}
	if (CurrentStamina < 30.0f) return;
	CurrentStamina -= 30.0f;

	SpawnArrow(0.8f, 1.0f, -12.0f);
	SpawnArrow(1.0f, 1.0f, 0.0f);
	SpawnArrow(0.8f, 1.0f, 12.0f);
}

void AEdenPlayerCharacter::ReleaseAbilityX()
{
	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->EndCharge();
	}
}

void AEdenPlayerCharacter::CastAbilityY() // Heavy Piercing Shot (Archer) — Spatial Cleave / Slash (Dagger/Sword) — Hold E Gravity (Owl)
{
	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->BeginGravity();
		return;
	}
	if (!bCanUseMagic && DeerCombatComponent && DeerCombatComponent->GetActiveClass() != EEdenDeerClass::Archer)
	{
		if (!DeerCombatComponent->CastSlashAbility(EEdenSlashAbility::SpatialCleave))
		{
			DeerCombatComponent->PerformMeleeStrike();
		}
		return;
	}
	if (CurrentStamina < 40.0f) return;
	CurrentStamina -= 40.0f;

	SpawnArrow(2.5f, 1.5f, 0.0f);
}

void AEdenPlayerCharacter::ReleaseAbilityY()
{
	if (bCanUseMagic && MagicComponent)
	{
		MagicComponent->EndGravity();
	}
}

void AEdenPlayerCharacter::TryFinisher()
{
	TArray<AActor*> OverlappingActors;
	TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes;
	ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_Pawn));

	UKismetSystemLibrary::SphereOverlapActors(
		GetWorld(),
		GetActorLocation(),
		350.0f,
		ObjectTypes,
		AEdenBossCharacter::StaticClass(),
		TArray<AActor*>(),
		OverlappingActors
	);

	for (AActor* Actor : OverlappingActors)
	{
		if (AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(Actor))
		{
			if (Boss->bIsStaggered)
			{
				Boss->ExecuteFinisher(800.0f);
				break;
			}
		}
	}
}

void AEdenPlayerCharacter::SpawnArrow(float DamageMultiplier, float SpeedMultiplier, float SpreadAngleDeg)
{
	if (!ArrowProjectileClass) return;

	// Fire in the character facing direction (not camera look direction) with clean muzzle clearance
	FRotator LaunchRot = GetActorRotation();
	LaunchRot.Pitch = 0.0f;
	LaunchRot.Roll = 0.0f;
	LaunchRot.Yaw += SpreadAngleDeg;

	const FVector LaunchDir = LaunchRot.Vector();
	const FVector MuzzleLocation = GetActorLocation() + (LaunchDir * 135.0f) + FVector(0.f, 0.f, 55.0f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (AEdenArrowProjectile* Projectile = GetWorld()->SpawnActor<AEdenArrowProjectile>(ArrowProjectileClass, MuzzleLocation, LaunchRot, SpawnParams))
	{
		Projectile->BaseDamage *= DamageMultiplier;
		Projectile->StaggerDamage *= DamageMultiplier;
		if (DeerCombatComponent && !bCanUseMagic)
		{
			const EEdenWeaponElement Elem = DeerCombatComponent->ConsumeArrowElement();
			if (Elem != EEdenWeaponElement::None)
			{
				Projectile->ConfigureElementalArrow(Elem);
			}
			DeerCombatComponent->AddClassXP(EEdenDeerClass::Archer, 6);
		}
	}
}

float AEdenPlayerCharacter::ComputeSnowDepthAt(const FVector& WorldPos, const FVector& FloorNormal, const AActor* FloorActor) const
{
	// Only accumulate snow on upward-facing snow surfaces (never on vertical bare black granite cliffs!)
	const float Up = FMath::Clamp(FloorNormal.Z, 0.0f, 1.0f);
	if (Up < 0.66f)
	{
		return 0.0f;
	}

	// Never sink inside buildings, roads, bridges, or town structures
	if (FloorActor)
	{
		const FString ActorName = FloorActor->GetName();
		if (ActorName.Contains(TEXT("Town")) || ActorName.Contains(TEXT("Road")) || ActorName.Contains(TEXT("House")) ||
			ActorName.Contains(TEXT("Bridge")) || ActorName.Contains(TEXT("Village")) || ActorName.Contains(TEXT("Kingdom")) ||
			ActorName.Contains(TEXT("Castle")) || ActorName.Contains(TEXT("Siphon")))
		{
			return 0.0f;
		}
	}

	// HLSL-style smoothstep that also works when A > B (FMath::SmoothStep returns 0/1 the wrong way round for A > B).
	auto SmoothStepAB = [](float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / (B - A), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	};

	// v1.4: snow comes from snow_share_mask (painted snow + deep-snow basins/passes, Blender Builder), the same data the ground
	// material M_EdenBiomes_v1_3_Canopy now samples (T_EdenSnowShare). The procedural frost ellipse is gone. No data = no snow.
	const FEdenSurfaceMasks& Masks = FEdenSurfaceMasks::Get();
	if (!Masks.IsValid())
	{
		return 0.0f;
	}
	const float Share = Masks.SampleSnowShare(WorldPos.X, WorldPos.Y);
	if (Share < SnowSurfaceMinShare)
	{
		return 0.0f;
	}
	const float ShareRamp = FMath::Lerp(SnowDepthMinFraction, 1.0f, SmoothStepAB(SnowSurfaceMinShare, FMath::Max(SnowDepthFullShare, SnowSurfaceMinShare + 0.01f), Share));

	// Soft snowdrift variation (flat hollows hold deeper knee-to-waist drifts, steep ridges hold shallow snow)
	const float SlopeFactor = SmoothStepAB(0.66f, 0.90f, Up);
	const float DriftNoise = FMath::Max(0.55f + 0.45f * (0.5f + 0.5f * FMath::Sin(WorldPos.X * 0.0012f + FMath::Cos(WorldPos.Y * 0.0011f) * 1.7f)),
	                                    Masks.SampleSnowDepth(WorldPos.X, WorldPos.Y));   // deep-snow basins/passes hold at least their baked drift

	// Strictly capped at MaxSnowSinkCm (~55cm = waist-high max on 176cm character; NEVER over waist!)
	const float Depth = ShareRamp * SlopeFactor * DriftNoise * MaxSnowSinkCm;
	return FMath::Clamp(Depth, 0.0f, MaxSnowSinkCm);
}

float AEdenPlayerCharacter::ComputeSandSlowAt(const FVector& WorldPos, const AActor* FloorActor, float* OutWeight) const
{
	if (OutWeight) { *OutWeight = 0.0f; }
	// Only on the landscape itself (rocks, roads, bridges, buildings and water in the desert never slow you).
	if (!FloorActor || !FloorActor->GetClass()->GetName().Contains(TEXT("Landscape")))
	{
		return 0.0f;
	}
	const FEdenSurfaceMasks& Masks = FEdenSurfaceMasks::Get();
	const float Weight = Masks.SampleSandWeight(WorldPos.X, WorldPos.Y);
	if (OutWeight) { *OutWeight = Weight; }
	if (Weight < SandSlowMinWeight)
	{
		return 0.0f;
	}
	return FMath::Clamp(SandMaxSlow, 0.0f, 0.9f) * FMath::Clamp(Weight, 0.0f, 1.0f);
}

void AEdenPlayerCharacter::UpdateSnowAndTrail(float DeltaTime)
{
	UWorld* World = GetWorld();
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!World || !MoveComp)
	{
		return;
	}

	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
	const FVector FootPos = GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight);

	float TargetSinkCm = 0.0f;
	float TargetSandSlow = 0.0f;
	FVector SurfaceNormal = FVector::UpVector;

	if (MoveComp->IsMovingOnGround() && MoveComp->CurrentFloor.bBlockingHit)
	{
		const FHitResult& FloorHit = MoveComp->CurrentFloor.HitResult;
		SurfaceNormal = FloorHit.ImpactNormal;
		TargetSinkCm = ComputeSnowDepthAt(FloorHit.ImpactPoint, SurfaceNormal, FloorHit.GetActor());
		TargetSandSlow = ComputeSandSlowAt(FloorHit.ImpactPoint, FloorHit.GetActor(), &CurrentSandWeight);
	}
	else
	{
		CurrentSandWeight = 0.0f;
	}

	// Smooth snow sink capped strictly at waist height (MaxSnowSinkCm)
	CurrentSnowSinkCm = FMath::FInterpTo(CurrentSnowSinkCm, TargetSinkCm, DeltaTime, 6.0f);
	CurrentSnowSinkCm = FMath::Clamp(CurrentSnowSinkCm, 0.0f, MaxSnowSinkCm);

	if (USkeletalMeshComponent* CharMesh = GetMesh())
	{
		if (!bCapturedBaseMeshLocation)
		{
			BaseMeshRelativeLocation = CharMesh->GetRelativeLocation();
			bCapturedBaseMeshLocation = true;
		}
		FVector NewRel = BaseMeshRelativeLocation;
		NewRel.Z = BaseMeshRelativeLocation.Z - CurrentSnowSinkCm;
		CharMesh->SetRelativeLocation(NewRel);
	}

	// Deep-snow slow debuff: 0 below DeepSnowSlowMinDepthCm, linear up to DeepSnowMaxSlow at DeepSnowSlowMaxDepthCm,
	// eased (~0.3 s) and applied as a multiplier on whatever base MaxWalkSpeed is currently set (bow draw, sprint, ...).
	{
		float TargetSlow = 0.0f;
		if (DeepSnowSlowMaxDepthCm > DeepSnowSlowMinDepthCm && TargetSinkCm >= DeepSnowSlowMinDepthCm)
		{
			const float Alpha = FMath::Clamp((TargetSinkCm - DeepSnowSlowMinDepthCm) / (DeepSnowSlowMaxDepthCm - DeepSnowSlowMinDepthCm), 0.0f, 1.0f);
			TargetSlow = FMath::Clamp(DeepSnowMaxSlow, 0.0f, 0.9f) * Alpha;
		}
		// Sand slow shares the same easing and base-speed bookkeeping; snow and sand never overlap, so the larger one wins.
		TargetSlow = FMath::Max(TargetSlow, TargetSandSlow);
		constexpr float SnowSlowEaseSpeed = 10.0f; // FInterpTo rate: ~0.3 s to settle
		CurrentSnowSlow = FMath::FInterpTo(CurrentSnowSlow, TargetSlow, DeltaTime, SnowSlowEaseSpeed);
		if (TargetSlow <= 0.0f && CurrentSnowSlow < 0.001f)
		{
			CurrentSnowSlow = 0.0f;
		}

		// If anything else wrote MaxWalkSpeed since our last write, that value is the new base speed.
		const float CurrentSpeed = MoveComp->MaxWalkSpeed;
		if (SnowAppliedWalkSpeed < 0.0f || !FMath::IsNearlyEqual(CurrentSpeed, SnowAppliedWalkSpeed, 0.01f))
		{
			SnowBaseWalkSpeed = CurrentSpeed;
		}
		const float NewSpeed = SnowBaseWalkSpeed * (1.0f - CurrentSnowSlow);
		MoveComp->MaxWalkSpeed = NewSpeed;
		SnowAppliedWalkSpeed = NewSpeed;
	}

	// Update MPC_EdenSnow with live foot position & normalized snow depth
	if (SnowMPC)
	{
		if (UMaterialParameterCollectionInstance* MPCInst = World->GetParameterCollectionInstance(SnowMPC))
		{
			const float DepthNorm = (MaxSnowSinkCm > 1.0f) ? FMath::Clamp(CurrentSnowSinkCm / MaxSnowSinkCm, 0.0f, 1.0f) : 0.0f;
			MPCInst->SetVectorParameterValue(FName(TEXT("PlayerPos")), FLinearColor(FootPos.X, FootPos.Y, FootPos.Z, DepthNorm));
		}
	}

	// Stamp persistent carved snow trail whenever snow is ankle/knee/waist deep (>= 16cm)!
	if (CurrentSnowSinkCm >= 16.0f && SnowTrailDecalMaterial)
	{
		const float DistSq = bHasLastSnowTrail ? FVector::DistSquared2D(FootPos, LastSnowTrailLocation) : FLT_MAX;
		if (DistSq >= SnowTrailSpacingCm * SnowTrailSpacingCm)
		{
			FVector MoveDir = GetVelocity();
			MoveDir.Z = 0.0f;
			const float Yaw = (MoveDir.SizeSquared2D() > 25.0f) ? MoveDir.Rotation().Yaw : GetActorRotation().Yaw;

			const float DepthFrac = FMath::Clamp(CurrentSnowSinkCm / FMath::Max(1.0f, MaxSnowSinkCm), 0.3f, 1.0f);
			const FVector DecalSize(85.0f, 48.0f + 22.0f * DepthFrac, 58.0f + 24.0f * DepthFrac);
			const FRotator DecalRot(-90.0f, Yaw, 0.0f);

			constexpr int32 MaxTrailDecals = 96;
			UDecalComponent* Decal = nullptr;
			if (SnowTrailDecalPool.Num() < MaxTrailDecals)
			{
				Decal = UGameplayStatics::SpawnDecalAtLocation(
					World,
					SnowTrailDecalMaterial,
					DecalSize,
					FootPos,
					DecalRot,
					0.0f
				);
				if (Decal)
				{
					Decal->SetFadeScreenSize(0.0005f);
					SnowTrailDecalPool.Add(Decal);
				}
			}
			else
			{
				Decal = SnowTrailDecalPool[SnowTrailPoolIndex % MaxTrailDecals];
				SnowTrailPoolIndex = (SnowTrailPoolIndex + 1) % MaxTrailDecals;
				if (IsValid(Decal))
				{
					Decal->SetWorldLocationAndRotation(FootPos, DecalRot);
					Decal->DecalSize = DecalSize;
					Decal->MarkRenderStateDirty();
				}
			}

			LastSnowTrailLocation = FootPos;
			bHasLastSnowTrail = true;
		}
	}
}
