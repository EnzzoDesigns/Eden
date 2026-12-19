#include "UI/EdenTimeOfDayWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Engine/World.h"
#include "Styling/SlateBrush.h"
#include "World/EdenTimeOfDayMath.h"
#include "World/EdenTimeOfDaySettings.h"
#include "World/EdenTimeOfDaySubsystem.h"

namespace
{
	FSlateBrush MakeDisc(float Size)
	{
		FSlateBrush B;
		B.DrawAs = ESlateBrushDrawType::RoundedBox;
		B.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		B.TintColor = FSlateColor(FLinearColor::White);
		B.ImageSize = FVector2D(Size, Size);
		return B;
	}
	FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, float T) { return FLinearColor(A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T, A.A + (B.A - A.A) * T); }
}

TSharedRef<SWidget> UEdenTimeOfDayWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) { BuildTree(); }
	return Super::RebuildWidget();
}

void UEdenTimeOfDayWidget::BuildTree()
{
	const UEdenTimeOfDaySettings* Cfg = GetDefault<UEdenTimeOfDaySettings>();
	IconSize = Cfg->IconSize;
	BodySize = IconSize * 0.42f;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("IconBox"));
	Box->SetWidthOverride(IconSize);
	Box->SetHeightOverride(IconSize);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box))
	{
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(1.f, 0.f));   // right edge of the icon sits left of the minimap
		S->SetPosition(FVector2D(-(Cfg->MinimapMargin + Cfg->MinimapSize + Cfg->IconGap), Cfg->MinimapMargin));
		S->SetAutoSize(true);
	}
	UCanvasPanel* Inner = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Inner"));
	Box->AddChild(Inner);

	auto AddDisc = [&](const TCHAR* Name, float W, float H, const FVector2D& TopLeft, bool bRound) -> UImage*
	{
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
		FSlateBrush B = MakeDisc(FMath::Min(W, H));
		if (!bRound) { B.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius; B.OutlineSettings.CornerRadii = FVector4(W * 0.5f, W * 0.5f, W * 0.5f, W * 0.5f); }
		B.ImageSize = FVector2D(W, H);
		Img->SetBrush(B);
		if (UCanvasPanelSlot* S = Inner->AddChildToCanvas(Img)) { S->SetAutoSize(false); S->SetSize(FVector2D(W, H)); S->SetPosition(TopLeft); }
		return Img;
	};

	Back = AddDisc(TEXT("Back"), IconSize, IconSize, FVector2D::ZeroVector, true);
	{
		FSlateBrush B = Back->GetBrush();
		B.OutlineSettings.Color = FSlateColor(FLinearColor(0.97f, 0.91f, 0.76f, 0.9f));   // same cream as the location text
		B.OutlineSettings.Width = 2.f;
		Back->SetBrush(B);
	}

	// sun rays: 8 thin bars around the body, rotated
	const FVector2D C(IconSize * 0.5f, IconSize * 0.5f);
	const float RayLen = IconSize * 0.13f, RayW = 2.5f, RayR = IconSize * 0.31f;
	for (int32 i = 0; i < 8; ++i)
	{
		const float A = i * (PI / 4.f);
		const FVector2D Mid = C + FVector2D(FMath::Sin(A), -FMath::Cos(A)) * RayR;
		UImage* R = AddDisc(*FString::Printf(TEXT("Ray%d"), i), RayW, RayLen, Mid - FVector2D(RayW, RayLen) * 0.5f, false);
		R->SetRenderTransformAngle(FMath::RadiansToDegrees(A));
		Rays.Add(R);
	}
	Body = AddDisc(TEXT("Body"), BodySize, BodySize, C - FVector2D(BodySize, BodySize) * 0.5f, true);
	Bite = AddDisc(TEXT("Bite"), BodySize * 0.92f, BodySize * 0.92f, C - FVector2D(BodySize, BodySize) * 0.5f + FVector2D(BodySize * 0.30f, -BodySize * 0.14f), true);
}

void UEdenTimeOfDayWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UWorld* W = GetWorld()) { Sub = W->GetSubsystem<UEdenTimeOfDaySubsystem>(); }
	Refresh();
}

void UEdenTimeOfDayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Accum += InDeltaTime;
	if (Accum < 0.1f) { return; }   // 10 Hz is plenty for a clock icon
	Accum = 0.f;
	Refresh();
}

void UEdenTimeOfDayWidget::Refresh()
{
	if (!Sub || !Back || !Body) { return; }
	const EdenTOD::FSkyState& S = Sub->GetSkyState();
	const float SunAmt = EdenTOD::SmoothStep(-6.f, 2.f, S.SunElevDeg);   // 1 = sun icon, 0 = moon icon
	const float Low = 1.f - EdenTOD::SmoothStep(0.f, 25.f, S.SunElevDeg);   // 1 at the horizon

	const FLinearColor BackDay(0.10f, 0.17f, 0.30f, 1.f), BackNight(0.03f, 0.04f, 0.09f, 1.f);
	const FLinearColor BackCol = Mix(BackNight, BackDay, S.DayAlpha);
	Back->SetColorAndOpacity(BackCol);

	const FLinearColor SunHigh(1.f, 0.88f, 0.45f, 1.f), SunLow(1.f, 0.45f, 0.16f, 1.f), MoonCol(0.84f, 0.90f, 1.f, 1.f);
	const FLinearColor SunCol = Mix(SunHigh, SunLow, Low);
	Body->SetColorAndOpacity(Mix(MoonCol, SunCol, SunAmt));
	if (Bite) { FLinearColor B = BackCol; B.A = 1.f - SunAmt; Bite->SetColorAndOpacity(B); }
	for (UImage* R : Rays) { if (R) { FLinearColor C = SunCol; C.A = SunAmt * 0.95f; R->SetColorAndOpacity(C); } }

	// the sun sinks a little toward the horizon line at sunrise / sunset
	if (UCanvasPanelSlot* BS = Cast<UCanvasPanelSlot>(Body->Slot))
	{
		const FVector2D C(IconSize * 0.5f, IconSize * 0.5f);
		BS->SetPosition(C - FVector2D(BodySize, BodySize) * 0.5f + FVector2D(0.f, Low * SunAmt * IconSize * 0.10f));
	}
}
