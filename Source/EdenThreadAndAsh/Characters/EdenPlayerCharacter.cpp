#include "Characters/EdenPlayerCharacter.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Weapons/EdenDeerCombatComponent.h"
#include "Camera/CameraComponent.h"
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

	// Stamina regeneration
	if (!bIsDodging && CurrentStamina < MaxStamina)
	{
		CurrentStamina = FMath::Min(MaxStamina, CurrentStamina + (StaminaRegenRate * DeltaTime));
	}

	// Animate crisp 360-degree barrel roll on sideways Zenitsu Blitz Dash-Roll (restores exact BaseMeshRelRot on finish)
	if (bBlitzRolling)
	{
		BlitzRollElapsed += DeltaTime;
		const float Alpha = FMath::Clamp(BlitzRollElapsed / FMath::Max(0.05f, BlitzRollDuration), 0.0f, 1.0f);
		if (USkeletalMeshComponent* CharMesh = GetMesh())
		{
			if (Alpha >= 1.0f)
			{
				CharMesh->SetRelativeRotation(BaseMeshRelRot);
				bBlitzRolling = false;
			}
			else
			{
				const float Ease = 1.0f - (1.0f - Alpha) * (1.0f - Alpha);
				FRotator R = BaseMeshRelRot;
				R.Pitch += 360.0f * Ease * BlitzRollSign;
				CharMesh->SetRelativeRotation(R);
			}
		}
		else
		{
			bBlitzRolling = false;
		}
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
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &AEdenPlayerCharacter::PerformDodge);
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
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AEdenPlayerCharacter::HandleFaceXPressed);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Released, this, &AEdenPlayerCharacter::HandleFaceXReleased);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AEdenPlayerCharacter::HandleFaceYPressed);
		PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Released, this, &AEdenPlayerCharacter::HandleFaceYReleased);
	}
}

void AEdenPlayerCharacter::HandleJumpPressed()
{
	if (bIsDodging) { return; }
	Jump();
}

void AEdenPlayerCharacter::HandleJumpReleased()
{
	StopJumping();
}

void AEdenPlayerCharacter::HandleBlitzDashPressed()
{
	// Ignore B button while game is paused in the Warden Menu (B closes the menu)
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->IsPaused()) { return; }
	}
	PerformDodge();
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
	SpawnArrow(2.5f * ChargeMult, 1.5f, 0.0f);
}

void AEdenPlayerCharacter::Move(const FInputActionValue& Value)
{
	if (bIsDodging) return;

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
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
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

		// Trigger crisp 360-degree sideways Dash-Roll
		if (USkeletalMeshComponent* CharMesh = GetMesh())
		{
			if (!bBlitzRolling)
			{
				BaseMeshRelRot = CharMesh->GetRelativeRotation();
			}
			bBlitzRolling = true;
			BlitzRollElapsed = 0.0f;
			BlitzRollDuration = 0.24f;
			BlitzRollSign = SideSign;
		}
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

	// Escalating Zenitsu Blitz burst speed (1950 -> 2450 cm/s on chained zig-zags!)
	const float BlitzSpeed = 1950.0f + (BlitzComboCount - 1) * 165.0f;
	const FVector LaunchVelocity = BlitzDir * BlitzSpeed + FVector(0.f, 0.f, 95.f);
	LaunchCharacter(LaunchVelocity, true, true);

	if (UWorld* W = GetWorld())
	{
		AEdenMagicVfxActor::SpawnEffect(W, EEdenVfxPreset::WindGustRings, GetActorLocation() - BlitzDir * 45.0f, -BlitzDir, 240.0f + BlitzComboCount * 35.0f);
		if (bSidewaysBlitz)
		{
			// Golden-electric flash spark at each zig-zag pivot point
			AEdenMagicVfxActor::SpawnEffect(W, EEdenVfxPreset::FireboltBurst, GetActorLocation(), BlitzDir, 130.0f);
		}
	}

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
