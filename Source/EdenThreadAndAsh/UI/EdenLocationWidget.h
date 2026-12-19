// Two text lines under the minimap: line 1 = region (20 pt), line 2 = named place (14 pt, empty in the wilderness).
// Listens to UEdenRegionSubsystem::OnLocationChanged. A changed line fades out (0.25 s), swaps its text, fades in (0.25 s) = 0.5 s total;
// only the line that changed fades. No background: cream text with a dark outline so it reads over the sky and the minimap frame.
// The widget tree is built in C++ (no WBP needed). Created by AEdenHUD::BeginPlay.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "World/EdenRegionSubsystem.h"
#include "EdenLocationWidget.generated.h"

class UTextBlock;
class UFont;

UCLASS()
class EDENTHREADANDASH_API UEdenLocationWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenLocationWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Layout") float Width = 320.f;
	/** Offset from the top-right corner to the top-centre of this block (same column as the 256 px minimap, 6 px under it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Layout") FVector2D ScreenOffset = FVector2D(-(24.f + 128.f), 24.f + 256.f + 6.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Layout") int32 RegionFontSize = 20;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Layout") int32 PlaceFontSize = 14;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Timing") float FadeOutSeconds = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Timing") float FadeInSeconds = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Style") FLinearColor TextColor = FLinearColor(0.97f, 0.91f, 0.76f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Style") FLinearColor OutlineColor = FLinearColor(0.04f, 0.02f, 0.01f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Style") int32 OutlineSize = 2;
	/** Cinzel like the zone banner; falls back to Roboto if the font asset is missing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location|Style", meta = (AllowedClasses = "/Script/Engine.Font,/Script/Engine.FontFace")) TSoftObjectPtr<UObject> LocationFont;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Location") TObjectPtr<UTextBlock> RegionText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Location") TObjectPtr<UTextBlock> PlaceText;

	/** bInstant = no fade (first show). Otherwise only the lines flagged in State fade. */
	UFUNCTION(BlueprintCallable, Category = "Location")
	void ApplyState(const FEdenLocationState& State, bool bInstant);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum class EPhase : uint8 { Idle, FadingOut, FadingIn };
	struct FLine
	{
		FText Shown;
		FText Target;
		float Alpha = 0.f;
		EPhase Phase = EPhase::Idle;
	};

	void BuildDefaultTree();
	UFont* ResolveFont();
	UTextBlock* GetText(int32 Line) const { return Line == 0 ? RegionText.Get() : PlaceText.Get(); }
	void SetLine(int32 Line, const FText& NewText, bool bInstant);
	void TickLine(int32 Line, float Dt);
	void ApplyLine(int32 Line);

	UFUNCTION() void HandleLocationChanged(const FEdenLocationState& State);

	FLine Lines[2];
	UPROPERTY(Transient) TObjectPtr<UFont> WrappedFont;
	UPROPERTY(Transient) TObjectPtr<UEdenRegionSubsystem> Subsystem;
};
