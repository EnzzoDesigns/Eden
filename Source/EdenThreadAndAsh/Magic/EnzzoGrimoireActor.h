#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Magic/EnzzoMagicTypes.h"
#include "Magic/EnzzoRuneRecognizer.h"
#include "EnzzoGrimoireActor.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class EDENTHREADANDASH_API AEnzzoGrimoireActor : public AActor
{
	GENERATED_BODY()

public:
	AEnzzoGrimoireActor();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Grimoire")
	void SetOpen(bool bOpen);

	/** Legacy & Magic Lab spell display update. */
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Grimoire")
	void SetSelection(EEnzzoElement Element);

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Grimoire")
	void SetLabSpellSelection(EEnzzoMagicLabSpell Spell);

	/** Browse the 9 Magic Lab grimoire pages from smallmagic/spellbook.js. */
	UFUNCTION(BlueprintCallable, Category = "MagicLab|Grimoire")
	void SetGrimoirePage(int32 PageIndex);

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Grimoire")
	void NextGrimoirePage();

	UFUNCTION(BlueprintCallable, Category = "MagicLab|Grimoire")
	void SetRuneFeedback(const FEnzzoRuneProgress& Progress, FName LastComboId);

	UFUNCTION(BlueprintPure, Category = "MagicLab|Grimoire")
	int32 GetCurrentPageIndex() const { return CurrentPageIndex; }

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftCover;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RightCover;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pages;
	UPROPERTY() TObjectPtr<UTextRenderComponent> Title;
	UPROPERTY() TObjectPtr<UTextRenderComponent> Subtitle;

	TArray<FEnzzoGrimoirePage> GrimoirePages;
	int32 CurrentPageIndex = 0;
	bool bTargetOpen = false;
	float OpenAlpha = 0.0f;
};
