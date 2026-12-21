#include "Magic/EnzzoMagicComponent.h"
#include "Input/EdenHaptics.h"
#include "Magic/EnzzoMagicProjectile.h"
#include "Magic/EnzzoGravityField.h"
#include "Magic/EnzzoGrimoireActor.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenDestructibleStructure.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Bosses/EdenBossCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

UEnzzoMagicComponent::UEnzzoMagicComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MC(TEXT("/Game/Magic/Input/IMC_EnzzoMagic.IMC_EnzzoMagic"));
	if (MC.Succeeded())
	{
		MagicContext = MC.Object;
	}

#define FIND_ACTION(Prop, Path) \
	{ \
		static ConstructorHelpers::FObjectFinder<UInputAction> Finder(TEXT(Path)); \
		if (Finder.Succeeded()) { Prop = Finder.Object; } \
	}
	FIND_ACTION(GrimoireAction, "/Game/Magic/Input/IA_EnzzoMagicGrimoire.IA_EnzzoMagicGrimoire")
	FIND_ACTION(CycleAction,    "/Game/Magic/Input/IA_EnzzoMagicCycle.IA_EnzzoMagicCycle")
	FIND_ACTION(CastAction,     "/Game/Magic/Input/IA_EnzzoMagicCast.IA_EnzzoMagicCast")
	FIND_ACTION(EmberAction,    "/Game/Magic/Input/IA_EnzzoRuneEmber.IA_EnzzoRuneEmber")
	FIND_ACTION(TideAction,     "/Game/Magic/Input/IA_EnzzoRuneTide.IA_EnzzoRuneTide")
	FIND_ACTION(VoidAction,     "/Game/Magic/Input/IA_EnzzoRuneVoid.IA_EnzzoRuneVoid")
