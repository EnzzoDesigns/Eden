#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EnzzoMagicRules.h"
#include "Bosses/EdenBossCharacter.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

UEnzzoMagicStatusComponent::UEnzzoMagicStatusComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UEnzzoMagicStatusComponent::ApplyBurn(AController* InstigatorController, float DamagePerTick, int32 Ticks, float Interval)
{
	if (!GetOwner() || Ticks <= 0 || !GetWorld())
	{
		return;
	}
	BurnInstigator = InstigatorController;
	BurnDamage = DamagePerTick;
	BurnTicksLeft = FMath::Max(BurnTicksLeft, Ticks);
	GetWorld()->GetTimerManager().SetTimer(BurnTimer, this, &UEnzzoMagicStatusComponent::BurnTick, FMath::Max(0.1f, Interval), true);
}

void UEnzzoMagicStatusComponent::BurnTick()
{
	if (!GetOwner() || BurnTicksLeft <= 0)
	{
		if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(BurnTimer); }
		return;
	}
	UGameplayStatics::ApplyDamage(GetOwner(), BurnDamage, BurnInstigator.Get(), GetOwner(), nullptr);
	--BurnTicksLeft;
}

void UEnzzoMagicStatusComponent::ApplySlow(float SpeedScale, float Duration)
{
	ACharacter* C = Cast<ACharacter>(GetOwner());
	if (!C || !C->GetCharacterMovement() || !GetWorld())
	{
		return;
	}
	UCharacterMovementComponent* M = C->GetCharacterMovement();
	if (OriginalMaxSpeed <= 0.0f)
	{
		OriginalMaxSpeed = M->MaxWalkSpeed;
	}
	M->MaxWalkSpeed = OriginalMaxSpeed * FMath::Clamp(SpeedScale, 0.05f, 1.0f);
	GetWorld()->GetTimerManager().ClearTimer(SlowTimer);
	GetWorld()->GetTimerManager().SetTimer(SlowTimer, this, &UEnzzoMagicStatusComponent::EndSlow, FMath::Max(0.1f, Duration), false);
}

void UEnzzoMagicStatusComponent::EndSlow()
{
	if (bIsFrozen)
	{
		return;
	}
	if (ACharacter* C = Cast<ACharacter>(GetOwner()))
	{
		if (C->GetCharacterMovement() && OriginalMaxSpeed > 0.0f)
		{
			C->GetCharacterMovement()->MaxWalkSpeed = OriginalMaxSpeed;
		}
	}
}

void UEnzzoMagicStatusComponent::ApplyFrostChill(float ChillDelta, float SlowScale, float FreezeDurationSec, UPrimitiveComponent* TargetPhysicsComp)
{
	UWorld* World = GetWorld();
	if (!World || !GetOwner())
	{
		return;
	}

	const bool bJustFroze = FEnzzoMagicRules::AdvanceFrostChill(FrostChill, ChillDelta);

	// Progressive slow on characters while chilling
	if (ACharacter* C = Cast<ACharacter>(GetOwner()))
	{
		const float ProgressiveScale = FMath::Lerp(1.0f, FMath::Clamp(SlowScale, 0.1f, 1.0f), FrostChill);
		ApplySlow(ProgressiveScale, 1.2f);
	}

	// Freeze when chill reaches 1.0
	if (bJustFroze)
	{
		bIsFrozen = true;
		if (ACharacter* C = Cast<ACharacter>(GetOwner()))
		{
			ApplySlow(0.05f, FreezeDurationSec);
		}
		else if (TargetPhysicsComp && TargetPhysicsComp->IsSimulatingPhysics())
		{
			FrozenPhysicsComp = TargetPhysicsComp;
			TargetPhysicsComp->SetPhysicsLinearVelocity(FVector::ZeroVector);
			TargetPhysicsComp->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
			TargetPhysicsComp->SetSimulatePhysics(false);
		}

		World->GetTimerManager().ClearTimer(FreezeTimer);
		World->GetTimerManager().SetTimer(FreezeTimer, this, &UEnzzoMagicStatusComponent::EndFreeze, FMath::Max(0.5f, FreezeDurationSec), false);
	}

	// Timer-driven chill decay (zero Tick)
	if (!World->GetTimerManager().IsTimerActive(FrostDecayTimer))
	{
		World->GetTimerManager().SetTimer(FrostDecayTimer, this, &UEnzzoMagicStatusComponent::DecayFrostTick, 0.25f, true);
	}
}

