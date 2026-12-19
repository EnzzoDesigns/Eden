#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnzzoGravityField.generated.h"
class USphereComponent; class UNiagaraSystem; class UNiagaraComponent;
UCLASS()
class EDENTHREADANDASH_API AEnzzoGravityField : public AActor
{
 GENERATED_BODY()
public:
 AEnzzoGravityField(); void Configure(float InRadius,float InDuration,float InForce,UNiagaraSystem* Vfx);
protected: virtual void BeginPlay() override;
 UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Sphere;
 UPROPERTY(VisibleAnywhere) TObjectPtr<UNiagaraComponent> Effect;
private: void ApplyPull(); float Radius=650.f,Duration=4.f,Force=900000.f; FTimerHandle PullTimer,LifeTimer;
};