#undef FIND_ACTION

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> F(TEXT("/Game/Magic/VFX/NS_Enzzo_FireTrail.NS_Enzzo_FireTrail"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FI(TEXT("/Game/Magic/VFX/NS_Enzzo_FireImpact.NS_Enzzo_FireImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> C(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostTrail.NS_Enzzo_FrostTrail"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CI(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostImpact.NS_Enzzo_FrostImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> G(TEXT("/Game/Magic/VFX/NS_Enzzo_GravityDistortion.NS_Enzzo_GravityDistortion"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GA(TEXT("/Game/Magic/VFX/NS_Enzzo_MagicGather.NS_Enzzo_MagicGather"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CC(TEXT("/Game/Magic/VFX/NS_Enzzo_CastingCircle.NS_Enzzo_CastingCircle"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> R(TEXT("/Game/Magic/VFX/NS_Enzzo_RuneOrbit.NS_Enzzo_RuneOrbit"));

	RegisterDefaults();
	if (Spells.Num() == 3)
	{
		Spells[0].Trail = F.Object;
		Spells[0].Impact = FI.Object;
		Spells[1].Trail = C.Object;
		Spells[1].Impact = CI.Object;
		Spells[2].Trail = nullptr;
		Spells[2].Impact = G.Object;
	}
	GatherVfx = GA.Object;
	CircleVfx = CC.Object;
	RuneVfx = R.Object;
	GravityVfx = G.Object;

	// Default authored per-spell native UE5 Mannequin montages (all hands forward at chest/shoulder height; fully editable in Details -> Magic|Animations!)
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MFire(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_Firebolt.AM_Mannequin_Spell_Firebolt"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MBurst(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_FireboltBurst.AM_Mannequin_Spell_FireboltBurst"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MGrav(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_Gravity.AM_Mannequin_Spell_Gravity"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MBlast(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_ChargedBlast.AM_Mannequin_Spell_ChargedBlast"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MSing(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_Singularity.AM_Mannequin_Spell_Singularity"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MWind(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_Wind.AM_Mannequin_Spell_Wind"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MFrost(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_Frost.AM_Mannequin_Spell_Frost"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MExpChg(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_Explosion.AM_Mannequin_Spell_Explosion"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> MExpRel(TEXT("/Game/Characters/Mannequins/Anims/Custom/AM_Mannequin_Spell_ExplosionRelease.AM_Mannequin_Spell_ExplosionRelease"));
	if (MFire.Succeeded())   { FireboltMontage = MFire.Object; }
	if (MBurst.Succeeded())  { ChannelLoopMontage = MBurst.Object; }
	if (MGrav.Succeeded())   { GravityMontage = MGrav.Object; }
	if (MBlast.Succeeded())  { ChargedBlastMontage = MBlast.Object; }
	if (MSing.Succeeded())   { SingularityMontage = MSing.Object; DualPalmChannelMontage = MSing.Object; }
	if (MWind.Succeeded())   { WindMontage = MWind.Object; }
	if (MFrost.Succeeded())  { FrostMontage = MFrost.Object; }
	if (MExpChg.Succeeded()) { ExplosionChargeMontage = MExpChg.Object; }
	if (MExpRel.Succeeded()) { ExplosionDetonateMontage = MExpRel.Object; }
}

void UEnzzoMagicComponent::RegisterDefaults()
{
	Spells.Reset();

	FEnzzoSpellDefinition FireDef;
	FireDef.Element = EEnzzoElement::Fire;
	FireDef.DisplayName = TEXT("Firebolt");
	FireDef.StaminaCost = FireboltStaminaCost;
	FireDef.Cooldown = FEnzzoMagicLabConfig::FireboltCooldown;
	FireDef.BaseDamage = FEnzzoMagicLabConfig::FireboltDamage;
	Spells.Add(FireDef);

	FEnzzoSpellDefinition FrostDef;
	FrostDef.Element = EEnzzoElement::Frost;
	FrostDef.DisplayName = TEXT("Charged Blast");
	FrostDef.StaminaCost = ChargedBlastStaminaCost;
	FrostDef.Cooldown = FEnzzoMagicLabConfig::ChargedBlastCooldown;
	FrostDef.BaseDamage = FEnzzoMagicLabConfig::BlastMaxDamage;
	Spells.Add(FrostDef);

	FEnzzoSpellDefinition GravDef;
	GravDef.Element = EEnzzoElement::Gravity;
	GravDef.DisplayName = TEXT("Gravity");
	GravDef.StaminaCost = GravityThrowStaminaCost;
	GravDef.Cooldown = FEnzzoMagicLabConfig::GravityCooldown;
	GravDef.BaseDamage = 0.0f;
	Spells.Add(GravDef);
}

void UEnzzoMagicComponent::BeginPlay()
{
	Super::BeginPlay();

	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				AddMagicMappingContext(Sub);
			}
		}
	}
	UpdateTickState();
}

void UEnzzoMagicComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	CancelActiveCast();
	ClearDramaticScreenShake();
	HideVisualHelpers();

	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				if (MagicContext)
				{
					Sub->RemoveMappingContext(MagicContext);
				}
			}
		}
	}

	Super::EndPlay(Reason);
}

void UEnzzoMagicComponent::AddMagicMappingContext(UEnhancedInputLocalPlayerSubsystem* Subsystem)
{
	if (Subsystem && MagicContext)
	{
		Subsystem->AddMappingContext(MagicContext, 1);
	}
}

void UEnzzoMagicComponent::BindMagicInput(UEnhancedInputComponent* Input)
{
	if (!Input)
	{
		return;
	}
	if (GrimoireAction)
	{
		Input->BindAction(GrimoireAction, ETriggerEvent::Started, this, &UEnzzoMagicComponent::OnGrimoire);
	}
	if (CycleAction)
	{
		Input->BindAction(CycleAction, ETriggerEvent::Started, this, &UEnzzoMagicComponent::OnCycle);
	}
	if (CastAction)
	{
		Input->BindAction(CastAction, ETriggerEvent::Started, this, &UEnzzoMagicComponent::OnCastStarted);
		Input->BindAction(CastAction, ETriggerEvent::Completed, this, &UEnzzoMagicComponent::OnCastReleased);
		Input->BindAction(CastAction, ETriggerEvent::Canceled, this, &UEnzzoMagicComponent::OnCastReleased);
	}
	if (EmberAction)
	{
		Input->BindAction(EmberAction, ETriggerEvent::Started, this, &UEnzzoMagicComponent::OnEmberStarted);
		Input->BindAction(EmberAction, ETriggerEvent::Completed, this, &UEnzzoMagicComponent::OnEmberReleased);
		Input->BindAction(EmberAction, ETriggerEvent::Canceled, this, &UEnzzoMagicComponent::OnEmberReleased);
	}
	if (TideAction)
	{
		Input->BindAction(TideAction, ETriggerEvent::Started, this, &UEnzzoMagicComponent::OnTideStarted);
		Input->BindAction(TideAction, ETriggerEvent::Completed, this, &UEnzzoMagicComponent::OnTideReleased);
		Input->BindAction(TideAction, ETriggerEvent::Canceled, this, &UEnzzoMagicComponent::OnTideReleased);
	}
	if (VoidAction)
	{
		Input->BindAction(VoidAction, ETriggerEvent::Started, this, &UEnzzoMagicComponent::OnVoidStarted);
	}
}

// ---- Input handlers ----

void UEnzzoMagicComponent::OnGrimoire(const FInputActionValue&)
{
	if (const AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(GetOwner()))
	{
		if (!Hero->bCanUseMagic)
		{
			return;
		}
	}
	ToggleMagicStance();
}
void UEnzzoMagicComponent::OnCycle(const FInputActionValue&) { CycleSpell(); }
void UEnzzoMagicComponent::OnCastStarted(const FInputActionValue&) { BeginCast(); }
void UEnzzoMagicComponent::OnCastReleased(const FInputActionValue&) { ReleaseCast(); }

void UEnzzoMagicComponent::OnEmberStarted(const FInputActionValue&)
{
	if (bMagicStanceActive)
	{
		PressLabRune(EEnzzoRuneKey::Vael);
	}
	else
	{
		AddRune(EEnzzoRune::Ember);
	}
}

void UEnzzoMagicComponent::OnEmberReleased(const FInputActionValue&)
{
	if (bMagicStanceActive)
	{
		ReleaseLabRune(EEnzzoRuneKey::Vael);
	}
}

void UEnzzoMagicComponent::OnTideStarted(const FInputActionValue&)
{
	if (bMagicStanceActive)
	{
		PressLabRune(EEnzzoRuneKey::Orun);
	}
	else
	{
		AddRune(EEnzzoRune::Tide);
	}
}

void UEnzzoMagicComponent::OnTideReleased(const FInputActionValue&)
{
	if (bMagicStanceActive)
	{
		ReleaseLabRune(EEnzzoRuneKey::Orun);
	}
}

void UEnzzoMagicComponent::OnVoidStarted(const FInputActionValue&)
{
	AddRune(EEnzzoRune::Void);
}

// ---- Magic Stance & Grimoire ----

void UEnzzoMagicComponent::SetMagicStanceActive(bool bActive)
{
	if (bMagicStanceActive == bActive)
	{
		return;
	}
	bMagicStanceActive = bActive;
	bGrimoireOpen = bActive;

	if (!bMagicStanceActive)
	{
		CancelActiveCast();
		RuneRecognizer.Reset();
		CandidatePrimitive.Reset();
		HideVisualHelpers();
	}
	else
	{
		EnsureVisualHelpers();
	}

	if (!Grimoire && GetWorld() && GetOwner() && bGrimoireOpen)
	{
		const FVector SpawnLoc = GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 95.0f + FVector(0.0f, 0.0f, 95.0f);
		Grimoire = GetWorld()->SpawnActor<AEnzzoGrimoireActor>(SpawnLoc, GetOwner()->GetActorRotation());
		if (Grimoire)
		{
			Grimoire->AttachToActor(GetOwner(), FAttachmentTransformRules::KeepWorldTransform);
			Grimoire->SetSelection(SelectedElement);
		}
	}
	if (Grimoire)
	{
		Grimoire->SetOpen(bGrimoireOpen);
		Grimoire->SetActorHiddenInGame(!bGrimoireOpen);
	}

	UpdateTickState();
	OnMagicStanceChanged.Broadcast(bMagicStanceActive);
}

void UEnzzoMagicComponent::ToggleMagicStance()
{
	if (const AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(GetOwner()))
	{
		if (!Hero->bCanUseMagic)
		{
			SetMagicStanceActive(false);
			return;
		}
	}
	SetMagicStanceActive(!bMagicStanceActive);
}

void UEnzzoMagicComponent::ToggleGrimoire()
{
	ToggleMagicStance();
}

void UEnzzoMagicComponent::SelectLabSpell(EEnzzoMagicLabSpell Spell)
{
	if (Spell == EEnzzoMagicLabSpell::Count)
	{
		return;
	}
	SelectedLabSpell = Spell;
	SyncElementFromLabSpell();
	if (Grimoire)
	{
		Grimoire->SetLabSpellSelection(SelectedLabSpell);
	}
}

void UEnzzoMagicComponent::CycleSpell()
{
	const int32 Next = (static_cast<int32>(SelectedLabSpell) + 1) % static_cast<int32>(EEnzzoMagicLabSpell::Count);
	SelectLabSpell(static_cast<EEnzzoMagicLabSpell>(Next));
}

void UEnzzoMagicComponent::SyncElementFromLabSpell()
{
	switch (SelectedLabSpell)
	{
	case EEnzzoMagicLabSpell::Firebolt:
	case EEnzzoMagicLabSpell::Explosion:
		SelectedElement = EEnzzoElement::Fire;
		break;
	case EEnzzoMagicLabSpell::Gravity:
	case EEnzzoMagicLabSpell::Singularity:
		SelectedElement = EEnzzoElement::Gravity;
		break;
	case EEnzzoMagicLabSpell::ChargedBlast:
	case EEnzzoMagicLabSpell::Wind:
	case EEnzzoMagicLabSpell::Frost:
	default:
		SelectedElement = EEnzzoElement::Frost;
		break;
	}
}

void UEnzzoMagicComponent::SetState(EEnzzoCastState NewState)
{
	CastState = NewState;
}

// ---- Unified Cast Entry Points ----

void UEnzzoMagicComponent::BeginCast()
{
	if (!bMagicStanceActive)
	{
		return;
	}
	switch (SelectedLabSpell)
	{
	case EEnzzoMagicLabSpell::Firebolt:     BeginFireboltHold(); break;
	case EEnzzoMagicLabSpell::Gravity:      BeginGravity(); break;
	case EEnzzoMagicLabSpell::ChargedBlast: BeginCharge(); break;
	case EEnzzoMagicLabSpell::Singularity:  BeginSingularity(); break;
	case EEnzzoMagicLabSpell::Wind:         BeginWind(); break;
	case EEnzzoMagicLabSpell::Frost:        BeginFrost(); break;
	case EEnzzoMagicLabSpell::Explosion:    BeginExplosionCharge(); break;
	default: break;
	}
}

void UEnzzoMagicComponent::ReleaseCast()
{
	if (bHoldingFirebolt || bChannelingFireboltBurst)
	{
		EndFireboltHold();
	}
	if (bSeeking || HeldPrimitive.IsValid())
	{
		EndGravity();
	}
	if (bCharging)
	{
		EndCharge();
	}
	if (ActiveSingularity.IsValid())
	{
		EndSingularity();
	}
	if (bChannelingWind)
	{
		EndWind();
	}
	if (bPouringFrost)
	{
		EndFrost();
	}
	if (bChargingExplosion)
	{
		EndExplosionCharge();
	}
}

void UEnzzoMagicComponent::InterruptCast()
{
	if (IsChannelingSpell())
	{
		CancelActiveCast();
		SetState(EEnzzoCastState::Interrupted);
	}
}

void UEnzzoMagicComponent::CancelActiveCast()
{
	bSeeking = false;
	bCharging = false;
	bChargingExplosion = false;
	bChannelingWind = false;
	bHoldingFirebolt = false;
	bChannelingFireboltBurst = false;
	FireboltHoldTimer = 0.0f;
	FireboltBurstTimer = 0.0f;
	ChannelHoldSeconds = 0.0f;
	WindPulseTimer = 0.0f;
	ChargeSeconds = 0.0f;
	ReleaseHeldPrimitive(false);
	if (ActiveSingularity.IsValid())
	{
		ActiveSingularity->Destroy();
		ActiveSingularity.Reset();
	}
	EndFrost();
	if (ActiveExplosionSigilVfx)
	{
		ActiveExplosionSigilVfx->DeactivateImmediate();
		ActiveExplosionSigilVfx->DestroyComponent();
		ActiveExplosionSigilVfx = nullptr;
	}
	if (AEdenMagicVfxActor* ChargeFx = ActiveExplosionChargeVfx.Get())
	{
		ChargeFx->Destroy();
		ActiveExplosionChargeVfx.Reset();
	}
	if (ExplosionSigilMesh)
	{
		ExplosionSigilMesh->SetVisibility(false);
	}
	if (ActiveChannelCircleFront)     { ActiveChannelCircleFront->SetVisibility(false); }
	if (ActiveChannelCircleBack)      { ActiveChannelCircleBack->SetVisibility(false); }
	if (ActiveChannelCircleLeftFront) { ActiveChannelCircleLeftFront->SetVisibility(false); }
	if (ActiveChannelCircleLeftBack)  { ActiveChannelCircleLeftBack->SetVisibility(false); }
	FireboltHandCircleTimer = 0.0f;
	StopChannelMontage();
	SetState(EEnzzoCastState::Idle);
	UpdateTickState();
}

// ---- Owl Mage MP Pool & Continuous Channeling ----

bool UEnzzoMagicComponent::IsChannelingSpell() const
{
	return bCharging || bChargingExplosion || bPouringFrost || bChannelingWind || bChannelingFireboltBurst || bSeeking || HeldPrimitive.IsValid() || ActiveSingularity.IsValid();
}

float UEnzzoMagicComponent::GetSpellCooldownRemaining(EEnzzoMagicLabSpell Spell) const
{
	const int32 Idx = static_cast<int32>(Spell);
	return (Idx >= 0 && Idx < FEnzzoMagicLabConfig::NumSpells) ? FMath::Max(0.0f, Cooldowns[Idx]) : 0.0f;
}

float UEnzzoMagicComponent::GetActiveSpellCooldownRemaining() const
{
	return GetSpellCooldownRemaining(SelectedLabSpell);
}

float UEnzzoMagicComponent::GetHoldPowerMultiplier(bool& bOutPerfectWindow) const
{
	bOutPerfectWindow = false;
	if (bChannelingFireboltBurst || bHoldingFirebolt)
	{
		return FireboltBurstDamageScale;
	}
	if (ChannelHoldSeconds <= 0.05f || MaxMP <= 0.0f)
	{
		return 1.0f;
	}
	const float ThresholdMP = MaxMP * FMath::Clamp(PerfectTimingMPThresholdRatio, 0.05f, 0.45f);
	// Perfect-Timing Sweet Spot activates RIGHT BEFORE MP runs out (0 < CurrentMP <= ThresholdMP)!
	if (ChannelHoldSeconds >= 0.35f && CurrentMP > 0.0f && CurrentMP <= ThresholdMP)
	{
		bOutPerfectWindow = true;
		return PerfectTimingMultiplier;
	}
	// Before hitting the pre-empty sweet spot, holding progressively ramps power 1.0x -> 1.45x as MP drains
	const float DrainDenom = FMath::Max(1.0f, MaxMP - ThresholdMP);
	const float DrainAlpha = FMath::Clamp((MaxMP - CurrentMP) / DrainDenom, 0.0f, 1.0f);
	return FMath::Lerp(1.0f, 1.45f, DrainAlpha);
}

void UEnzzoMagicComponent::UpdateDramaticScreenShake(float DeltaTime)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor) { return; }

	bool bInPerfect = false;
	GetHoldPowerMultiplier(bInPerfect);
	const bool bActiveWindow = bInPerfect && IsChannelingSpell() && !bChannelingFireboltBurst;

	if (PerfectReleaseShakeTimer > 0.0f)
	{
		PerfectReleaseShakeTimer = FMath::Max(0.0f, PerfectReleaseShakeTimer - DeltaTime);
	}

	if (!bActiveWindow && PerfectReleaseShakeTimer <= 0.0f)
	{
		ClearDramaticScreenShake();
		return;
	}

	UCameraComponent* Cam = ShakenCamera.Get();
	if (!Cam)
	{
		Cam = OwnerActor->FindComponentByClass<UCameraComponent>();
		if (!Cam) { return; }
		ShakenCamera = Cam;
		SavedCameraBaseRelLoc = Cam->GetRelativeLocation();
	}

	float Amp = 0.0f;
	if (bActiveWindow)
	{
		const float ThresholdMP = FMath::Max(1.0f, MaxMP * PerfectTimingMPThresholdRatio);
		// Rises from 75% to 135% amplitude as MP approaches 0 for dramatic tension!
		const float Urgency = 1.0f - FMath::Clamp(CurrentMP / ThresholdMP, 0.0f, 1.0f);
		Amp = PerfectWindowShakeAmplitudeCm * FMath::Lerp(0.75f, 1.35f, Urgency);
	}
	if (PerfectReleaseShakeTimer > 0.0f)
	{
		const float Decay = FMath::Clamp(PerfectReleaseShakeTimer / 0.28f, 0.0f, 1.0f);
		Amp = FMath::Max(Amp, PerfectReleaseShakeAmplitudeCm * Decay * Decay);
	}

	const float T = VisualTime;
	const FVector ShakeOffset(
		FMath::Sin(T * 43.0f) * Amp * 0.45f,
		FMath::Sin(T * 57.0f + 1.3f) * Amp,
		FMath::Cos(T * 49.0f + 0.7f) * Amp * 0.85f);
	Cam->SetRelativeLocation(SavedCameraBaseRelLoc + ShakeOffset);
	bCameraShakeApplied = true;
}

void UEnzzoMagicComponent::ClearDramaticScreenShake()
{
	if (!bCameraShakeApplied) { return; }
	if (UCameraComponent* Cam = ShakenCamera.Get())
	{
		Cam->SetRelativeLocation(SavedCameraBaseRelLoc);
	}
	bCameraShakeApplied = false;
	ShakenCamera.Reset();
}

bool UEnzzoMagicComponent::ConsumeMP(float Amount)
{
	if (Amount <= 0.0f) { return true; }
	if (CurrentMP < Amount) { return false; }
	CurrentMP = FMath::Max(0.0f, CurrentMP - Amount);
	MPRegenCooldown = MPRegenDelaySec;
	return true;
}

float UEnzzoMagicComponent::GetActiveChannelMPDrainPerSec() const
{
	if (bChannelingFireboltBurst)    { return 0.0f; } // Burst shots consume FireboltBurstMPCost per bolt
	if (bChargingExplosion)          { return 18.0f; }
	if (ActiveSingularity.IsValid()) { return 16.0f; }
	if (bPouringFrost)               { return 14.0f; }
	if (bChannelingWind)             { return 14.0f; }
	if (bCharging)                   { return 12.0f; }
	if (bSeeking || HeldPrimitive.IsValid()) { return 8.0f; }
	return 0.0f;
}

FLinearColor UEnzzoMagicComponent::GetChannelCircleColor() const
{
	if (bChannelingFireboltBurst || (FireboltHandCircleTimer > 0.0f && !IsChannelingSpell()))
	{
		return FLinearColor(9.2f, 3.8f, 0.55f, 1.0f); // Blazing Doctor Strange golden-orange
	}
	bool bPerfect = false;
	GetHoldPowerMultiplier(bPerfect);
	if (bPerfect && IsChannelingSpell())
	{
		return FLinearColor(12.0f, 9.2f, 2.8f, 1.0f); // Radiant Perfect-Timing golden-white surge!
	}
	if (ActiveSingularity.IsValid()) { return FLinearColor(5.8f, 1.5f, 9.8f, 1.0f); } // Deep violet
	if (bPouringFrost)               { return FLinearColor(1.4f, 5.5f, 9.2f, 1.0f); } // Icy cyan
	if (bChannelingWind)             { return FLinearColor(2.2f, 7.2f, 4.8f, 1.0f); } // Emerald-white
	if (bCharging)                   { return FLinearColor(8.2f, 4.2f, 9.5f, 1.0f); } // Arcane violet-gold
	return FLinearColor(2.0f, 6.2f, 8.8f, 1.0f); // Telekinesis cyan
}

FVector UEnzzoMagicComponent::ResolveHandWorldPos(bool bRightHand) const
{
	if (const ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (const USkeletalMeshComponent* Mesh = Char->GetMesh())
		{
			static const FName RightNames[3] = { TEXT("hand_r"), TEXT("RightHand"), TEXT("mixamorig:RightHand") };
			static const FName LeftNames[3]  = { TEXT("hand_l"), TEXT("LeftHand"),  TEXT("mixamorig:LeftHand") };
			const FName* Names = bRightHand ? RightNames : LeftNames;
			for (int32 i = 0; i < 3; ++i)
			{
				if (Mesh->DoesSocketExist(Names[i]))
				{
					return Mesh->GetSocketLocation(Names[i]) + AimDir * 14.0f;
				}
			}
		}
		// Fallback to palm positions in front of left/right shoulders
		const FVector RightVec = FVector::CrossProduct(FVector::UpVector, AimDir).GetSafeNormal();
		return GetCastOriginWorld() + RightVec * (bRightHand ? 34.0f : -34.0f) + FVector(0.f, 0.f, -8.f);
	}
	return GetCastOriginWorld();
}

void UEnzzoMagicComponent::UpdateMP(float DeltaTime)
{
	if (IsChannelingSpell())
	{
		const float Drain = GetActiveChannelMPDrainPerSec() * DeltaTime;
		CurrentMP = FMath::Max(0.0f, CurrentMP - Drain);
		MPRegenCooldown = MPRegenDelaySec;
		if (CurrentMP <= 0.0f)
		{
			// Out of MP: spell FAILS (interrupts & cancels cleanly without firing/detonating!)
			InterruptCast();
		}
		return;
	}

	if (CurrentMP < MaxMP)
	{
		if (MPRegenCooldown > 0.0f)
		{
			MPRegenCooldown = FMath::Max(0.0f, MPRegenCooldown - DeltaTime);
		}
		else
		{
			CurrentMP = FMath::Min(MaxMP, CurrentMP + MPRegenPerSec * DeltaTime);
		}
	}
}

void UEnzzoMagicComponent::PlayMagicMontage(UAnimMontage* Montage, float PlayRate)
{
	if (!Montage) { return; }
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		Char->PlayAnimMontage(Montage, PlayRate);
	}
}

void UEnzzoMagicComponent::StopChannelMontage()
{
	if (UAnimMontage* M = ActiveChannelMontage.Get())
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (USkeletalMeshComponent* Mesh = Char->GetMesh())
			{
				if (UAnimInstance* AnimInst = Mesh->GetAnimInstance())
				{
					AnimInst->Montage_Stop(0.20f, M);
				}
			}
		}
	}
	ActiveChannelMontage.Reset();
}

void UEnzzoMagicComponent::BeginWind()
{
	if (bChannelingWind || CurrentMP < 2.0f) { return; }
	bChannelingWind = true;
	WindPulseTimer = 0.0f;
	SetState(EEnzzoCastState::Casting);
	EnsureVisualHelpers();
	ActiveChannelMontage = WindMontage ? WindMontage : (DualPalmChannelMontage ? DualPalmChannelMontage : ChannelLoopMontage);
	PlayMagicMontage(ActiveChannelMontage.Get(), 1.0f);
	CastWind();
	UpdateTickState();
}

void UEnzzoMagicComponent::EndWind()
{
	if (!bChannelingWind) { return; }
	bChannelingWind = false;
	WindPulseTimer = 0.0f;
	StopChannelMontage();
	SetState(EEnzzoCastState::Idle);
	UpdateTickState();
}

// ---- Core Enzzo Magic Lab Spells (src/game/spells.ts) ----

bool UEnzzoMagicComponent::FireFirebolt()
{
	if (Cooldowns[0] > 0.0f || bCharging || CurrentMP < FireboltMPCost)
	{
		return false;
	}

	UpdateAim();
	const FEnzzoBlastParams Params = FEnzzoMagicLabConfig::FireboltParams();
	if (!LaunchLabProjectile(EEnzzoMagicLabSpell::Firebolt, Params, FEnzzoMagicLabConfig::FireboltLifeSec))
	{
		return false;
	}

	ConsumeMP(FireboltMPCost);

	if (!FireboltMontage) { /* fallback handled by constructor */ }
	Cooldowns[0] = FEnzzoMagicLabConfig::FireboltCooldown;
	FEdenHaptics::PlayForActor(GetOwner(), EEdenHapticProfile::SpellCastLight);
	KickTimer = 0.25f;
	FireboltHandCircleTimer = 0.78f;
	EnsureVisualHelpers();
	PlayMagicMontage(FireboltMontage, 1.0f);
	SetState(EEnzzoCastState::Release);
	UpdateTickState();
	return true;
}

void UEnzzoMagicComponent::BeginFireboltHold()
{
	bHoldingFirebolt = true;
	bChannelingFireboltBurst = false;
	FireboltHoldTimer = 0.0f;
	FireboltBurstTimer = 0.0f;
	// Tap immediately fires full-strength single Firebolt; holding past FireboltBurstDelaySec transitions into rapid weaker burst shots!
	FireFirebolt();
	UpdateTickState();
}

void UEnzzoMagicComponent::EndFireboltHold()
{
	const bool bWasBursting = bChannelingFireboltBurst;
	bHoldingFirebolt = false;
	bChannelingFireboltBurst = false;
	FireboltHoldTimer = 0.0f;
	FireboltBurstTimer = 0.0f;
	if (bWasBursting)
	{
		StopChannelMontage();
		SetState(EEnzzoCastState::Idle);
	}
	UpdateTickState();
}

bool UEnzzoMagicComponent::FireFireboltBurstShot()
{
	if (bCharging || CurrentMP < FireboltBurstMPCost)
	{
		return false;
	}

	UpdateAim();
	FEnzzoBlastParams Params = FEnzzoMagicLabConfig::FireboltParams();
	Params.Damage *= FireboltBurstDamageScale;
	Params.Impulse *= 0.65f;
	Params.RadiusM *= 0.78f;
	Params.SpeedMps *= 1.12f;

	if (!LaunchLabProjectile(EEnzzoMagicLabSpell::Firebolt, Params, FEnzzoMagicLabConfig::FireboltLifeSec * 0.85f))
	{
		return false;
	}

	ConsumeMP(FireboltBurstMPCost);
	FEdenHaptics::PlayForActor(GetOwner(), EEdenHapticProfile::SpellCastLight, 0.72f);
	KickTimer = 0.14f;
	FireboltHandCircleTimer = 0.35f;
	EnsureVisualHelpers();
	SetState(EEnzzoCastState::Casting);
	UpdateTickState();
	return true;
}

void UEnzzoMagicComponent::BeginGravity()
{
	if (Cooldowns[1] > 0.0f || bCharging || CurrentMP < 2.0f)
	{
		return;
	}
	bSeeking = true;
	SetState(EEnzzoCastState::Gathering);
	EnsureVisualHelpers();
	UpdateAim();
	if (!HeldPrimitive.IsValid() && CandidatePrimitive.IsValid())
	{
		GrabPrimitive(CandidatePrimitive.Get());
	}
	UpdateTickState();
}

void UEnzzoMagicComponent::EndGravity()
{
	bSeeking = false;
	if (!HeldPrimitive.IsValid())
	{
		SetState(EEnzzoCastState::Idle);
		UpdateTickState();
		return;
	}

	UpdateAim();
	bool bPerfect = false;
	const float PowerMult = GetHoldPowerMultiplier(bPerfect);
	if (bPerfect) { PerfectReleaseFlashTimer = 1.0f; PerfectReleaseShakeTimer = 0.28f; }
	ChannelHoldSeconds = 0.0f;
	ReleaseHeldPrimitive(true, PowerMult);

	if (AEdenPlayerCharacter* Player = Cast<AEdenPlayerCharacter>(GetOwner()))
	{
		if (GravityThrowStaminaCost > 0.0f)
		{
			Player->CurrentStamina = FMath::Max(0.0f, Player->CurrentStamina - GravityThrowStaminaCost);
		}
	}

	Cooldowns[1] = FEnzzoMagicLabConfig::GravityCooldown;
	KickTimer = 0.25f;
	SetState(EEnzzoCastState::Release);
	UpdateTickState();
}

void UEnzzoMagicComponent::BeginCharge()
{
	if (Cooldowns[2] > 0.0f || bCharging || HeldPrimitive.IsValid() || CurrentMP < 2.0f)
	{
		return;
	}
	bSeeking = false;
	bCharging = true;
	ChargeSeconds = 0.0f;
	SetState(EEnzzoCastState::Charging);
	EnsureVisualHelpers();

	if (GatherVfx && GetWorld())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), GatherVfx, GetCastOriginWorld());
	}
	UpdateTickState();
}

