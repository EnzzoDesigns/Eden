#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EdenWorldTree.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UParticleSystemComponent;

UCLASS()
class EDENTHREADANDASH_API AEdenWorldTree : public AActor
{
	GENERATED_BODY()
	
public:	
	AEdenWorldTree();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

	// Components
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldTree|Components")
	TObjectPtr<USceneComponent> TreeRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldTree|Components")
	TObjectPtr<UStaticMeshComponent> TreeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldTree|Components")
	TObjectPtr<UPointLightComponent> HeartCoreLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldTree|Components")
	TObjectPtr<USphereComponent> SanctuaryCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldTree|Components")
	TObjectPtr<USphereComponent> InteractionCollision;

	// Configuration
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldTree|Sanctuary")
	float SanctuaryRadius = 2500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldTree|Sanctuary")
	float HealingPerSecond = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldTree|Sanctuary")
	float StaminaRegenPerSecond = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldTree|Lighting")
	FLinearColor HeartGlowColor = FLinearColor(1.0f, 0.25f, 0.75f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldTree|Lighting")
	float BaseLightIntensity = 8000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldTree|Lighting")
	float PulseSpeed = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldTree|Lighting")
	float PulseAmplitude = 2500.0f;

	// Overlap Callbacks
	UFUNCTION()
	void OnSanctuaryBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnSanctuaryEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	UFUNCTION(BlueprintCallable, Category = "WorldTree|Interaction")
	void InteractWithTree(AActor* Interactor);

private:
	float RunningTime = 0.0f;
	TArray<TWeakObjectPtr<class AEdenPlayerCharacter>> PlayersInSanctuary;
};
