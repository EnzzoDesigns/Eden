#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EdenBossCharacter.generated.h"

UENUM(BlueprintType)
enum class EEdenBossPhase : uint8
{
	Phase1_ClosePressure UMETA(DisplayName = "Phase 1: Close Range Pressure"),
	Phase2_WideSwing     UMETA(DisplayName = "Phase 2: Wide Swing Attacks"),
	Phase3_GroundSlam    UMETA(DisplayName = "Phase 3: Ground Slam"),
	Phase4_ChargeCombo   UMETA(DisplayName = "Phase 4: Charge Combo"),
	Phase5_EnragedState  UMETA(DisplayName = "Phase 5: Enraged State"),
	Staggered            UMETA(DisplayName = "Staggered (Finisher Window)")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossHealthChangedSignature, float, CurrentHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBossPhaseChangedSignature, EEdenBossPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossStaggerChangedSignature, float, CurrentStagger, float, MaxStagger);

UCLASS()
class EDENTHREADANDASH_API AEdenBossCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEdenBossCharacter();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Identity")
	FText BossName = FText::FromString(TEXT("Forest Juggernaut"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Identity")
	FText BossTitle = FText::FromString(TEXT("Ancient Guardian of the Grove"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Boss|Stats")
	float MaxHealth = 5000.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|Stats")
	float CurrentHealth = 5000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Boss|Stats")
	float MaxStagger = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|Stats")
	float CurrentStagger = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|State")
	EEdenBossPhase CurrentPhase = EEdenBossPhase::Phase1_ClosePressure;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|State")
	bool bIsStaggered = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Boss|Combat")
	float StaggerDuration = 6.0f;

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossHealthChangedSignature OnBossHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossPhaseChangedSignature OnBossPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossStaggerChangedSignature OnBossStaggerChanged;

	UFUNCTION(BlueprintCallable, Category = "Boss|Combat")
	void ApplyStaggerDamage(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Boss|Combat")
	void EnterStaggerState();

	UFUNCTION(BlueprintCallable, Category = "Boss|Combat")
	void RecoverFromStagger();

	UFUNCTION(BlueprintCallable, Category = "Boss|Combat")
	void ExecuteFinisher(float FinisherDamage);

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

protected:
	void EvaluatePhaseTransition();

	FTimerHandle StaggerTimerHandle;
};
