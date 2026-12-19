#include "UI/EdenMinimapWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Styling/CoreStyle.h"
#include "UI/EdenMinimapComponent.h"
#include "UI/EdenQuestLineSubsystem.h"

UEdenMinimapWidget::UEdenMinimapWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	MapMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Minimap/M_MinimapMap.M_MinimapMap")));
	FrameMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Minimap/M_MinimapFrame.M_MinimapFrame")));
	ArrowMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Minimap/M_MinimapArrow.M_MinimapArrow")));
	PinMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Minimap/M_MinimapPin.M_MinimapPin")));
}

TSharedRef<SWidget> UEdenMinimapWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultTree();
	}
	return Super::RebuildWidget();
}

void UEdenMinimapWidget::BuildDefaultTree()
{
	// Full-screen canvas root (hit-test invisible) with the map anchored top right.
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MapBox"));
	Box->SetWidthOverride(MapSize);
	Box->SetHeightOverride(MapSize);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box))
	{
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(1.f, 0.f));
		S->SetPosition(FVector2D(-ScreenMargin.X, ScreenMargin.Y));
		S->SetAutoSize(true);
	}

	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("MapOverlay"));
	Box->AddChild(Overlay);

	auto AddFill = [Overlay](UWidget* W)
	{
		if (UOverlaySlot* OS = Overlay->AddChildToOverlay(W))
		{
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
		}
	};

	MapImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MapImage"));
	AddFill(MapImage);

	PinLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PinLayer"));
	AddFill(PinLayer);

	FrameImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("FrameImage"));
	AddFill(FrameImage);

	CompassLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CompassLayer"));
	AddFill(CompassLayer);

	ArrowImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ArrowImage"));
	ArrowImage->SetDesiredSizeOverride(FVector2D(ArrowSize, ArrowSize));
	if (UOverlaySlot* OS = Overlay->AddChildToOverlay(ArrowImage))
	{
		OS->SetHorizontalAlignment(HAlign_Center);
		OS->SetVerticalAlignment(VAlign_Center);
	}
	ArrowImage->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

	// Compass letters on the ring: red N, small E/S/W.
	static const TCHAR* Letters[4] = { TEXT("N"), TEXT("E"), TEXT("S"), TEXT("W") };
	CompassLetters.Reset();
	for (int32 i = 0; i < 4; ++i)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*FString::Printf(TEXT("Compass_%s"), Letters[i])));
		T->SetText(FText::FromString(Letters[i]));
		T->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", i == 0 ? 16 : 11));
		T->SetColorAndOpacity(i == 0 ? FSlateColor(FLinearColor(0.75f, 0.08f, 0.05f, 1.f)) : FSlateColor(FLinearColor(0.25f, 0.16f, 0.08f, 1.f)));
		T->SetShadowOffset(FVector2D(1.f, 1.f));
		T->SetShadowColorAndOpacity(FLinearColor(0.95f, 0.88f, 0.70f, 0.8f));
		if (UCanvasPanelSlot* CS = CompassLayer->AddChildToCanvas(T))
		{
			CS->SetAnchors(FAnchors(0.5f, 0.5f));
			CS->SetAlignment(FVector2D(0.5f, 0.5f));
			CS->SetAutoSize(true);
		}
		CompassLetters.Add(T);
	}
}

void UEdenMinimapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetupMaterials();
	BuildPins();
}

void UEdenMinimapWidget::SetMinimapComponent(UEdenMinimapComponent* InMinimap)
{
	Minimap = InMinimap;
	BoundTextureVersion = -1;
	BuildPins();
}

void UEdenMinimapWidget::SetupMaterials()
{
	if (MapImage && !MapMID)
	{
		if (UMaterialInterface* M = MapMaterial.LoadSynchronous())
		{
			MapMID = UMaterialInstanceDynamic::Create(M, this);
			MapImage->SetBrushFromMaterial(MapMID);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("EdenMinimap: %s missing, run tools/eden_ui_02_create_materials.py"), *MapMaterial.ToString());
		}
	}
	if (FrameImage)
	{
		if (UMaterialInterface* M = FrameMaterial.LoadSynchronous()) { FrameImage->SetBrushFromMaterial(M); }
	}
	if (ArrowImage)
	{
		if (UMaterialInterface* M = ArrowMaterial.LoadSynchronous()) { ArrowImage->SetBrushFromMaterial(M); }
		ArrowImage->SetDesiredSizeOverride(FVector2D(ArrowSize, ArrowSize));
	}
}

