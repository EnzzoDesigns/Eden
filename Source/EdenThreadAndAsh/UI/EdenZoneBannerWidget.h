// "The Living Canopy" style zone-name popup: centred in the top third, parchment ribbon,
// fade in 0.4 s, hold 3 s, fade out 0.8 s. Collapsed (no tick, no paint) when not showing.
// If a WBP subclass provides a Widget Animation named "FadeInOut", that is played instead of the code fade.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EdenZoneBannerWidget.generated.h"

class UBorder;
class UTextBlock;
class UWidgetAnimation;
class UMaterialInterface;
class UFont;

UCLASS()
class EDENTHREADANDASH_API UEdenZoneBannerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenZoneBannerWidget(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "ZoneBanner")
	void ShowBanner(const FText& Title, const FText& Subtitle);

	UFUNCTION(BlueprintCallable, Category = "ZoneBanner")
	void HideBanner();

	UFUNCTION(BlueprintPure, Category = "ZoneBanner")
	bool IsShowing() const { return bShowing; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Timing") float FadeInSeconds = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Timing") float HoldSeconds = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Timing") float FadeOutSeconds = 0.8f;

	/** Vertical position of the banner centre as a fraction of screen height (top third). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Layout") float ScreenHeightFraction = 0.22f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Layout") FVector2D RibbonSize = FVector2D(760.f, 130.f);

	/** Cinzel (SIL Open Font License 1.1; license in tools/eden_ui/fonts/cinzel/OFL.txt). Used for title and subtitle.
	    Accepts a UFont or a UFontFace (a .ttf import creates a UFontFace; it is wrapped in a transient runtime UFont).
	    Falls back to the engine's Roboto if the font asset has not been imported yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Style", meta = (AllowedClasses = "/Script/Engine.Font,/Script/Engine.FontFace")) TSoftObjectPtr<UObject> BannerFont;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Style") TSoftObjectPtr<UMaterialInterface> RibbonMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZoneBanner|Style") FLinearColor TextColor = FLinearColor(0.20f, 0.12f, 0.05f, 1.f);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "ZoneBanner") TObjectPtr<UBorder> Ribbon;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "ZoneBanner") TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "ZoneBanner") TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(Transient, BlueprintReadOnly, meta = (BindWidgetAnimOptional), Category = "ZoneBanner") TObjectPtr<UWidgetAnimation> FadeInOut;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildDefaultTree();
	UFont* ResolveBannerFont();
	UPROPERTY(Transient) TObjectPtr<UFont> WrappedFont;
	float Elapsed = 0.f;
	bool bShowing = false;
};
