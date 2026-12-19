// Quest line under the minimap (below the location lines): parchment scroll with a small "QUEST" label and the Objective (14).
// The quest title ("The Living Canopy" placeholder) is no longer shown by default so it cannot be mistaken for the location (bShowQuestTitle).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EdenQuestLineWidget.generated.h"

class UBorder;
class UTextBlock;
class UMaterialInterface;

UCLASS()
class EDENTHREADANDASH_API UEdenQuestLineWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenQuestLineWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Layout")
	float Width = 320.f;

	/** Offset from the top-right corner to the top-centre of this widget: under the 256 px minimap (6 px gap) and the 2-line location block (56 px, UEdenLocationWidget) + 6 px. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Layout")
	FVector2D ScreenOffset = FVector2D(-(24.f + 128.f), 24.f + 256.f + 6.f + 56.f + 6.f);

	/** Show the quest title (bold 20) above the objective. Off: only a small "QUEST" label + the objective. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Layout")
	bool bShowQuestTitle = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Layout")
	FText HeaderLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Style")
	TSoftObjectPtr<UMaterialInterface> BackgroundMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Style")
	FLinearColor TextColor = FLinearColor(0.22f, 0.13f, 0.06f, 1.f);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest") TObjectPtr<UBorder> Background;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest") TObjectPtr<UTextBlock> HeaderText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest") TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest") TObjectPtr<UTextBlock> ObjectiveText;

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void Refresh();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildDefaultTree();
	UFUNCTION() void HandleQuestChanged();
};