void UEdenMinimapWidget::BuildPins()
{
	if (!PinLayer || !WidgetTree) { return; }
	for (UImage* P : PinImages) { if (P) { P->RemoveFromParent(); } }
	PinImages.Reset();
	PinWorld.Reset();
	if (QuestMarker) { QuestMarker->RemoveFromParent(); QuestMarker = nullptr; }

	UMaterialInterface* PinMat = PinMaterial.LoadSynchronous();
	auto MakePin = [this, PinMat](const FLinearColor& Tint, UTexture2D* Icon, float Size) -> UImage*
	{
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (Icon) { Img->SetBrushFromTexture(Icon); Img->SetColorAndOpacity(Tint); }
		else if (PinMat)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(PinMat, this);
			MID->SetVectorParameterValue(TEXT("Color"), Tint);
			Img->SetBrushFromMaterial(MID);
		}
		else { Img->SetColorAndOpacity(Tint); }
		if (UCanvasPanelSlot* CS = PinLayer->AddChildToCanvas(Img))
		{
			CS->SetAnchors(FAnchors(0.5f, 0.5f));
			CS->SetAlignment(FVector2D(0.5f, 0.5f));
			CS->SetSize(FVector2D(Size, Size));
		}
		Img->SetVisibility(ESlateVisibility::Collapsed);
		return Img;
	};

	if (Minimap)
	{
		for (const FEdenMapPOIRow& Row : Minimap->GetPOIs())
		{
			PinImages.Add(MakePin(Row.Tint, Row.Icon.LoadSynchronous(), PinSize));
			PinWorld.Add(Row.WorldCm);
		}
	}
	QuestMarker = MakePin(QuestMarkerColor, nullptr, PinSize * 1.5f);
	PinTimer = PinUpdateInterval; // update on next tick
}

void UEdenMinimapWidget::PlaceOnRing(UWidget* Widget, const FVector2D& Normalized, float RadiusFraction, bool bClamp)
{
	if (!Widget) { return; }
	FVector2D N = Normalized;
	if (bClamp && N.SizeSquared() > 1.f) { N = N.GetSafeNormal(); }
	const FVector2D Pos = N * (MapSize * 0.5f * RadiusFraction);
	if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(Widget->Slot)) { CS->SetPosition(Pos); }
}

void UEdenMinimapWidget::UpdateCompass(float MapRotationDeg)
{
	if (FMath::IsNearlyEqual(MapRotationDeg, LastCompassRotation, 0.05f)) { return; }
	LastCompassRotation = MapRotationDeg;
	for (int32 i = 0; i < CompassLetters.Num(); ++i)
	{
		// N at the top rotated clockwise by the map rotation, then E/S/W every 90 degrees.
		const float A = FMath::DegreesToRadians(MapRotationDeg + 90.f * i);
		PlaceOnRing(CompassLetters[i], FVector2D(FMath::Sin(A), -FMath::Cos(A)), CompassRadiusFraction, false);
	}
}

void UEdenMinimapWidget::UpdatePins()
{
	if (!Minimap) { return; }
	for (int32 i = 0; i < PinImages.Num() && i < PinWorld.Num(); ++i)
	{
		FVector2D N;
		const bool bInside = Minimap->WorldToMinimap(PinWorld[i], N);
		// POIs only show while on the map; they are clamped so they never draw over the frame.
		PinImages[i]->SetVisibility(bInside ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bInside) { PlaceOnRing(PinImages[i], N, RingClampFraction, true); }
	}

	if (QuestMarker)
	{
		FVector Objective;
		UEdenQuestLineSubsystem* Quest = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEdenQuestLineSubsystem>() : nullptr;
		if (Quest && Quest->GetObjectiveLocation(Objective))
		{
			FVector2D N;
			Minimap->WorldToMinimap(Objective, N); // outside the zoom -> pinned to the ring edge in its direction
			QuestMarker->SetVisibility(ESlateVisibility::HitTestInvisible);
			PlaceOnRing(QuestMarker, N, RingClampFraction, true);
		}
		else
		{
			QuestMarker->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UEdenMinimapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Minimap) { return; }

	if (MapMID)
	{
		if (BoundTextureVersion != Minimap->GetTextureVersion() || BoundTexture != Minimap->GetMapTexture())
		{
			BoundTexture = Minimap->GetMapTexture();
			BoundTextureVersion = Minimap->GetTextureVersion();
			if (BoundTexture) { MapMID->SetTextureParameterValue(TEXT("MapTexture"), BoundTexture); }
		}
		FVector2D CenterUV; float Window = 0.f, RotRad = 0.f;
		Minimap->GetMapView(CenterUV, Window, RotRad);
		MapMID->SetVectorParameterValue(TEXT("MapCenter"), FLinearColor(static_cast<float>(CenterUV.X), static_cast<float>(CenterUV.Y), 0.f, 0.f));
		MapMID->SetScalarParameterValue(TEXT("UVWindow"), Window);
		MapMID->SetScalarParameterValue(TEXT("MapRotation"), RotRad);
	}

	if (ArrowImage) { ArrowImage->SetRenderTransformAngle(Minimap->GetArrowAngleDegrees()); }
	UpdateCompass(Minimap->GetMapRotationDegrees());

	PinTimer += InDeltaTime;
	if (PinTimer >= PinUpdateInterval)
	{
		PinTimer = 0.f;
		UpdatePins();
	}
}