void UEnzzoMagicStatusComponent::DecayFrostTick()
{
	if (bIsFrozen)
	{
		return;
	}
	FrostChill = FMath::Max(0.0f, FrostChill - 0.08f);
	if (FrostChill <= 0.0f && GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FrostDecayTimer);
	}
}

void UEnzzoMagicStatusComponent::EndFreeze()
{
	bIsFrozen = false;
	FrostChill = 0.0f;

	if (FrozenPhysicsComp.IsValid())
	{
		FrozenPhysicsComp->SetSimulatePhysics(true);
		FrozenPhysicsComp->WakeRigidBody();
		FrozenPhysicsComp.Reset();
	}

	EndSlow();
}

FEdenGravityResistanceProfile UEnzzoMagicStatusComponent::ResolveGravityResistance() const
{
	if (bUseCustomGravityProfile)
	{
		return GravityResistanceProfile;
	}

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::Medium);
	}

	// Bosses -> Extremely High
	if (Owner->IsA(AEdenBossCharacter::StaticClass()))
	{
		return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::ExtremelyHigh);
	}

	const FString Cls = Owner->GetClass()->GetName();
	const FString Name = Owner->GetName();

	// Inspect optional Blueprint float property (MaxHealth / Health) or EnemyName string on BP_EdenEnemy
	float DetectedMaxHp = 100.0f;
	for (const TCHAR* PropName : { TEXT("MaxHealth"), TEXT("Health"), TEXT("MaxHP") })
	{
		if (FProperty* Prop = Owner->GetClass()->FindPropertyByName(PropName))
		{
			if (const FDoubleProperty* Dbl = CastField<FDoubleProperty>(Prop))
			{
				DetectedMaxHp = static_cast<float>(Dbl->GetPropertyValue_InContainer(Owner));
				break;
			}
			if (const FFloatProperty* Flt = CastField<FFloatProperty>(Prop))
			{
				DetectedMaxHp = Flt->GetPropertyValue_InContainer(Owner);
				break;
			}
		}
	}

	const float AvgScale = Owner->GetActorScale3D().GetAbs().GetMax();
	if (Cls.Contains(TEXT("Boss")) || Name.Contains(TEXT("Boss")) || DetectedMaxHp >= 1500.0f)
	{
		return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::ExtremelyHigh);
	}
	if (Name.Contains(TEXT("Drake")) || Name.Contains(TEXT("MiniBoss")) || DetectedMaxHp >= 650.0f)
	{
		return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::VeryHigh);
	}
	if (Name.Contains(TEXT("Guardian")) || Name.Contains(TEXT("Elite")) || DetectedMaxHp >= 300.0f || AvgScale >= 1.35f)
	{
		return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::High);
	}
	if (AvgScale <= 0.72f || DetectedMaxHp <= 45.0f)
	{
		return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::VeryLow);
	}
	if (Name.Contains(TEXT("Jackal")) || Name.Contains(TEXT("Imp")) || DetectedMaxHp <= 85.0f)
	{
		return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::Low);
	}

	return FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::Medium);
}