void UEnzzoMagicComponent::EndCharge()
{
	if (!bCharging)
	{
		return;
	}
	const float Level = FEnzzoMagicRules::ChargeLevel(ChargeSeconds);
	bCharging = false;
	ChargeSeconds = 0.0f;

	UpdateAim();
	bool bPerfect = false;
	const float PowerMult = GetHoldPowerMultiplier(bPerfect);
	if (bPerfect) { PerfectReleaseFlashTimer = 1.0f; PerfectReleaseShakeTimer = 0.28f; }
	ChannelHoldSeconds = 0.0f;
	FEnzzoBlastParams Params = FEnzzoMagicRules::ComputeBlastParams(Level);
	Params.Damage *= PowerMult;
	Params.Impulse *= PowerMult;
	Params.RadiusM *= FMath::Lerp(1.0f, 1.28f, FMath::Clamp((PowerMult - 1.0f) / 0.85f, 0.0f, 1.0f));
	if (LaunchLabProjectile(EEnzzoMagicLabSpell::ChargedBlast, Params, FEnzzoMagicLabConfig::BlastLifeSec))
	{
		FEdenHaptics::PlayForActor(GetOwner(), (bPerfect || Level > 0.65f) ? EEdenHapticProfile::HeavyExplosion : EEdenHapticProfile::BowHeavyShot);
		Cooldowns[2] = FEnzzoMagicLabConfig::ChargedBlastCooldown;
		KickTimer = 0.35f;
		SetState(EEnzzoCastState::Release);
	}
	else
	{
		SetState(EEnzzoCastState::Idle);
	}
	UpdateTickState();
}

// ---- Rune Recognizer ----

void UEnzzoMagicComponent::PressLabRune(EEnzzoRuneKey RuneKey)
{
	if (!GetWorld())
	{
		return;
	}
	RuneRecognizer.Press(RuneKey, GetWorld()->GetTimeSeconds());
	if (RuneVfx && GetOwner())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), RuneVfx, GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f));
	}
	UpdateTickState();
}

void UEnzzoMagicComponent::ReleaseLabRune(EEnzzoRuneKey RuneKey)
{
	if (!GetWorld())
	{
		return;
	}
	const FEnzzoRuneCombo* Completed = RuneRecognizer.Release(RuneKey, GetWorld()->GetTimeSeconds());
	if (Grimoire)
	{
		Grimoire->SetRuneFeedback(RuneRecognizer.GetProgress(GetWorld()->GetTimeSeconds()), Completed ? Completed->Id : LastRecognizedComboId);
	}
	if (Completed)
	{
		LastRecognizedComboId = Completed->Id;
		if (Completed->SpellId == TEXT("explosion"))
		{
			SelectLabSpell(EEnzzoMagicLabSpell::Explosion);
		}
		else if (Completed->SpellId == TEXT("singularity"))
		{
			SelectLabSpell(EEnzzoMagicLabSpell::Singularity);
		}
		if (CircleVfx)
		{
			if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
			{
				UNiagaraFunctionLibrary::SpawnSystemAttached(
					CircleVfx,
					Char->GetMesh(),
					TEXT("root"),
					FVector(0.0f, 0.0f, -80.0f),
					FRotator(-90.0f, 0.0f, 0.0f),
					EAttachLocation::KeepRelativeOffset,
					true);
			}
		}
		OnRuneComboTriggered.Broadcast(*Completed);
	}
}

void UEnzzoMagicComponent::AddRune(EEnzzoRune Rune)
{
	if (LegacyRunes.Num() >= 2)
	{
		LegacyRunes.RemoveAt(0);
	}
	LegacyRunes.Add(Rune);
	if (LegacyRunes.Num() == 2 && LegacyRunes[0] == LegacyRunes[1])
	{
		SelectLabSpell(Rune == EEnzzoRune::Ember
			? EEnzzoMagicLabSpell::Firebolt
			: (Rune == EEnzzoRune::Tide ? EEnzzoMagicLabSpell::ChargedBlast : EEnzzoMagicLabSpell::Gravity));
	}
}

// ---- Tick ----

