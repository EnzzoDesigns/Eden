#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnzzoMagicTypes.h"
#include "EnzzoMagicProjectile.generated.h"
class USphereComponent; class UProjectileMovementComponent; class UNiagaraSystem; class UNiagaraComponent;
UCLASS()
class EDENTHREADANDASH_API AEnzzoMagicProjectile : public AActor
{
 GENERATED_BODY()
public:
 AEnzzoMagicProjectile();
 void Configure(EEnzzoElement InElement,float InDamage,float InCharge,UNiagaraSystem* InTrail,UNiagaraSystem* InImpact);
protected:
 virtual void BeginPlay() override;
 UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Collision;
 UPROPERTY(VisibleAnywhere) TObjectPtr<UProjectileMovementComponent> Movement;
 UPROPERTY(VisibleAnywhere) TObjectPtr<UNiagaraComponent> TrailComponent;
private:
 UFUNCTION() void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);
 EEnzzoElement Element=EEnzzoElement::Fire; float Damage=30.f; float Charge=0.f;
 TObjectPtr<UNiagaraSystem> ImpactSystem;
};
