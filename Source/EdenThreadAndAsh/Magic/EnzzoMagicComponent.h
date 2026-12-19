#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EnzzoMagicTypes.h"
#include "InputActionValue.h"
#include "EnzzoMagicComponent.generated.h"
class UInputAction; class UInputMappingContext; class UEnhancedInputComponent; class UEnhancedInputLocalPlayerSubsystem; class UNiagaraSystem; class AEnzzoGrimoireActor;
UCLASS(ClassGroup=(Magic), meta=(BlueprintSpawnableComponent))
class EDENTHREADANDASH_API UEnzzoMagicComponent : public UActorComponent
{
 GENERATED_BODY()
public: UEnzzoMagicComponent();
 void BindMagicInput(UEnhancedInputComponent* Input); void AddMagicMappingContext(UEnhancedInputLocalPlayerSubsystem* Subsystem);
 void ToggleGrimoire(); void CycleSpell(); void BeginCast(); void ReleaseCast(); void InterruptCast(); void AddRune(EEnzzoRune Rune);
 UFUNCTION(BlueprintPure,Category="Magic") EEnzzoCastState GetCastState()const{return CastState;}
 UFUNCTION(BlueprintPure,Category="Magic") EEnzzoElement GetSelectedSpell()const{return SelectedElement;}
 UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Magic") TArray<FEnzzoSpellDefinition> Spells;
protected: virtual void BeginPlay()override; virtual void EndPlay(const EEndPlayReason::Type R)override;
private: void RegisterDefaults(); void SpawnSpell(float Charge); FVector TargetPoint(FVector& Direction)const; void SetState(EEnzzoCastState S);
 UPROPERTY() TObjectPtr<UInputMappingContext> MagicContext; UPROPERTY() TObjectPtr<UInputAction> GrimoireAction; UPROPERTY() TObjectPtr<UInputAction> CycleAction; UPROPERTY() TObjectPtr<UInputAction> CastAction; UPROPERTY() TObjectPtr<UInputAction> EmberAction; UPROPERTY() TObjectPtr<UInputAction> TideAction; UPROPERTY() TObjectPtr<UInputAction> VoidAction; UPROPERTY() TObjectPtr<AEnzzoGrimoireActor> Grimoire;
 UPROPERTY() TObjectPtr<UNiagaraSystem> GatherVfx; UPROPERTY() TObjectPtr<UNiagaraSystem> CircleVfx; UPROPERTY() TObjectPtr<UNiagaraSystem> RuneVfx; UPROPERTY() TObjectPtr<UNiagaraSystem> GravityVfx;
 EEnzzoElement SelectedElement=EEnzzoElement::Fire; EEnzzoCastState CastState=EEnzzoCastState::Idle; TArray<EEnzzoRune> Runes; float ChargeSeconds=0.f; bool bGrimoireOpen=false; TMap<EEnzzoElement,float> CooldownEnds; FTimerHandle ChargeTimer; FTimerHandle StateTimer;
 void OnGrimoire(const FInputActionValue&); void OnCycle(const FInputActionValue&); void OnCastStarted(const FInputActionValue&); void OnCastReleased(const FInputActionValue&); void OnEmber(const FInputActionValue&); void OnTide(const FInputActionValue&); void OnVoid(const FInputActionValue&);
};
