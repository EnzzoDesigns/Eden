// Round parchment minimap (top right): map image with circular mask, frame ring, compass letters,
// rotating player arrow, POI pins and the quest objective marker.
// The widget tree is built in C++ when the (optional) WBP_Minimap subclass has no designer tree.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EdenMinimapWidget.generated.h"

class UCanvasPanel;
class UImage;
class UTextBlock;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UEdenMinimapComponent;
class UTexture;

UCLASS()
class EDENTHREADANDASH_API UEdenMinimapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenMinimapWidget(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "Minimap")
	void SetMinimapComponent(UEdenMinimapComponent* InMinimap);

	/** Map diameter in Slate units (256 at 1080p; DPI scaling handles 1440p). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Layout")
	float MapSize = 256.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Layout")
	FVector2D ScreenMargin = FVector2D(24.f, 24.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Layout")
	float ArrowSize = 24.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Layout")
	float PinSize = 12.f;

	/** Pins and the quest marker are clamped to this fraction of the radius (inside the frame ring). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Layout")
	float RingClampFraction = 0.84f;

	/** Compass letters sit on the ring at this fraction of the radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Layout")
	float CompassRadiusFraction = 0.93f;

	/** Pins / quest marker refresh rate (the map and arrow update every frame, which is just a few parameter sets). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Layout")
	float PinUpdateInterval = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Materials")
	TSoftObjectPtr<UMaterialInterface> MapMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Materials")
	TSoftObjectPtr<UMaterialInterface> FrameMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Materials")
	TSoftObjectPtr<UMaterialInterface> ArrowMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Materials")
	TSoftObjectPtr<UMaterialInterface> PinMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Materials")
	FLinearColor QuestMarkerColor = FLinearColor(0.95f, 0.75f, 0.15f, 1.f);

	// Optional designer widgets (WBP_Minimap). If the WBP has no tree, these are created in code.
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Minimap") TObjectPtr<UImage> MapImage;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Minimap") TObjectPtr<UImage> FrameImage;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Minimap") TObjectPtr<UImage> ArrowImage;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Minimap") TObjectPtr<UCanvasPanel> PinLayer;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Minimap") TObjectPtr<UCanvasPanel> CompassLayer;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildDefaultTree();
	void SetupMaterials();
	void BuildPins();
	void UpdatePins();
	void UpdateCompass(float MapRotationDeg);
	void PlaceOnRing(UWidget* Widget, const FVector2D& Normalized, float RadiusFraction, bool bClamp);

	UPROPERTY(Transient) TObjectPtr<UEdenMinimapComponent> Minimap;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MapMID;
	UPROPERTY(Transient) TObjectPtr<UTexture> BoundTexture;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> PinImages;
	UPROPERTY(Transient) TObjectPtr<UImage> QuestMarker;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> CompassLetters; // N, E, S, W

	TArray<FVector> PinWorld;
	int32 BoundTextureVersion = -1;
	float PinTimer = 0.f;
	float LastCompassRotation = 1e9f;
};
