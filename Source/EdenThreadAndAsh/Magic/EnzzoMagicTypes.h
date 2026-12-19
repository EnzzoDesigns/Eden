#pragma once
#include "CoreMinimal.h"
#include "EnzzoMagicTypes.generated.h"
UENUM(BlueprintType)
enum class EEnzzoElement : uint8 { Fire, Frost, Gravity };
UENUM(BlueprintType)
enum class EEnzzoRune : uint8 { Ember, Tide, Void };
UENUM(BlueprintType)
enum class EEnzzoCastState : uint8 { Idle, Gathering, Charging, Casting, Release, Interrupted };
USTRUCT(BlueprintType)
struct FEnzzoSpellDefinition
{
 GENERATED_BODY()
 UPROPERTY(EditAnywhere, BlueprintReadWrite) EEnzzoElement Element = EEnzzoElement::Fire;
 UPROPERTY(EditAnywhere, BlueprintReadWrite) FName DisplayName = TEXT("Fire");
 UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float StaminaCost = 24.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Cooldown = 1.2f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float BaseDamage = 30.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<class UNiagaraSystem> Trail = nullptr;
 UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<class UNiagaraSystem> Impact = nullptr;
};