void UEnzzoMagicComponent::UpdateTickState()
{
	bool bHasCooldown = false;
	for (int32 i = 0; i < FEnzzoMagicLabConfig::NumSpells; ++i)
	{
		if (Cooldowns[i] > 0.0f) { bHasCooldown = true; break; }
	}
	const bool bActive = bMagicStanceActive || IsChannelingSpell() || bHoldingFirebolt || bHasCooldown || KickTimer > 0.0f || FireboltHandCircleTimer > 0.0f || PerfectReleaseFlashTimer > 0.0f || PerfectReleaseShakeTimer > 0.0f || bCameraShakeApplied || CurrentMP < MaxMP;
	SetComponentTickEnabled(bActive);
}

void UEnzzoMagicComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	VisualTime += DeltaTime;
	if (FireboltHandCircleTimer > 0.0f)
	{
		FireboltHandCircleTimer = FMath::Max(0.0f, FireboltHandCircleTimer - DeltaTime);
	}
	if (PerfectReleaseFlashTimer > 0.0f)
	{
		PerfectReleaseFlashTimer = FMath::Max(0.0f, PerfectReleaseFlashTimer - DeltaTime);
	}
	// Firebolt Hold -> Rapid Weaker Burst Shots (opposite of other spells)
	if (bHoldingFirebolt)
	{
		FireboltHoldTimer += DeltaTime;
		if (FireboltHoldTimer >= FireboltBurstDelaySec)
		{
			if (!bChannelingFireboltBurst)
			{
				bChannelingFireboltBurst = true;
				FireboltBurstTimer = FireboltBurstIntervalSec; // Fire first burst bolt immediately upon entering burst mode
			}
			FireboltBurstTimer += DeltaTime;
			if (FireboltBurstTimer >= FireboltBurstIntervalSec)
			{
				FireboltBurstTimer = 0.0f;
				if (!FireFireboltBurstShot())
				{
					// Out of MP: burst stops cleanly
					EndFireboltHold();
				}
			}
		}
	}
	// Non-Firebolt spells accumulate ChannelHoldSeconds for progressive amplification & Perfect-Timing Sweet Spot
	if (IsChannelingSpell() && !bChannelingFireboltBurst)
	{
		ChannelHoldSeconds += DeltaTime;
	}
	else if (!bCharging && !bChargingExplosion)
	{
		ChannelHoldSeconds = 0.0f;
	}
	UpdateMP(DeltaTime);
	for (int32 i = 0; i < FEnzzoMagicLabConfig::NumSpells; ++i)
	{
		Cooldowns[i] = FMath::Max(0.0f, Cooldowns[i] - DeltaTime);
	}
	if (bChannelingWind)
	{
		WindPulseTimer += DeltaTime;
		if (WindPulseTimer >= 0.24f)
		{
			WindPulseTimer = 0.0f;
			Cooldowns[static_cast<int32>(EEnzzoMagicLabSpell::Wind)] = 0.0f;
			CastWind();
		}
	}
	if (bCharging || bChargingExplosion)
	{
		ChargeSeconds += DeltaTime;
		// Explosion now stays held (keeping all 6 sky circles active) until the player releases the button or MP runs out!
	}
	if (KickTimer > 0.0f)
	{
		KickTimer = FMath::Max(0.0f, KickTimer - DeltaTime);
	}

	if (GetWorld())
	{
		RuneRecognizer.Tick(GetWorld()->GetTimeSeconds());
	}

	if (bMagicStanceActive || bSeeking || HeldPrimitive.IsValid())
	{
		UpdateAim();
		if (bSeeking && !HeldPrimitive.IsValid() && CandidatePrimitive.IsValid())
		{
			GrabPrimitive(CandidatePrimitive.Get());
		}
		TickTelekinesis(DeltaTime);
	}

	if (bPouringFrost && ActiveFrostStreamVfx)
	{
		ActiveFrostStreamVfx->SetWorldLocationAndRotation(GetCastOriginWorld(), AimDir.Rotation());
	}

	// Movable Singularity: while player holds Singularity, smoothly follow their live aimed target/world point!
	if (ActiveSingularity.IsValid())
	{
		UpdateAim();
		const FVector DesiredSingLoc = ResolveSingularityAimPoint();
		ActiveSingularity->SetDesiredLocation(DesiredSingLoc);
	}

	// Update Magic Lab cast state machine (smallmagic/combo.js)
	FEnzzoCastFrameInput FrameInput;
	FrameInput.Gather = bCharging
		? FEnzzoMagicRules::ChargeLevel(ChargeSeconds)
		: (bChargingExplosion ? FEnzzoMagicRules::ExplosionChargeLevel(ChargeSeconds) : 0.0f);
	FrameInput.bFlow = HeldPrimitive.IsValid() || bSeeking || ActiveSingularity.IsValid() || bPouringFrost || bChannelingWind;
	FrameInput.Kick = KickTimer;
	LabCastSnapshot = FEnzzoRuneRecognizer::NextCastState(LabCastSnapshot, FrameInput, DeltaTime);

	if (IsChannelingSpell())
	{
		// Each spell plays its own unique forward-facing native Mannequin montage while channeling!
		UAnimMontage* DesiredMontage = ChannelLoopMontage.Get();
		if (bChannelingFireboltBurst)        { DesiredMontage = ChannelLoopMontage.Get(); }
		else if (bChargingExplosion)         { DesiredMontage = ExplosionChargeMontage ? ExplosionChargeMontage.Get() : DualPalmChannelMontage.Get(); }
		else if (ActiveSingularity.IsValid()){ DesiredMontage = SingularityMontage ? SingularityMontage.Get() : DualPalmChannelMontage.Get(); }
		else if (bPouringFrost)              { DesiredMontage = FrostMontage ? FrostMontage.Get() : DualPalmChannelMontage.Get(); }
		else if (bChannelingWind)            { DesiredMontage = WindMontage ? WindMontage.Get() : DualPalmChannelMontage.Get(); }
		else if (bCharging)                  { DesiredMontage = ChargedBlastMontage ? ChargedBlastMontage.Get() : DualPalmChannelMontage.Get(); }
		else if (bSeeking || HeldPrimitive.IsValid()) { DesiredMontage = GravityMontage ? GravityMontage.Get() : ChannelLoopMontage.Get(); }
		if (DesiredMontage)
		{
			if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
			{
				if (USkeletalMeshComponent* Mesh = Char->GetMesh())
				{
					if (UAnimInstance* AnimInst = Mesh->GetAnimInstance())
					{
						if (!AnimInst->Montage_IsPlaying(DesiredMontage))
						{
							ActiveChannelMontage = DesiredMontage;
							Char->PlayAnimMontage(DesiredMontage, 0.85f);
						}
					}
				}
			}
		}
	}
	else if (ActiveChannelMontage.IsValid())
	{
		StopChannelMontage();
	}

	if (bMagicStanceActive || IsChannelingSpell())
	{
		UpdateVisualHelpers(DeltaTime);
	}
	else
	{
		HideVisualHelpers();
	}

	UpdateDramaticScreenShake(DeltaTime);
	UpdateTickState();
}

// ---- Aiming & Telekinesis Internals ----

FVector UEnzzoMagicComponent::GetCastOriginWorld() const
{
	if (const ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		FVector FlatFwd(AimDir.X, AimDir.Y, 0.0f);
		if (!FlatFwd.Normalize())
		{
			FlatFwd = Char->GetActorForwardVector();
		}
		const FVector FlatRight = FVector::CrossProduct(FVector::UpVector, FlatFwd).GetSafeNormal();
		return Char->GetActorLocation()
			+ FlatFwd * 65.0f
			+ FlatRight * 28.0f
			+ FVector(0.0f, 0.0f, 52.0f);
	}
	return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
}

void UEnzzoMagicComponent::UpdateAim()
{
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return;
	}

	FVector CamLoc = OwnerActor->GetActorLocation() + FVector(0.0f, 0.0f, 70.0f);
	FVector CamDir = OwnerActor->GetActorForwardVector();

	// Use the exact rendered player camera viewpoint so the trace matches the center-screen crosshair.
	if (const APawn* Pawn = Cast<APawn>(OwnerActor))
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			FRotator ViewRot;
			PC->GetPlayerViewPoint(CamLoc, ViewRot);
			CamDir = ViewRot.Vector();
		}
	}
	else if (const AEdenPlayerCharacter* EdenChar = Cast<AEdenPlayerCharacter>(OwnerActor))
	{
		if (EdenChar->FollowCamera)
		{
			CamLoc = EdenChar->FollowCamera->GetComponentLocation();
			CamDir = EdenChar->FollowCamera->GetForwardVector();
		}
	}

	AimDir = CamDir.GetSafeNormal();
	// Start the aim ray just past the character plane along the camera ray so objects behind the player never steal aim.
	const float DistToCharPlane = FMath::Max(0.0f, FVector::DotProduct(OwnerActor->GetActorLocation() - CamLoc, AimDir));
	AimOrigin = CamLoc + AimDir * (DistToCharPlane + 35.0f);

	const float AimRangeCm = FEnzzoMagicLabConfig::AimRangeM * FEnzzoMagicLabConfig::MetersToCm;
	const float GravityRangeCm = FEnzzoMagicLabConfig::GravityRangeM * FEnzzoMagicLabConfig::MetersToCm;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnzzoMagicAim), false, OwnerActor);
	if (Grimoire)
	{
		Params.AddIgnoredActor(Grimoire);
	}
	if (HeldPrimitive.IsValid() && HeldPrimitive->GetOwner())
	{
		Params.AddIgnoredActor(HeldPrimitive->GetOwner());
	}

	FHitResult Hit;
	CandidatePrimitive.Reset();

	const bool bHit = World->LineTraceSingleByChannel(Hit, AimOrigin, AimOrigin + AimDir * AimRangeCm, ECC_Visibility, Params);
	if (bHit)
	{
		AimPoint = Hit.ImpactPoint;
		UPrimitiveComponent* HitPrim = Hit.GetComponent();
		if (IsComponentLiftable(HitPrim))
		{
			const float DistToPlayer = FVector::Dist(GetPrimitiveCenterWorld(HitPrim), OwnerActor->GetActorLocation());
			if (DistToPlayer <= GravityRangeCm)
			{
				CandidatePrimitive = HitPrim;
			}
		}
	}
	else
	{
		AimPoint = AimOrigin + AimDir * AimRangeCm;
	}

	if (!CandidatePrimitive.IsValid() && !HeldPrimitive.IsValid())
	{
		const float MaxAlong = bHit ? (Hit.Distance + 100.0f) : AimRangeCm;
		CandidatePrimitive = FindNearestLiftableToAim(MaxAlong);
	}
}

UPrimitiveComponent* UEnzzoMagicComponent::FindNearestLiftableToAim(float MaxAlongCm) const
{
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return nullptr;
	}

	const float GravityRangeCm = FEnzzoMagicLabConfig::GravityRangeM * FEnzzoMagicLabConfig::MetersToCm;
	const float AimAssistCm = FEnzzoMagicLabConfig::GravityAimAssistM * FEnzzoMagicLabConfig::MetersToCm;

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(EnzzoMagicAimAssist), false, OwnerActor);
	World->OverlapMultiByObjectType(
		Overlaps,
		OwnerActor->GetActorLocation(),
		FQuat::Identity,
		ObjParams,
		FCollisionShape::MakeSphere(GravityRangeCm),
		QueryParams);

	UPrimitiveComponent* Best = nullptr;
	float BestOff = MAX_flt;

	for (const FOverlapResult& O : Overlaps)
	{
		UPrimitiveComponent* Prim = O.GetComponent();
		if (!IsComponentLiftable(Prim))
		{
			continue;
		}
		const FVector Center = GetPrimitiveCenterWorld(Prim);
		if (FVector::Dist(Center, OwnerActor->GetActorLocation()) > GravityRangeCm)
		{
			continue;
		}
		const FVector Rel = Center - AimOrigin;
		const float Along = FVector::DotProduct(Rel, AimDir);
		if (Along < 50.0f || Along > MaxAlongCm)
		{
			continue;
		}
		const float OffSq = FMath::Max(0.0f, Rel.SizeSquared() - Along * Along);
		const float Off = FMath::Sqrt(OffSq);
		const FVector Half = GetPrimitiveHalfExtentsCm(Prim);
		const float Allowed = FMath::Min(90.0f, FMath::Max3(Half.X, Half.Y, Half.Z)) + AimAssistCm;
		if (Off <= Allowed && Off < BestOff)
		{
			Best = Prim;
			BestOff = Off;
		}
	}

	return Best;
}