void UEnzzoMagicStatusComponent::ApplyGravitationalStruggle(const FVector& PullOrigin, EEdenGravityStruggleState State, float Intensity, float SpeedScale, float DurationSec)
{
	ACharacter* C = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!C || !World)
	{
		return;
	}

	ActiveStruggleState = State;
	ApplySlow(SpeedScale, DurationSec);

	if (USkeletalMeshComponent* Mesh = C->GetMesh())
	{
		if (!bSavedMeshTransform)
		{
			SavedMeshRelLoc = Mesh->GetRelativeLocation();
			SavedMeshRelRot = Mesh->GetRelativeRotation();
			bSavedMeshTransform = true;
		}

		// Compute pull direction in character local space so bracing/stumbling leans cleanly without skeleton distortion!
		FVector ToPullWorld = PullOrigin - C->GetActorLocation();
		ToPullWorld.Z = 0.0f;
		const FVector ToPullDir = ToPullWorld.IsNearlyZero() ? C->GetActorForwardVector() : ToPullWorld.GetSafeNormal();
		const float FwdDot = FVector::DotProduct(ToPullDir, C->GetActorForwardVector());
		const float RightDot = FVector::DotProduct(ToPullDir, C->GetActorRightVector());

		// Resisting / Bracing: plant feet and lean AWAY from the black hole (fighting the pull!)
		// LosingGround / Overwhelmed: stumble & pitch harder toward/against the pull with trembling strain!
		const float LeanSign = (State == EEdenGravityStruggleState::Resisting || State == EEdenGravityStruggleState::Bracing) ? -1.0f : 1.0f;
		const float MaxLeanDeg = (State == EEdenGravityStruggleState::Resisting) ? 10.0f
			: (State == EEdenGravityStruggleState::Bracing ? 16.0f : 22.0f);
		const float LeanPitch = FMath::Clamp(LeanSign * RightDot * MaxLeanDeg * Intensity, -22.0f, 22.0f);
		const float LeanRoll  = FMath::Clamp(LeanSign * FwdDot * MaxLeanDeg * Intensity, -22.0f, 22.0f);

		// Subtle muscular strain tremor + slight planted crouch drop when bracing
		StrugglePhase += 1.9f;
		const float TremorAmp = (State == EEdenGravityStruggleState::Resisting ? 1.5f : 3.2f) * Intensity;
		const FVector Tremor(FMath::Sin(StrugglePhase * 3.1f) * TremorAmp, FMath::Cos(StrugglePhase * 2.7f) * TremorAmp,
			(State == EEdenGravityStruggleState::Bracing) ? -6.0f * Intensity : 0.0f);

		Mesh->SetRelativeLocation(SavedMeshRelLoc + Tremor);
		Mesh->SetRelativeRotation(SavedMeshRelRot + FRotator(LeanPitch, 0.0f, LeanRoll));

		// Communicate physical effort through slowed animation cadence while fighting heavy gravity
		Mesh->GlobalAnimRateScale = FMath::Lerp(0.92f, 0.55f, FMath::Clamp(Intensity, 0.0f, 1.0f));
	}

	World->GetTimerManager().ClearTimer(GravityStruggleTimer);
	World->GetTimerManager().SetTimer(GravityStruggleTimer, this, &UEnzzoMagicStatusComponent::EndGravitationalStruggle, FMath::Max(0.15f, DurationSec), false);
}

void UEnzzoMagicStatusComponent::EndGravitationalStruggle()
{
	ActiveStruggleState = EEdenGravityStruggleState::None;
	SustainedGravityExposureSec = 0.0f;
	if (ACharacter* C = Cast<ACharacter>(GetOwner()))
	{
		if (USkeletalMeshComponent* Mesh = C->GetMesh())
		{
			if (bSavedMeshTransform)
			{
				Mesh->SetRelativeLocation(SavedMeshRelLoc);
				Mesh->SetRelativeRotation(SavedMeshRelRot);
			}
			Mesh->GlobalAnimRateScale = 1.0f;
		}
	}
}

void UEnzzoMagicStatusComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		FTimerManager& TM = GetWorld()->GetTimerManager();
		TM.ClearTimer(BurnTimer);
		TM.ClearTimer(SlowTimer);
		TM.ClearTimer(FrostDecayTimer);
		TM.ClearTimer(FreezeTimer);
		TM.ClearTimer(GravityStruggleTimer);
	}
	EndGravitationalStruggle();
	if (FrozenPhysicsComp.IsValid())
	{
		FrozenPhysicsComp->SetSimulatePhysics(true);
		FrozenPhysicsComp.Reset();
	}
	Super::EndPlay(EndPlayReason);
}
