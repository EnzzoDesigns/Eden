#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EnzzoMagicRules.h"
#include "Components/PrimitiveComponent.h"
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

void UEnzzoMagicStatusComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		FTimerManager& TM = GetWorld()->GetTimerManager();
		TM.ClearTimer(BurnTimer);
		TM.ClearTimer(SlowTimer);
		TM.ClearTimer(FrostDecayTimer);
		TM.ClearTimer(FreezeTimer);
	}
	if (FrozenPhysicsComp.IsValid())
	{
		FrozenPhysicsComp->SetSimulatePhysics(true);
		FrozenPhysicsComp.Reset();
	}
	Super::EndPlay(EndPlayReason);
}