bool UEnzzoMagicComponent::IsComponentLiftable(const UPrimitiveComponent* Prim) const
{
	if (!Prim || !Prim->IsSimulatingPhysics())
	{
		return false;
	}
	if (AActor* OwnerActor = Prim->GetOwner())
	{
		if (OwnerActor == GetOwner())
		{
			return false;
		}
		if (const IEnzzoMagicPropInterface* Prop = Cast<IEnzzoMagicPropInterface>(OwnerActor))
		{
			return Prop->IsMagicPropLiftable();
		}
	}
	return true;
}

FVector UEnzzoMagicComponent::GetPrimitiveCenterWorld(const UPrimitiveComponent* Prim) const
{
	if (!Prim)
	{
		return FVector::ZeroVector;
	}
	if (const IEnzzoMagicPropInterface* Prop = Cast<IEnzzoMagicPropInterface>(Prim->GetOwner()))
	{
		return Prop->GetMagicPropCenterWorld();
	}
	return Prim->Bounds.Origin;
}

FVector UEnzzoMagicComponent::GetPrimitiveHalfExtentsCm(const UPrimitiveComponent* Prim) const
{
	if (!Prim)
	{
		return FVector(50.0f);
	}
	if (const IEnzzoMagicPropInterface* Prop = Cast<IEnzzoMagicPropInterface>(Prim->GetOwner()))
	{
		return Prop->GetMagicPropHalfExtentsCm();
	}
	return Prim->Bounds.BoxExtent;
}

FString UEnzzoMagicComponent::GetPrimitiveLabel(const UPrimitiveComponent* Prim) const
{
	if (!Prim)
	{
		return FString();
	}
	if (const IEnzzoMagicPropInterface* Prop = Cast<IEnzzoMagicPropInterface>(Prim->GetOwner()))
	{
		return Prop->GetMagicPropLabel();
	}
	return Prim->GetOwner() ? Prim->GetOwner()->GetName() : Prim->GetName();
}

void UEnzzoMagicComponent::GrabPrimitive(UPrimitiveComponent* Prim)
{
	if (!IsComponentLiftable(Prim))
	{
		return;
	}
	HeldPrimitive = Prim;
	const FVector Center = GetPrimitiveCenterWorld(Prim);
	const float MinHoldCm = FEnzzoMagicLabConfig::GravityHoldMinM * FEnzzoMagicLabConfig::MetersToCm;
	const float MaxHoldCm = FEnzzoMagicLabConfig::GravityHoldMaxM * FEnzzoMagicLabConfig::MetersToCm;
	HoldDistanceCm = FMath::Clamp(FVector::Dist(Center, AimOrigin), MinHoldCm, MaxHoldCm);

	Prim->SetEnableGravity(false);
	Prim->WakeRigidBody();
	SetState(EEnzzoCastState::Casting);

	if (GravityVfx && GetWorld())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), GravityVfx, Center);
	}
}

void UEnzzoMagicComponent::ReleaseHeldPrimitive(bool bThrow, float PowerMultiplier)
{
	UPrimitiveComponent* Held = HeldPrimitive.Get();
	HeldPrimitive.Reset();
	if (!Held || !Held->IsSimulatingPhysics())
	{
		return;
	}

	Held->SetEnableGravity(true);
	Held->WakeRigidBody();

	if (bThrow)
	{
		const FVector Center = GetPrimitiveCenterWorld(Held);
		FVector Dir = AimPoint - Center;
		if (Dir.SizeSquared() < 2500.0f) // < 0.25 m^2
		{
			Dir = AimDir;
		}
		Dir.Normalize();

		const float Mult = FMath::Clamp(PowerMultiplier, 0.5f, 2.5f);
		const float ThrowSpeedCm = FEnzzoMagicLabConfig::GravityThrowSpeedMps * FEnzzoMagicLabConfig::MetersToCm * Mult;
		const float UpBiasCm = FEnzzoMagicLabConfig::GravityThrowUpwardBiasMps * FEnzzoMagicLabConfig::MetersToCm * FMath::Sqrt(Mult);
		FVector ThrowVel = Dir * ThrowSpeedCm;
		ThrowVel.Z += UpBiasCm;
		Held->SetPhysicsLinearVelocity(ThrowVel, false);
	}
}

void UEnzzoMagicComponent::TickTelekinesis(float DeltaTime)
{
	UPrimitiveComponent* Held = HeldPrimitive.Get();
	AActor* OwnerActor = GetOwner();
	if (!Held || !OwnerActor)
	{
		HeldPrimitive.Reset();
		return;
	}
	if (!Held->IsSimulatingPhysics())
	{
		HeldPrimitive.Reset();
		return;
	}

	const FVector Center = GetPrimitiveCenterWorld(Held);
	const float MaxRangeCm = FEnzzoMagicLabConfig::GravityRangeM * FEnzzoMagicLabConfig::MetersToCm * FEnzzoMagicLabConfig::GravityBreakRangeMultiplier;
	if (FVector::Dist(Center, OwnerActor->GetActorLocation()) > MaxRangeCm)
	{
		ReleaseHeldPrimitive(false);
		return;
	}

	FVector Target = AimOrigin + AimDir * HoldDistanceCm;
	const FVector Half = GetPrimitiveHalfExtentsCm(Held);

	// Terrain-aware floor clamp (replaces flat y=0 clamp from Magic Lab arena for Eden's 32km terrain).
	float FloorZ = OwnerActor->GetActorLocation().Z - 90.0f;
	if (UWorld* World = GetWorld())
	{
		FHitResult GroundHit;
		FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(EnzzoTelekinesisFloor), false, OwnerActor);
		if (Held->GetOwner())
		{
			GroundParams.AddIgnoredActor(Held->GetOwner());
		}
		if (World->LineTraceSingleByChannel(GroundHit, Target + FVector(0, 0, 500.0f), Target - FVector(0, 0, 2000.0f), ECC_Visibility, GroundParams))
		{
			FloorZ = GroundHit.ImpactPoint.Z;
		}
	}
	Target.Z = FMath::Max(Target.Z, FloorZ + Half.Z * 0.6f + 70.0f);

	FVector Vel = (Target - Center) * FEnzzoMagicLabConfig::GravityPullGain;
	const float MaxSpeedCm = FEnzzoMagicLabConfig::GravityMaxSpeedMps * FEnzzoMagicLabConfig::MetersToCm;
	if (Vel.SizeSquared() > MaxSpeedCm * MaxSpeedCm)
	{
		Vel = Vel.GetSafeNormal() * MaxSpeedCm;
	}
	Held->SetPhysicsLinearVelocity(Vel, false);

	const float Damp = FMath::Exp(-FEnzzoMagicLabConfig::GravityAngularDampingRate * DeltaTime);
	const FVector AngVel = Held->GetPhysicsAngularVelocityInRadians();
	Held->SetPhysicsAngularVelocityInRadians(AngVel * Damp, false);
}

bool UEnzzoMagicComponent::LaunchLabProjectile(EEnzzoMagicLabSpell Kind, const FEnzzoBlastParams& Params, float LifeSec)
{
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return false;
	}

	const FVector Start = GetCastOriginWorld();
	FVector Dir = AimPoint - Start;
	// Close-target fallback matching spells.ts line 386
	if (Dir.SizeSquared() < 25000.0f || FVector::DotProduct(Dir, AimDir) <= 0.0f)
	{
		Dir = AimDir;
	}
	Dir.Normalize();

	const FTransform SpawnTransform(Dir.Rotation(), Start);
	AEnzzoMagicProjectile* Proj = World->SpawnActorDeferred<AEnzzoMagicProjectile>(
		AEnzzoMagicProjectile::StaticClass(),
		SpawnTransform,
		OwnerActor,
		Cast<APawn>(OwnerActor),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	if (!Proj)
	{
		return false;
	}

	UNiagaraSystem* Trail = (Spells.Num() > 0 && Kind == EEnzzoMagicLabSpell::Firebolt)
		? Spells[0].Trail.Get()
		: (Spells.Num() > 1 ? Spells[1].Trail.Get() : nullptr);
	UNiagaraSystem* Impact = (Spells.Num() > 0 && Kind == EEnzzoMagicLabSpell::Firebolt)
		? Spells[0].Impact.Get()
		: (Spells.Num() > 2 ? Spells[2].Impact.Get() : nullptr);

	Proj->ConfigureLabProjectile(Kind, Params, Dir, LifeSec, Trail, Impact);
	UGameplayStatics::FinishSpawningActor(Proj, SpawnTransform);
	return true;
}

// ---- Phase 4 Extended Spells (Singularity, Wind, Frost, Explosion) ----

FVector UEnzzoMagicComponent::ResolveSingularityAimPoint(TWeakObjectPtr<AActor>* OutLockedEnemy) const
{
	if (OutLockedEnemy) { OutLockedEnemy->Reset(); }
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return AimPoint + FVector(0.f, 0.f, 240.f);
	}

	const float MaxRangeCm = FMath::Max(3600.0f, FEnzzoMagicLabConfig::SingularityCastRangeM * FEnzzoMagicLabConfig::MetersToCm);
	const float ConeCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(SingularityAimAssistHalfAngleDeg, 4.0f, 45.0f)));
	const FVector MyLoc = OwnerActor->GetActorLocation();

	AActor* BestDirectEnemy = nullptr;
	float BestDirectDot = 0.955f;
	AActor* BestConeEnemy = nullptr;
	float BestConeScore = -1e9f;

	FCollisionQueryParams LosParams(SCENE_QUERY_STAT(SingularityLOS), false, OwnerActor);
	if (ActiveSingularity.IsValid()) { LosParams.AddIgnoredActor(ActiveSingularity.Get()); }

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (!A || A == OwnerActor || A->IsHidden() || A->IsActorBeingDestroyed() || A->IsA(AEdenPlayerCharacter::StaticClass()))
		{
			continue;
		}
		const FString Cls = A->GetClass()->GetName();
		if (Cls.Contains(TEXT("NPC")) || Cls.Contains(TEXT("Camera")) || Cls.Contains(TEXT("Controller")) || Cls.Contains(TEXT("HUD")))
		{
			continue;
		}
		const bool bIsEnemy = A->IsA(ACharacter::StaticClass()) || A->IsA(APawn::StaticClass()) || Cls.Contains(TEXT("Enemy")) || Cls.Contains(TEXT("Boss"));
		if (!bIsEnemy) { continue; }

		// Skip dead BP_EdenEnemy or dead Bosses
		if (const AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(A))
		{
			if (Boss->CurrentHealth <= 0.0f) { continue; }
		}
		if (const FBoolProperty* DeadProp = CastField<FBoolProperty>(A->GetClass()->FindPropertyByName(TEXT("IsDead"))))
		{
			if (DeadProp->GetPropertyValue_InContainer(A)) { continue; }
		}

		const FVector TLoc = A->GetActorLocation() + FVector(0.f, 0.f, 65.f);
		const float Dist = FVector::Dist(MyLoc, TLoc);
		if (Dist < 120.0f || Dist > MaxRangeCm) { continue; }

		const FVector ToT = (TLoc - AimOrigin).GetSafeNormal();
		const float Dot = FVector::DotProduct(ToT, AimDir);
		if (Dot < ConeCos) { continue; }

		// Line-of-sight check so Singularity doesn't snap through solid walls
		FHitResult LosHit;
		if (World->LineTraceSingleByChannel(LosHit, AimOrigin, TLoc, ECC_Visibility, LosParams))
		{
			if (LosHit.GetActor() && LosHit.GetActor() != A)
			{
				continue;
			}
		}

		if (Dot >= BestDirectDot)
		{
			BestDirectDot = Dot;
			BestDirectEnemy = A;
		}
		const float Score = Dot * 1500.0f - Dist * 0.04f;
		if (Score > BestConeScore)
		{
			BestConeScore = Score;
			BestConeEnemy = A;
		}
	}

	// Priority 1: Enemy directly under crosshair -> Priority 2: Enemy in aim-assist cone
	AActor* ChosenEnemy = BestDirectEnemy ? BestDirectEnemy : BestConeEnemy;
	if (ChosenEnemy)
	{
		if (OutLockedEnemy) { *OutLockedEnemy = ChosenEnemy; }
		return ChosenEnemy->GetActorLocation() + FVector(0.f, 0.f, 220.f);
	}

	// Priority 3: World position under crosshair (capped at MaxRangeCm)
	FVector WorldTarget = AimPoint;
	if (FVector::Dist(MyLoc, WorldTarget) > MaxRangeCm)
	{
		WorldTarget = AimOrigin + AimDir * MaxRangeCm;
	}
	return WorldTarget + FVector(0.f, 0.f, 240.f);
}

