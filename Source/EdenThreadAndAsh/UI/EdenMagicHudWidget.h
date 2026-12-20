// Lightweight native C++ HUD widget for Enzzo Magic Lab state (mirrors src/components/game/Hud.tsx).
// Collapsed during Bow Stance; visible in Magic Stance / Grimoire Mode.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EdenMagicHudWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UBorder;
class UEnzzoMagicComponent;

UCLASS()
class EDENTHREADANDASH_API UEdenMagicHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenMagicHudWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	UEnzzoMagicComponent* ResolveMagicComponent();

	TWeakObjectPtr<APawn> CachedPawn;
	TWeakObjectPtr<UEnzzoMagicComponent> CachedMagic;

	UPROPERTY(Transient) TObjectPtr<UBorder> RootPanel;
	UPROPERTY(Transient) TObjectPtr<UBorder> CrosshairDot;
	UPROPERTY(Transient) TObjectPtr<UBorder> CrosshairTop;
	UPROPERTY(Transient) TObjectPtr<UBorder> CrosshairBottom;
	UPROPERTY(Transient) TObjectPtr<UBorder> CrosshairLeft;
	UPROPERTY(Transient) TObjectPtr<UBorder> CrosshairRight;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MPText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> MPBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SpellSlotsText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ChargeBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TargetStatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RuneStatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CounterText;
};
