#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnzzoMagicTypes.h"
#include "EnzzoGrimoireActor.generated.h"
class UStaticMeshComponent; class UTextRenderComponent;
UCLASS()
class EDENTHREADANDASH_API AEnzzoGrimoireActor : public AActor
{
 GENERATED_BODY()
public: AEnzzoGrimoireActor(); void SetOpen(bool bOpen); void SetSelection(EEnzzoElement Element);
protected: virtual void Tick(float DeltaSeconds) override;
private: UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftCover; UPROPERTY() TObjectPtr<UStaticMeshComponent> RightCover; UPROPERTY() TObjectPtr<UStaticMeshComponent> Pages; UPROPERTY() TObjectPtr<UTextRenderComponent> Title; bool bTargetOpen=false; float OpenAlpha=0.f; FRotator ClosedLeft; FRotator ClosedRight;
};
