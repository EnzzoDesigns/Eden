#include "Bosses/EdenBossCharacter.h"
#include "Engine/DamageEvents.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"

AEdenBossCharacter::AEdenBossCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	CurrentHealth = MaxHealth;
	CurrentStagger = 0.0f;
	CurrentPhase = EEdenBossPhase::Phase1_ClosePressure;
	bIsStaggered = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 450.f;
}

void AEdenBossCharacter::BeginPlay()
{
	Super::BeginPlay();
	CurrentHealth = MaxHealth;
	CurrentStagger = 0.0f;
	OnBossHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	OnBossPhaseChanged.Broadcast(CurrentPhase);
	OnBossStaggerChanged.Broadcast(CurrentStagger, MaxStagger);
}

void AEdenBossCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Passive stagger meter decay when not taking hits
	if (!bIsStaggered && CurrentStagger > 0.0f)
	{
		CurrentStagger = FMath::Max(0.0f, CurrentStagger - (DeltaTime * 2.0f));
		OnBossStaggerChanged.Broadcast(CurrentStagger, MaxStagger);
	}
}

float AEdenBossCharacter::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (ActualDamage <= 0.0f) return 0.0f;

	CurrentHealth = FMath::Clamp(CurrentHealth - ActualDamage, 0.0f, MaxHealth);
	OnBossHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	if (CurrentHealth <= 0.0f)
	{
		// Boss Defeated
		GetCharacterMovement()->DisableMovement();
		return ActualDamage;
	}

	EvaluatePhaseTransition();
	return ActualDamage;
}

void AEdenBossCharacter::ApplyStaggerDamage(float Amount)
{
	if (bIsStaggered) return;

	CurrentStagger = FMath::Clamp(CurrentStagger + Amount, 0.0f, MaxStagger);
	OnBossStaggerChanged.Broadcast(CurrentStagger, MaxStagger);

	if (CurrentStagger >= MaxStagger)
	{
		EnterStaggerState();
	}
}

void AEdenBossCharacter::EnterStaggerState()
{
	bIsStaggered = true;
	GetCharacterMovement()->DisableMovement();
	OnBossPhaseChanged.Broadcast(EEdenBossPhase::Staggered);

	GetWorldTimerManager().SetTimer(StaggerTimerHandle, this, &AEdenBossCharacter::RecoverFromStagger, StaggerDuration, false);
}

void AEdenBossCharacter::RecoverFromStagger()
{
	bIsStaggered = false;
	CurrentStagger = 0.0f;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	OnBossStaggerChanged.Broadcast(CurrentStagger, MaxStagger);
	EvaluatePhaseTransition();
}

void AEdenBossCharacter::ExecuteFinisher(float FinisherDamage)
{
	if (!bIsStaggered) return;

	GetWorldTimerManager().ClearTimer(StaggerTimerHandle);
	TakeDamage(FinisherDamage, FDamageEvent(), nullptr, nullptr);
	RecoverFromStagger();
}

void AEdenBossCharacter::EvaluatePhaseTransition()
{
	if (bIsStaggered) return;

	const float HealthPercent = CurrentHealth / MaxHealth;
	EEdenBossPhase NewPhase = CurrentPhase;

	if (HealthPercent <= 0.20f)
	{
		NewPhase = EEdenBossPhase::Phase5_EnragedState;
		GetCharacterMovement()->MaxWalkSpeed = 650.f;
	}
	else if (HealthPercent <= 0.40f)
	{
		NewPhase = EEdenBossPhase::Phase4_ChargeCombo;
		GetCharacterMovement()->MaxWalkSpeed = 550.f;
	}
	else if (HealthPercent <= 0.60f)
	{
		NewPhase = EEdenBossPhase::Phase3_GroundSlam;
		GetCharacterMovement()->MaxWalkSpeed = 500.f;
	}
	else if (HealthPercent <= 0.80f)
	{
		NewPhase = EEdenBossPhase::Phase2_WideSwing;
		GetCharacterMovement()->MaxWalkSpeed = 480.f;
	}
	else
	{
		NewPhase = EEdenBossPhase::Phase1_ClosePressure;
		GetCharacterMovement()->MaxWalkSpeed = 450.f;
	}

	if (NewPhase != CurrentPhase)
	{
		CurrentPhase = NewPhase;
		OnBossPhaseChanged.Broadcast(CurrentPhase);
	}
}
