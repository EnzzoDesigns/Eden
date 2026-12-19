#include "UI/EdenZoneBannerWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Styling/CoreStyle.h"

namespace
{
	static FSlateFontInfo MakeBannerFont(UFont* F, int32 Size, const char* FallbackStyle)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(FallbackStyle, Size);
		if (F)
		{
			// A runtime UFont imports its typeface under the name "Regular".
			Info.FontObject = F;
			Info.TypefaceFontName = TEXT("Regular");
			Info.Size = Size;
		}
		return Info;
	}
}

UFont* UEdenZoneBannerWidget::ResolveBannerFont()
{
	UObject* Obj = BannerFont.LoadSynchronous();
	if (UFont* AsFont = Cast<UFont>(Obj))
	{
		return AsFont;
	}
	if (UFontFace* Face = Cast<UFontFace>(Obj))
	{
		if (!WrappedFont)
		{
			WrappedFont = NewObject<UFont>(this, NAME_None, RF_Transient);
			WrappedFont->FontCacheType = EFontCacheType::Runtime;
			FTypefaceEntry& Entry = WrappedFont->CompositeFont.DefaultTypeface.Fonts.AddDefaulted_GetRef();
			Entry.Name = TEXT("Regular");
			Entry.Font = FFontData(Face);
		}
		return WrappedFont;
	}
	UE_LOG(LogTemp, Warning, TEXT("EdenZoneBanner: font %s not found, using Roboto"), *BannerFont.ToString());
	return nullptr;
}

UEdenZoneBannerWidget::UEdenZoneBannerWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	BannerFont = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/UI/Fonts/Cinzel/Cinzel-Regular.Cinzel-Regular")));
	RibbonMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Common/M_UIParchment.M_UIParchment")));
}

TSharedRef<SWidget> UEdenZoneBannerWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) { BuildDefaultTree(); }
	return Super::RebuildWidget();
}

void UEdenZoneBannerWidget::BuildDefaultTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RibbonBox"));
	Box->SetMinDesiredWidth(RibbonSize.X);
	Box->SetMinDesiredHeight(RibbonSize.Y);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box))
	{
		S->SetAnchors(FAnchors(0.5f, ScreenHeightFraction));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetPosition(FVector2D::ZeroVector);
		S->SetAutoSize(true);
	}

	Ribbon = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Ribbon"));
	Ribbon->SetPadding(FMargin(80.f, 14.f, 80.f, 16.f));
	Ribbon->SetHorizontalAlignment(HAlign_Center);
	Ribbon->SetVerticalAlignment(VAlign_Center);
	Box->AddChild(Ribbon);

	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Lines"));
	Ribbon->SetContent(VB);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	TitleText->SetFont(MakeBannerFont(ResolveBannerFont(), 36, "Regular"));
	TitleText->SetJustification(ETextJustify::Center);
	TitleText->SetColorAndOpacity(FSlateColor(TextColor));
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(TitleText)) { VS->SetHorizontalAlignment(HAlign_Center); }

	SubtitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SubtitleText"));
	SubtitleText->SetFont(MakeBannerFont(ResolveBannerFont(), 18, "Regular"));
	SubtitleText->SetJustification(ETextJustify::Center);
	SubtitleText->SetColorAndOpacity(FSlateColor(TextColor * FLinearColor(1.3f, 1.3f, 1.3f, 1.f)));
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(SubtitleText)) { VS->SetHorizontalAlignment(HAlign_Center); }
}

void UEdenZoneBannerWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (Ribbon)
	{
		if (UMaterialInterface* M = RibbonMaterial.LoadSynchronous())
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, this);
			MID->SetScalarParameterValue(TEXT("Ribbon"), 1.f);
			Ribbon->SetBrushFromMaterial(MID);
		}
		else { Ribbon->SetBrushColor(FLinearColor(0.86f, 0.78f, 0.62f, 0.9f)); }
	}
	if (!bShowing) { SetVisibility(ESlateVisibility::Collapsed); }
}

void UEdenZoneBannerWidget::ShowBanner(const FText& Title, const FText& Subtitle)
{
	if (TitleText) { TitleText->SetText(Title); }
	if (SubtitleText)
	{
		SubtitleText->SetText(Subtitle);
		SubtitleText->SetVisibility(Subtitle.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	Elapsed = 0.f;
	bShowing = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);

	if (FadeInOut)
	{
		SetRenderOpacity(1.f);
		PlayAnimation(FadeInOut);
	}
	else
	{
		SetRenderOpacity(0.f);
	}
}

void UEdenZoneBannerWidget::HideBanner()
{
	bShowing = false;
	if (FadeInOut) { StopAnimation(FadeInOut); }
	SetVisibility(ESlateVisibility::Collapsed);
}

void UEdenZoneBannerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bShowing) { return; }

	Elapsed += InDeltaTime;
	const float Total = FadeInSeconds + HoldSeconds + FadeOutSeconds;
	if (Elapsed >= Total) { HideBanner(); return; }
	if (FadeInOut) { return; } // the WBP animation drives opacity; we only time the collapse

	float Alpha = 1.f;
	if (Elapsed < FadeInSeconds) { Alpha = Elapsed / FMath::Max(FadeInSeconds, KINDA_SMALL_NUMBER); }
	else if (Elapsed > FadeInSeconds + HoldSeconds) { Alpha = 1.f - (Elapsed - FadeInSeconds - HoldSeconds) / FMath::Max(FadeOutSeconds, KINDA_SMALL_NUMBER); }
	SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Alpha, 0.f, 1.f)));
}