void UEnzzoMagicComponent::BeginSingularity()
{
	const int32 Idx = static_cast<int32>(EEnzzoMagicLabSpell::Singularity);
	if (Cooldowns[Idx] > 0.0f || ActiveSingularity.IsValid() || bCharging || bChargingExplosion || CurrentMP < 2.0f)
	{
		return;
	}
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return;
	}

	UpdateAim();
	const FVector SpawnLoc = ResolveSingularityAimPoint();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = OwnerActor;
	SpawnParams.Instigator = Cast<APawn>(OwnerActor);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AEnzzoGravityField* Field = World->SpawnActor<AEnzzoGravityField>(AEnzzoGravityField::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SpawnParams);
	if (!Field)
	{
		return;
	}
	const FEdenSingularityMetrics Metrics = FEnzzoMagicRules::ComputeSingularityMetrics(SingularityUpgrades);
	Field->ConfigureSingularityWithMetrics(Metrics, GravityVfx);

	ActiveSingularity = Field;
	SetState(EEnzzoCastState::Casting);
	UpdateTickState();
}

void UEnzzoMagicComponent::EndSingularity()
{
	if (!ActiveSingularity.IsValid())
	{
		return;
	}
	bool bPerfect = false;
	const float PowerMult = GetHoldPowerMultiplier(bPerfect);
	if (bPerfect) { PerfectReleaseFlashTimer = 1.0f; PerfectReleaseShakeTimer = 0.28f; }
	ChannelHoldSeconds = 0.0f;
	ActiveSingularity->ReleaseAndFling(PowerMult);
	ActiveSingularity.Reset();

	Cooldowns[static_cast<int32>(EEnzzoMagicLabSpell::Singularity)] = FEnzzoMagicLabConfig::SingularityCooldown;
	KickTimer = 0.3f;
	SetState(EEnzzoCastState::Release);
	UpdateTickState();
}

bool UEnzzoMagicComponent::CastWind()
{
	const int32 Idx = static_cast<int32>(EEnzzoMagicLabSpell::Wind);
	if (Cooldowns[Idx] > 0.0f || bCharging || bChargingExplosion)
	{
		return false;
	}
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return false;
	}

	UpdateAim();
	const FVector Origin = GetCastOriginWorld();
	const float RangeCm = FEnzzoMagicLabConfig::WindRangeM * FEnzzoMagicLabConfig::MetersToCm;
	const float HalfWidthCm = FEnzzoMagicLabConfig::WindHalfWidthM * FEnzzoMagicLabConfig::MetersToCm;
	const FVector MidPoint = Origin + AimDir * (RangeCm * 0.5f);

	// Single sphere overlap covering the directional corridor (zero per-frame cost).
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoWindGust), false, OwnerActor);
	World->OverlapMultiByObjectType(Hits, MidPoint, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(RangeCm * 0.55f + HalfWidthCm), Query);

	UEdenDestructionManagerSubsystem* WindDestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();

	TSet<AActor*> Seen;
	for (const FOverlapResult& H : Hits)
	{
		AActor* HitActor = H.GetActor();
		if (!HitActor || HitActor == OwnerActor || Seen.Contains(HitActor))
		{
			continue;
		}
		const FVector Center = H.GetComponent() ? H.GetComponent()->Bounds.Origin : HitActor->GetActorLocation();
		const FVector Rel = Center - Origin;
		const float Along = FVector::DotProduct(Rel, AimDir);
		if (Along < 0.0f || Along > RangeCm)
		{
			continue;
		}
		const float PerpSq = FMath::Max(0.0f, Rel.SizeSquared() - Along * Along);
		if (PerpSq > HalfWidthCm * HalfWidthCm)
		{
			continue;
		}
		Seen.Add(HitActor);

		const float Strength = FEnzzoMagicRules::WindFalloff(Along, RangeCm);
		if (Strength <= 0.0f)
		{
			continue;
		}

		bool bWindPerfect = false;
		const float WindMult = GetHoldPowerMultiplier(bWindPerfect);

		FVector PushDir = AimDir;
		PushDir.Z += 0.22f;
		PushDir.Normalize();

		if (ACharacter* Enemy = Cast<ACharacter>(HitActor))
		{
			const float LaunchCm = FEnzzoMagicLabConfig::WindEnemyLaunchMps * FEnzzoMagicLabConfig::MetersToCm * Strength * WindMult;
			Enemy->LaunchCharacter(PushDir * LaunchCm, true, false);
		}
		else if (UPrimitiveComponent* Prim = H.GetComponent(); Prim && Prim->IsSimulatingPhysics())
		{
			Prim->WakeRigidBody();
			const float ImpulseCm = FEnzzoMagicLabConfig::WindImpulse * Strength * WindMult * 100.0f * 18.0f;
			Prim->AddImpulse(PushDir * ImpulseCm, NAME_None, false);
		}

		if (WindDestMgr)
		{
			FEdenEnvDamageEvent WindEv;
			WindEv.Channel = EEdenDamageChannel::Wind;
			WindEv.RawAmount = 0.4f * Strength * WindMult;
			WindEv.Origin = Origin;
			WindEv.Direction = PushDir;
			WindDestMgr->ApplyMagicOrWeaponImpact(HitActor, WindEv);
		}
		else if (UEdenDestructibleComponent* EnvDest = HitActor->FindComponentByClass<UEdenDestructibleComponent>())
		{
			FEdenEnvDamageEvent WindEv;
			WindEv.Channel = EEdenDamageChannel::Wind;
			WindEv.RawAmount = 0.4f * Strength * WindMult;
			WindEv.Origin = Origin;
			WindEv.Direction = PushDir;
			EnvDest->ApplyEnvironmentalDamage(WindEv);
		}
	}

	if (GatherVfx)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GatherVfx, Origin, AimDir.Rotation(), FVector(2.0f));
	}
	AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::WindGustRings, Origin, AimDir, RangeCm * 0.85f);

	Cooldowns[Idx] = FEnzzoMagicLabConfig::WindCooldown;
	KickTimer = 0.25f;
	SetState(EEnzzoCastState::Release);
	UpdateTickState();
	return true;
}

void UEnzzoMagicComponent::BeginFrost()
{
	const int32 Idx = static_cast<int32>(EEnzzoMagicLabSpell::Frost);
	if (Cooldowns[Idx] > 0.0f || bPouringFrost || bCharging || bChargingExplosion || CurrentMP < 2.0f)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	bPouringFrost = true;
	SetState(EEnzzoCastState::Casting);

	UNiagaraSystem* FrostTrail = (Spells.Num() > 1) ? Spells[1].Trail.Get() : nullptr;
	if (FrostTrail && !ActiveFrostStreamVfx)
	{
		ActiveFrostStreamVfx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			FrostTrail,
			GetCastOriginWorld(),
			AimDir.Rotation(),
			FVector(1.0f),
			false,
			true,
			ENCPoolMethod::None);
	}

	World->GetTimerManager().SetTimer(
		FrostStreamTimer,
		this,
		&UEnzzoMagicComponent::FrostStreamTick,
		FEnzzoMagicLabConfig::FrostTickIntervalSec,
		true,
		0.0f);
	UpdateTickState();
}

void UEnzzoMagicComponent::EndFrost()
{
	if (!bPouringFrost)
	{
		return;
	}
	bPouringFrost = false;
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FrostStreamTimer);
	}
	if (ActiveFrostStreamVfx)
	{
		ActiveFrostStreamVfx->Deactivate();
		ActiveFrostStreamVfx->DestroyComponent();
		ActiveFrostStreamVfx = nullptr;
	}
	Cooldowns[static_cast<int32>(EEnzzoMagicLabSpell::Frost)] = FEnzzoMagicLabConfig::FrostCooldown;
	SetState(EEnzzoCastState::Idle);
	UpdateTickState();
}

void UEnzzoMagicComponent::FrostStreamTick()
{
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor || !bPouringFrost)
	{
		EndFrost();
		return;
	}

	UpdateAim();
	const FVector Origin = GetCastOriginWorld();
	const float RangeCm = FEnzzoMagicLabConfig::FrostRangeM * FEnzzoMagicLabConfig::MetersToCm;
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(FEnzzoMagicLabConfig::FrostConeHalfAngleDeg));

	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoFrostStream), false, OwnerActor);
	World->OverlapMultiByObjectType(Hits, Origin + AimDir * (RangeCm * 0.5f), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(RangeCm * 0.55f), Query);

	UEdenDestructionManagerSubsystem* FrostDestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();
	if (FrostDestMgr && FVector::DistSquared(Origin, AimPoint) <= RangeCm * RangeCm)
	{
		// Freeze eligible ground surfaces cleanly (capped by MAX_GROUND_IMPACTS FIFO)
		FrostDestMgr->ApplyGroundImpact(AimPoint, EEdenGroundImpactKind::FrostPatch, 175.0f);
	}

	UNiagaraSystem* FrostImpact = (Spells.Num() > 1) ? Spells[1].Impact.Get() : nullptr;
	TSet<AActor*> Seen;
	for (const FOverlapResult& H : Hits)
	{
		AActor* HitActor = H.GetActor();
		if (!HitActor || HitActor == OwnerActor || Seen.Contains(HitActor))
		{
			continue;
		}
		const FVector Center = H.GetComponent() ? H.GetComponent()->Bounds.Origin : HitActor->GetActorLocation();
		const FVector ToTarget = Center - Origin;
		const float Dist = ToTarget.Size();
		if (Dist < 30.0f || Dist > RangeCm)
		{
			continue;
		}
		if (FVector::DotProduct(ToTarget / Dist, AimDir) < CosHalfAngle)
		{
			continue;
		}
		Seen.Add(HitActor);

		UEnzzoMagicStatusComponent* Status = HitActor->FindComponentByClass<UEnzzoMagicStatusComponent>();
		if (!Status)
		{
			Status = NewObject<UEnzzoMagicStatusComponent>(HitActor);
			HitActor->AddInstanceComponent(Status);
			Status->RegisterComponent();
		}
		bool bFrostPerfect = false;
		const float FrostMult = GetHoldPowerMultiplier(bFrostPerfect);
		if (Status)
		{
			const bool bWasFrozen = Status->IsFrozen();
			Status->ApplyFrostChill(
				FEnzzoMagicLabConfig::FrostChillPerTick * FrostMult,
				FEnzzoMagicLabConfig::FrostSlowScale,
				FEnzzoMagicLabConfig::FrostFreezeDurationSec * FMath::Sqrt(FrostMult),
				H.GetComponent());

			if (!bWasFrozen && Status->IsFrozen() && FrostImpact)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostImpact, Center, FRotator::ZeroRotator, FVector(2.4f));
				AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::FrostBurst, Center, FVector::UpVector, 180.0f);
			}
		}

		if (FrostDestMgr)
		{
			FEdenEnvDamageEvent FrostEv;
			FrostEv.Channel = EEdenDamageChannel::Frost;
			FrostEv.RawAmount = 0.15f * FrostMult;
			FrostEv.Origin = Origin;
			FrostEv.Direction = AimDir;
			FrostDestMgr->ApplyMagicOrWeaponImpact(HitActor, FrostEv);
		}
		else if (UEdenDestructibleComponent* EnvDest = HitActor->FindComponentByClass<UEdenDestructibleComponent>())
		{
			FEdenEnvDamageEvent FrostEv;
			FrostEv.Channel = EEdenDamageChannel::Frost;
			FrostEv.RawAmount = 0.15f * FrostMult;
			FrostEv.Origin = Origin;
			FrostEv.Direction = AimDir;
			EnvDest->ApplyEnvironmentalDamage(FrostEv);
		}
	}
}

