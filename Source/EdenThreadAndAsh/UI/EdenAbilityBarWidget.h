// Round ability buttons, bottom right (replaces the 7 rectangular WBP_RPGHud skill buttons, which AEdenHUD collapses at runtime).
// Look: dark disc, thin gold/bronze rim, soft gold glow, glowing gold line-glyph, small dark badge underneath naming the bound
// button. Badges follow the player's bindings (UEdenInputBindingsSubsystem) and switch between controller glyphs and keyboard keys
// with the last device used. Everything is painted in C++ (placeholder vector glyphs, no textures, no WBP).
// Left to right: Menu, Vessel, Ward, Volley, Pierce, Dash, Bow (large). A click taps the action (same as pressing its key).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Input/EdenInputBindings.h"
#include "EdenAbilityBarWidget.generated.h"

UCLASS()
class EDENTHREADANDASH_API UEdenAbilityBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenAbilityBarWidget(const FObjectInitializer& ObjectInitializer);

	/** Pin to the bottom-right corner. Call after AddToViewport (the viewport subsystem resets the slot when adding). */
	void ApplyViewportPlacement();
	int32 GetPaintCount() const { return PaintCount; }
	int32 GetSlotCount() const { return Slots.Num(); }

	UPROPERTY(EditAnywhere, Category = "AbilityBar|Layout") float ButtonSize = 62.f;
	UPROPERTY(EditAnywhere, Category = "AbilityBar|Layout") float BigButtonSize = 84.f;
	UPROPERTY(EditAnywhere, Category = "AbilityBar|Layout") float Gap = 18.f;
	/** Distance from the bottom-right screen corner. */
	UPROPERTY(EditAnywhere, Category = "AbilityBar|Layout") FVector2D ScreenMargin = FVector2D(28.f, 22.f);

	/** "5/5" etc. shown on the Vessel button (read from WBP_RPGHud's potion text by AEdenHUD). Empty = hidden. */
	void SetVesselCount(const FString& Count) { VesselCount = Count; }

	/** Badge text a button shows right now (used by the Eden.Input tests and the log). */
	static FString BadgeFor(const FEdenBindingSet& Set, EEdenBarAction Action, EEdenInputDevice Device) { return FEdenBindingSet::BadgeText(Set.Get(Action, Device)); }
	FString CurrentBadge(EEdenBarAction Action) const;
	FVector2D GetBarSize() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

private:
	struct FSlotLayout { EEdenBarAction Action; FVector2f Center; float Size; };
	void BuildLayout();
	int32 HitTest(const FVector2f& Local) const;
	void HandleActionPressed(EEdenBarAction Action);
	void PaintGlyph(EEdenBarAction Action, const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const FVector2f& C, float R, float Alpha) const;

	TArray<FSlotLayout> Slots;
	mutable int32 PaintCount = 0;
	float Flash[FEdenBindingSet::NumActions] = {};
	int32 Hovered = INDEX_NONE;
	FString VesselCount;
	FDelegateHandle PressedHandle;
	TWeakObjectPtr<UEdenInputBindingsSubsystem> Bindings;

	FSlateBrush GlowBrush;
	FSlateBrush DiscBrush;
	FSlateBrush InnerRingBrush;
	FSlateBrush HoverRingBrush;
	FSlateBrush BadgeBrush;
	FSlateBrush BigBadgeBrush;
};