void UEnzzoMagicComponent::BeginExplosionCharge()
{
	const int32 Idx = static_cast<int32>(EEnzzoMagicLabSpell::Explosion);
	if (Cooldowns[Idx] > 0.0f || bChargingExplosion || bCharging || HeldPrimitive.IsValid() || CurrentMP < 2.0f)
	{
		return;
	}
	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return;
	}

	UpdateAim();
	const float MaxRangeCm = FEnzzoMagicLabConfig::ExplosionCastRangeM * FEnzzoMagicLabConfig::MetersToCm;
	ExplosionTargetPoint = AimPoint;
	if (FVector::Dist(OwnerActor->GetActorLocation(), ExplosionTargetPoint) > MaxRangeCm)
	{
		ExplosionTargetPoint = AimOrigin + AimDir * MaxRangeCm;
	}

	bChargingExplosion = true;
	ChargeSeconds = 0.0f;
	SetState(EEnzzoCastState::Charging);
	EnsureVisualHelpers();

	if (CircleVfx)
	{
		ActiveExplosionSigilVfx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			CircleVfx,
			ExplosionTargetPoint + FVector(0.f, 0.f, 12.f),
			FRotator::ZeroRotator,
			FVector(3.8f),
			false,
			true,
			ENCPoolMethod::None);
	}
	if (RuneVfx)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, RuneVfx, ExplosionTargetPoint + FVector(0.f, 0.f, 55.f), FRotator::ZeroRotator, FVector(2.5f));
	}
	// Spawn Small Magic blast.js 6-tier stacked glowing sky circles and HOLD them active until release or 0 MP
	if (AEdenMagicVfxActor* OldCharge = ActiveExplosionChargeVfx.Get())
	{
		OldCharge->Destroy();
	}
	ActiveExplosionChargeVfx = AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::ExplosionCharge, ExplosionTargetPoint, FVector::UpVector, FEnzzoMagicLabConfig::ExplosionParams().RadiusCm());
	if (AEdenMagicVfxActor* ChargeFx = ActiveExplosionChargeVfx.Get())
	{
		ChargeFx->SetHoldIndefinitely(true);
	}
	UpdateTickState();
}

void UEnzzoMagicComponent::TriggerInstantExplosionForTest()
{
	BeginExplosionCharge();
	if (bChargingExplosion)
	{
		ChargeSeconds = FEnzzoMagicLabConfig::ExplosionChargeTimeSec + 0.1f;
		DetonateExplosion();
	}
}

void UEnzzoMagicComponent::EndExplosionCharge()
{
	if (!bChargingExplosion)
	{
		return;
	}
	// Detonate reliably as soon as held >= 0.45s (holding longer scales up to 1.85x right before 0 MP!)
	if (ChargeSeconds >= 0.45f)
	{
		DetonateExplosion();
		return;
	}

	// Released before full charge -> cancelled/interrupted (matches smallmagic/spellbook.js).
	bChargingExplosion = false;
	ChargeSeconds = 0.0f;
	if (ActiveExplosionSigilVfx)
	{
		ActiveExplosionSigilVfx->DeactivateImmediate();
		ActiveExplosionSigilVfx->DestroyComponent();
		ActiveExplosionSigilVfx = nullptr;
	}
	if (AEdenMagicVfxActor* ChargeFx = ActiveExplosionChargeVfx.Get())
	{
		ChargeFx->Destroy();
		ActiveExplosionChargeVfx.Reset();
	}
	if (ExplosionSigilMesh)
	{
		ExplosionSigilMesh->SetVisibility(false);
	}
	SetState(EEnzzoCastState::Interrupted);
	UpdateTickState();
}

void UEnzzoMagicComponent::DetonateExplosion()
{
	if (!bChargingExplosion)
	{
		return;
	}
	bChargingExplosion = false;
	ChargeSeconds = 0.0f;

	if (ActiveExplosionSigilVfx)
	{
		ActiveExplosionSigilVfx->DeactivateImmediate();
		ActiveExplosionSigilVfx->DestroyComponent();
		ActiveExplosionSigilVfx = nullptr;
	}
	if (AEdenMagicVfxActor* ChargeFx = ActiveExplosionChargeVfx.Get())
	{
		ChargeFx->Destroy();
		ActiveExplosionChargeVfx.Reset();
	}
	if (ExplosionSigilMesh)
	{
		ExplosionSigilMesh->SetVisibility(false);
	}

	UWorld* World = GetWorld();
	AActor* OwnerActor = GetOwner();
	if (!World || !OwnerActor)
	{
		return;
	}

	if (AEdenPlayerCharacter* Player = Cast<AEdenPlayerCharacter>(OwnerActor))
	{
		FEdenHaptics::PlayForActor(Player, EEdenHapticProfile::HeavyExplosion);
		if (ExplosionStaminaCost > 0.0f)
		{
			Player->CurrentStamina = FMath::Max(0.0f, Player->CurrentStamina - ExplosionStaminaCost);
		}
	}

	bool bPerfect = false;
	const float PowerMult = GetHoldPowerMultiplier(bPerfect);
	if (bPerfect) { PerfectReleaseFlashTimer = 1.0f; PerfectReleaseShakeTimer = 0.28f; }
	ChannelHoldSeconds = 0.0f;

	FEnzzoBlastParams Params = FEnzzoMagicLabConfig::ExplosionParams();
	Params.Damage *= PowerMult;
	Params.Impulse *= PowerMult;
	Params.RadiusM *= FMath::Lerp(1.0f, 1.25f, FMath::Clamp((PowerMult - 1.0f) / 0.85f, 0.0f, 1.0f));
	const float RadiusCm = Params.RadiusCm();
	const FVector Center = ExplosionTargetPoint;

	// Visuals (dramatic layered dome + shockwave rings + scaled Niagara; zero dynamic lights)
	if (Spells.Num() > 0 && Spells[0].Impact)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Spells[0].Impact, Center, FRotator::ZeroRotator, FVector(3.2f));
	}
	if (GravityVfx)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GravityVfx, Center, FRotator::ZeroRotator, FVector(2.6f));
	}
	AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::ExplosionBurst, Center, FVector::UpVector, RadiusCm);

	// Terrain & ground interaction: 3D crater + instanced trees/rocks/foliage destruction in FullDestruction regions
	if (UEdenDestructionManagerSubsystem* DestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
	{
		DestMgr->ApplyGroundImpact(Center, EEdenGroundImpactKind::ExplosionCrater, RadiusCm * 0.55f);
		FEdenEnvDamageEvent InstEv;
		InstEv.Channel = EEdenDamageChannel::Explosion;
		InstEv.RawAmount = Params.Damage;
		InstEv.Origin = Center;
		InstEv.Direction = FVector::UpVector;
		DestMgr->ApplyRadialInstancedDestruction(Center, RadiusCm * 0.90f, InstEv);
	}

	// Radial physics + damage reusing FEnzzoMagicRules::BlastFalloff
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoExplosionDetonate), false, OwnerActor);
	World->OverlapMultiByObjectType(Hits, Center, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(RadiusCm), Query);

	UEdenDestructionManagerSubsystem* DestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();
	AController* InstigatorCtrl = Cast<APawn>(OwnerActor) ? Cast<APawn>(OwnerActor)->GetController() : nullptr;
	TSet<AActor*> Seen;
	for (const FOverlapResult& H : Hits)
	{
		AActor* HitActor = H.GetActor();
		if (!HitActor || HitActor == OwnerActor || Seen.Contains(HitActor))
		{
			continue;
		}
		Seen.Add(HitActor);

		IEnzzoMagicPropInterface* MagicProp = Cast<IEnzzoMagicPropInterface>(HitActor);
		const FVector TargetCenter = MagicProp
			? MagicProp->GetMagicPropCenterWorld()
			: (H.GetComponent() ? H.GetComponent()->Bounds.Origin : HitActor->GetActorLocation());
		const float Strength = FEnzzoMagicRules::BlastFalloff(FVector::Dist(TargetCenter, Center), RadiusCm);
		if (Strength <= 0.0f)
		{
			continue;
		}

		FVector PushDir = TargetCenter - Center;
		if (PushDir.SizeSquared() < 100.0f)
		{
			PushDir = FVector::UpVector;
		}
		PushDir.Normalize();
		PushDir.Z += 0.45f;
		PushDir.Normalize();

		UPrimitiveComponent* PhysPrim = MagicProp ? MagicProp->GetMagicPropPhysicsPrimitive() : H.GetComponent();
		if (PhysPrim && PhysPrim->IsSimulatingPhysics())
		{
			const float ImpulseCm = Params.Impulse * Strength * 100.0f * 22.0f;
			PhysPrim->AddImpulse(PushDir * ImpulseCm, NAME_None, false);
		}

		if (AEdenDestructibleStructure* ModStruct = Cast<AEdenDestructibleStructure>(HitActor))
		{
			FEdenEnvDamageEvent ExpEv;
			ExpEv.Channel = EEdenDamageChannel::Explosion;
			ExpEv.RawAmount = Params.Damage * Strength;
			ExpEv.Origin = Center;
			ExpEv.Direction = PushDir;
			ExpEv.InstigatorController = InstigatorCtrl;
			ExpEv.DamageCauser = OwnerActor;
			ModStruct->DamageNearestSection(ExpEv);
		}
		else if (MagicProp)
		{
			MagicProp->ApplyMagicPropDamage(Params.Damage * Strength, Center);
		}
		else if (HitActor->IsA(APawn::StaticClass()))
		{
			UGameplayStatics::ApplyDamage(
				HitActor,
				Params.Damage * Strength * FEnzzoMagicLabConfig::ExplosionPawnDamageScale,
				InstigatorCtrl,
				OwnerActor,
				nullptr);
			if (ACharacter* Enemy = Cast<ACharacter>(HitActor))
			{
				Enemy->LaunchCharacter(PushDir * (1400.0f * Strength), true, true);
			}
		}
		else if (DestMgr)
		{
			FEdenEnvDamageEvent ExpEv;
			ExpEv.Channel = EEdenDamageChannel::Explosion;
			ExpEv.RawAmount = Params.Damage * Strength;
			ExpEv.Origin = Center;
			ExpEv.Direction = PushDir;
			ExpEv.InstigatorController = InstigatorCtrl;
			ExpEv.DamageCauser = OwnerActor;
			DestMgr->ApplyMagicOrWeaponImpact(HitActor, ExpEv);
		}
	}

	StopChannelMontage();
	PlayMagicMontage(ExplosionDetonateMontage, 1.1f);
	Cooldowns[static_cast<int32>(EEnzzoMagicLabSpell::Explosion)] = FEnzzoMagicLabConfig::ExplosionCooldown;
	KickTimer = 0.45f;
	SetState(EEnzzoCastState::Release);
	UpdateTickState();
}

// ---- Lightweight Visual Helpers (Charge Orb, Highlight Box, 12-point Tether, Explosion Sigil) ----

void UEnzzoMagicComponent::EnsureVisualHelpers()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->GetRootComponent())
	{
		return;
	}

	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));

	auto MakeVisual = [OwnerActor](const TCHAR* Name, UStaticMesh* Mesh, const FLinearColor& Color) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(OwnerActor, Name);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetReceivesDecals(false);
		Comp->SetVisibility(false);
		Comp->RegisterComponent();
		if (UMaterialInstanceDynamic* Mat = Comp->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mat->SetVectorParameterValue(TEXT("BaseColor"), Color);
			Mat->SetVectorParameterValue(TEXT("Color"), Color);
			Mat->SetVectorParameterValue(TEXT("EmissiveColor"), Color * 3.0f);
		}
		return Comp;
	};

	if (!ChargeOrbMesh && SphereMesh)
	{
		ChargeOrbMesh = MakeVisual(TEXT("EnzzoChargeOrb"), SphereMesh, FLinearColor(0.71f, 0.55f, 1.0f, 1.0f));
	}
	if (!HighlightBoxMesh && CubeMesh)
	{
		HighlightBoxMesh = MakeVisual(TEXT("EnzzoTelekinesisHighlight"), CubeMesh, FLinearColor(0.37f, 0.89f, 1.0f, 0.35f));
	}
	if (!ExplosionSigilMesh && SphereMesh)
	{
		ExplosionSigilMesh = MakeVisual(TEXT("EnzzoExplosionSigil"), SphereMesh, FLinearColor(1.0f, 0.32f, 0.08f, 0.65f));
	}
	if (TetherNodes.Num() == 0 && SphereMesh)
	{
		TetherNodes.Reserve(FEnzzoMagicLabConfig::TetherPoints);
		for (int32 i = 0; i < FEnzzoMagicLabConfig::TetherPoints; ++i)
		{
			const FString NodeName = FString::Printf(TEXT("EnzzoTetherNode_%d"), i);
			UStaticMeshComponent* Node = MakeVisual(*NodeName, SphereMesh, FLinearColor(0.37f, 0.89f, 1.0f, 1.0f));
			Node->SetWorldScale3D(FVector(0.14f));
			TetherNodes.Add(Node);
		}
	}
	if (!ActiveChannelCircleFront)
	{
		if (UStaticMesh* PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
		{
			ActiveChannelCircleMid = AEdenMagicVfxActor::CreateRunicCircleMaterial(OwnerActor, TEXT("T_SmallMagic_RunicCircle.png"), FLinearColor(6.0f, 3.0f, 9.0f, 1.0f));
			auto MakeChannelPlane = [&](const TCHAR* Name) -> UStaticMeshComponent*
			{
				UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(OwnerActor, Name);
				P->SetStaticMesh(PlaneMesh);
				if (ActiveChannelCircleMid) { P->SetMaterial(0, ActiveChannelCircleMid); }
				P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				P->SetCastShadow(false);
				P->SetReceivesDecals(false);
				P->SetVisibility(false);
				P->RegisterComponent();
				return P;
			};
			ActiveChannelCircleFront     = MakeChannelPlane(TEXT("EnzzoActiveChannelCircleFront"));
			ActiveChannelCircleBack      = MakeChannelPlane(TEXT("EnzzoActiveChannelCircleBack"));
			ActiveChannelCircleLeftFront = MakeChannelPlane(TEXT("EnzzoActiveChannelCircleLeftFront"));
			ActiveChannelCircleLeftBack  = MakeChannelPlane(TEXT("EnzzoActiveChannelCircleLeftBack"));
		}
	}
}

void UEnzzoMagicComponent::HideVisualHelpers()
{
	if (ChargeOrbMesh) { ChargeOrbMesh->SetVisibility(false); }
	if (HighlightBoxMesh) { HighlightBoxMesh->SetVisibility(false); }
	if (ExplosionSigilMesh) { ExplosionSigilMesh->SetVisibility(false); }
	if (ActiveChannelCircleFront)     { ActiveChannelCircleFront->SetVisibility(false); }
	if (ActiveChannelCircleBack)      { ActiveChannelCircleBack->SetVisibility(false); }
	if (ActiveChannelCircleLeftFront) { ActiveChannelCircleLeftFront->SetVisibility(false); }
	if (ActiveChannelCircleLeftBack)  { ActiveChannelCircleLeftBack->SetVisibility(false); }
	for (UStaticMeshComponent* Node : TetherNodes)
	{
		if (Node) { Node->SetVisibility(false); }
	}
}

void UEnzzoMagicComponent::UpdateVisualHelpers(float DeltaTime)
{
	const FVector Tip = GetCastOriginWorld();
	UPrimitiveComponent* Held = HeldPrimitive.Get();
	UPrimitiveComponent* Marked = Held ? Held : CandidatePrimitive.Get();

	// Target highlight box (matching spells.ts lines 452-460)
	if (HighlightBoxMesh)
	{
		HighlightBoxMesh->SetVisibility(Marked != nullptr);
		if (Marked)
		{
			const float Pulse = Held ? (1.12f + FMath::Sin(VisualTime * 9.0f) * 0.04f) : 1.08f;
			const FVector Half = GetPrimitiveHalfExtentsCm(Marked);
			HighlightBoxMesh->SetWorldLocationAndRotation(GetPrimitiveCenterWorld(Marked), Marked->GetComponentQuat());
			// BasicShapes/Cube is 100cm across (half-extent 50cm)
			HighlightBoxMesh->SetWorldScale3D((Half / 50.0f) * Pulse);
		}
	}

	// 12-point wobbly energy tether from cast origin to held prop (spells.ts lines 463-477)
	for (int32 i = 0; i < TetherNodes.Num(); ++i)
	{
		UStaticMeshComponent* Node = TetherNodes[i];
		if (!Node) { continue; }
		Node->SetVisibility(Held != nullptr);
		if (Held)
		{
			const FVector End = GetPrimitiveCenterWorld(Held);
			const float T = static_cast<float>(i) / static_cast<float>(FMath::Max(1, TetherNodes.Num() - 1));
			const float WobbleCm = FMath::Sin(T * PI) * 22.0f;
			const FVector Pos(
				FMath::Lerp(Tip.X, End.X, T) + FMath::Sin(VisualTime * 11.0f + T * 9.0f) * WobbleCm,
				FMath::Lerp(Tip.Y, End.Y, T) + FMath::Sin(VisualTime * 9.0f + T * 12.0f) * WobbleCm,
				FMath::Lerp(Tip.Z, End.Z, T) + FMath::Cos(VisualTime * 13.0f + T * 7.0f) * WobbleCm);
			Node->SetWorldLocation(Pos);
		}
	}

	// Growing charge orb at cast origin while charging blast (spells.ts lines 480-487)
	if (ChargeOrbMesh)
	{
		ChargeOrbMesh->SetVisibility(bCharging);
		if (bCharging)
		{
			const float Level = FEnzzoMagicRules::ChargeLevel(ChargeSeconds);
			const float RadiusCm = (0.12f + Level * 0.45f + FMath::Sin(VisualTime * 20.0f) * 0.02f) * 100.0f;
			ChargeOrbMesh->SetWorldLocation(Tip);
			ChargeOrbMesh->SetWorldScale3D(FVector(RadiusCm / 50.0f));
			ChargeOrbMesh->AddLocalRotation(FRotator(0.0f, 180.0f * DeltaTime, 0.0f));
		}
	}

	// Palm-mounted Doctor Strange / anime-style hand magic circles:
	// - Explosion: NO hand circles (only the main 6-tier stacked sky circles at the target)
	// - Firebolt: Right-hand golden-orange palm mandala flashes on cast (0.42s)
	// - All other channeled spells (Wind, Frost, Gravity, ChargedBlast, Singularity): BOTH palms project counter-rotating circles while held!
	const bool bNonExplosionChannel = IsChannelingSpell() && !bChargingExplosion;
	const bool bShowRightHand = bNonExplosionChannel || (FireboltHandCircleTimer > 0.0f);
	const bool bShowLeftHand  = bNonExplosionChannel && !bChannelingFireboltBurst;

	bool bInPerfect = false;
	GetHoldPowerMultiplier(bInPerfect);
	const float PerfectScaleBoost = (bInPerfect && bNonExplosionChannel && !bChannelingFireboltBurst) ? 1.26f : 1.0f;

	auto UpdatePalmPair = [&](UStaticMeshComponent* Front, UStaticMeshComponent* Back, bool bVisible, bool bRightHand, float SpinDir)
	{
		if (!Front || !Back) { return; }
		Front->SetVisibility(bVisible);
		Back->SetVisibility(bVisible);
		if (!bVisible) { return; }

		const FVector PalmPos = ResolveHandWorldPos(bRightHand);
		const FRotator FacingRot = FRotationMatrix::MakeFromZ(AimDir).Rotator();
		const float SpinDeg = VisualTime * (bInPerfect ? 210.0f : 125.0f) * SpinDir;
		const float Scale = (0.78f + FMath::Sin(VisualTime * 8.0f) * 0.05f) * PerfectScaleBoost;

		FQuat FrontQ = FacingRot.Quaternion() * FQuat(FVector::UpVector, FMath::DegreesToRadians(SpinDeg));
		FQuat BackQ  = FrontQ * FQuat(FVector::ForwardVector, PI);
		Front->SetWorldLocationAndRotation(PalmPos + AimDir * 0.5f, FrontQ);
		Back->SetWorldLocationAndRotation(PalmPos - AimDir * 0.5f, BackQ);
		Front->SetWorldScale3D(FVector(Scale, Scale, 1.0f));
		Back->SetWorldScale3D(FVector(Scale, Scale, 1.0f));
	};

	if ((bShowRightHand || bShowLeftHand) && ActiveChannelCircleMid)
	{
		ActiveChannelCircleMid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), GetChannelCircleColor());
	}
	UpdatePalmPair(ActiveChannelCircleFront, ActiveChannelCircleBack, bShowRightHand, true, 1.0f);
	UpdatePalmPair(ActiveChannelCircleLeftFront, ActiveChannelCircleLeftBack, bShowLeftHand, false, -1.0f);

	// Ground sigil uses Niagara NS_Enzzo_CastingCircle + NS_Enzzo_RuneOrbit (no opaque blockout sphere)
	if (ExplosionSigilMesh)
	{
		ExplosionSigilMesh->SetVisibility(false);
	}
}

// ---- HUD State ----

FEnzzoMagicHudState UEnzzoMagicComponent::GetMagicHudState() const
{
	FEnzzoMagicHudState Out;
	Out.bMagicStanceActive = bMagicStanceActive;
	Out.SelectedSpell = SelectedLabSpell;

	if (ActiveSingularity.IsValid())
	{
		Out.bHasActiveSpell = true;
		Out.ActiveSpell = EEnzzoMagicLabSpell::Singularity;
	}
	else if (bPouringFrost)
	{
		Out.bHasActiveSpell = true;
		Out.ActiveSpell = EEnzzoMagicLabSpell::Frost;
	}
	else if (bChargingExplosion)
	{
		Out.bHasActiveSpell = true;
		Out.ActiveSpell = EEnzzoMagicLabSpell::Explosion;
	}
	else if (HeldPrimitive.IsValid() || bSeeking)
	{
		Out.bHasActiveSpell = true;
		Out.ActiveSpell = EEnzzoMagicLabSpell::Gravity;
	}
	else if (bCharging)
	{
		Out.bHasActiveSpell = true;
		Out.ActiveSpell = EEnzzoMagicLabSpell::ChargedBlast;
	}
	else if (Cooldowns[0] > 0.0f)
	{
		Out.bHasActiveSpell = true;
		Out.ActiveSpell = EEnzzoMagicLabSpell::Firebolt;
	}

	Out.CooldownFractions.Reserve(FEnzzoMagicLabConfig::NumSpells);
	Out.CooldownSecondsRemaining.Reserve(FEnzzoMagicLabConfig::NumSpells);
	for (int32 i = 0; i < FEnzzoMagicLabConfig::NumSpells; ++i)
	{
		const EEnzzoMagicLabSpell Sp = static_cast<EEnzzoMagicLabSpell>(i);
		Out.CooldownFractions.Add(FEnzzoMagicRules::CooldownFraction(Cooldowns[i], FEnzzoMagicLabConfig::CooldownForSpell(Sp)));
		Out.CooldownSecondsRemaining.Add(FMath::Max(0.0f, Cooldowns[i]));
	}

	Out.bCharging = bCharging || bChargingExplosion;
	Out.ChargeLevel = bCharging
		? FEnzzoMagicRules::ChargeLevel(ChargeSeconds)
		: (bChargingExplosion ? FEnzzoMagicRules::ExplosionChargeLevel(ChargeSeconds) : 0.0f);
	Out.bSeeking = bSeeking;
	Out.HoldingLabel = HeldPrimitive.IsValid() ? GetPrimitiveLabel(HeldPrimitive.Get()) : FString();
	Out.TargetLabel = CandidatePrimitive.IsValid() ? GetPrimitiveLabel(CandidatePrimitive.Get()) : FString();
	Out.LabCastState = LabCastSnapshot.Name;
	Out.LastRecognizedComboId = LastRecognizedComboId;
	if (const UWorld* World = GetWorld())
	{
		Out.RuneProgress = RuneRecognizer.GetProgress(World->GetTimeSeconds());
	}
	Out.BrokenPropCount = BrokenPropCount;
	Out.DummyDamageTotal = DummyDamageTotal;
	Out.CurrentMP = CurrentMP;
	Out.MaxMP = MaxMP;
	Out.bIsChanneling = IsChannelingSpell();
	Out.bFireboltBursting = bChannelingFireboltBurst;
	bool bPerfectNow = false;
	Out.ChannelPowerMultiplier = GetHoldPowerMultiplier(bPerfectNow);
	Out.bInPerfectWindow = bPerfectNow && IsChannelingSpell() && !bChannelingFireboltBurst;
	Out.bPerfectReleaseFlash = PerfectReleaseFlashTimer > 0.0f;
	const float ThresholdMP = MaxMP * FMath::Clamp(PerfectTimingMPThresholdRatio, 0.05f, 0.45f);
	Out.ResonanceProgress = (!bChannelingFireboltBurst && IsChannelingSpell() && MaxMP > 0.0f)
		? FMath::Clamp((MaxMP - CurrentMP) / FMath::Max(1.0f, MaxMP - ThresholdMP), 0.0f, 1.0f)
		: 0.0f;
	return Out;
}
