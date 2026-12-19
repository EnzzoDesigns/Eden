#include "UI/EdenLocationWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"

UEdenLocationWidget::UEdenLocationWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	LocationFont = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/UI/Fonts/Cinzel/Cinzel-Regular.Cinzel-Regular")));
}

UFont* UEdenLocationWidget::ResolveFont()
{
	UObject* Obj = LocationFont.LoadSynchronous();
	if (UFont* AsFont = Cast<UFont>(Obj)) { return AsFont; }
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
	return nullptr;
}

TSharedRef<SWidget> UEdenLocationWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) { BuildDefaultTree(); }
	return Super::RebuildWidget();
}

void UEdenLocationWidget::BuildDefaultTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LocationBox"));
	Box->SetWidthOverride(Width);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box))
	{
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(ScreenOffset);
		S->SetAutoSize(true);
	}

	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Lines"));
	Box->AddChild(VB);

	UFont* Font = ResolveFont();
	auto MakeText = [&](const TCHAR* Name, int32 Size, const char* FallbackStyle, UTextBlock*& OutText)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(FallbackStyle, Size);
		if (Font) { Info.FontObject = Font; Info.TypefaceFontName = TEXT("Regular"); Info.Size = Size; }
		Info.OutlineSettings.OutlineSize = OutlineSize;
		Info.OutlineSettings.OutlineColor = OutlineColor;
		T->SetFont(Info);
		T->SetJustification(ETextJustify::Center);
		T->SetColorAndOpacity(FSlateColor(TextColor));
		T->SetRenderOpacity(0.f);
		if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(T)) { VS->SetHorizontalAlignment(HAlign_Fill); }
		OutText = T;
	};
	UTextBlock* R = nullptr; UTextBlock* P = nullptr;
	MakeText(TEXT("RegionText"), RegionFontSize, "Bold", R);
	MakeText(TEXT("PlaceText"), PlaceFontSize, "Regular", P);
	RegionText = R;
	PlaceText = P;
}

void UEdenLocationWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UWorld* World = GetWorld())
	{
		Subsystem = World->GetSubsystem<UEdenRegionSubsystem>();
		if (Subsystem)
		{
			Subsystem->OnLocationChanged.AddUniqueDynamic(this, &UEdenLocationWidget::HandleLocationChanged);
			const FEdenLocationState Now = Subsystem->GetCurrentState();
			if (!Now.RegionName.IsEmpty() || !Now.LocationName.IsEmpty()) { ApplyState(Now, /*bInstant*/ true); }
		}
	}
}

void UEdenLocationWidget::NativeDestruct()
{
	if (Subsystem) { Subsystem->OnLocationChanged.RemoveDynamic(this, &UEdenLocationWidget::HandleLocationChanged); }
	Super::NativeDestruct();
}

void UEdenLocationWidget::HandleLocationChanged(const FEdenLocationState& State)
{
	// the very first commit (nothing shown yet) appears with a fade-in, later ones as a change
	ApplyState(State, /*bInstant*/ false);
}

void UEdenLocationWidget::ApplyState(const FEdenLocationState& State, bool bInstant)
{
	if (bInstant || State.bRegionChanged) { SetLine(0, State.RegionName, bInstant); }
	if (bInstant || State.bLocationChanged) { SetLine(1, State.LocationName, bInstant); }
}

void UEdenLocationWidget::SetLine(int32 Line, const FText& NewText, bool bInstant)
{
	FLine& L = Lines[Line];
	UTextBlock* T = GetText(Line);
	if (NewText.EqualTo(L.Target) && !bInstant) { return; }
	L.Target = NewText;
	if (bInstant)
	{
		L.Shown = NewText;
		L.Alpha = NewText.IsEmpty() ? 0.f : 1.f;
		L.Phase = EPhase::Idle;
		if (T) { T->SetText(L.Shown); }
		ApplyLine(Line);
		return;
	}
	if (!L.Shown.IsEmpty() && NewText.EqualTo(L.Shown) && L.Phase == EPhase::FadingOut)   // changed back before the swap: just fade the same text back in
	{
		L.Phase = EPhase::FadingIn;
	}
	else if (L.Shown.IsEmpty())     // nothing on screen yet: swap and fade in
	{
		L.Shown = NewText;
		L.Alpha = 0.f;
		L.Phase = NewText.IsEmpty() ? EPhase::Idle : EPhase::FadingIn;
		if (T) { T->SetText(L.Shown); }
	}
	else                            // fade the old text out first (also when the target changes mid-fade)
	{
		L.Phase = EPhase::FadingOut;
	}
	ApplyLine(Line);
}

void UEdenLocationWidget::TickLine(int32 Line, float Dt)
{
	FLine& L = Lines[Line];
	if (L.Phase == EPhase::Idle) { return; }
	if (L.Phase == EPhase::FadingOut)
	{
		L.Alpha -= Dt / FMath::Max(FadeOutSeconds, KINDA_SMALL_NUMBER);
		if (L.Alpha <= 0.f)
		{
			L.Alpha = 0.f;
			L.Shown = L.Target;
			if (UTextBlock* T = GetText(Line)) { T->SetText(L.Shown); }
			L.Phase = L.Shown.IsEmpty() ? EPhase::Idle : EPhase::FadingIn;
		}
	}
	else
	{
		L.Alpha += Dt / FMath::Max(FadeInSeconds, KINDA_SMALL_NUMBER);
		if (L.Alpha >= 1.f) { L.Alpha = 1.f; L.Phase = EPhase::Idle; }
	}
	ApplyLine(Line);
}

void UEdenLocationWidget::ApplyLine(int32 Line)
{
	if (UTextBlock* T = GetText(Line))
	{
		T->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, Lines[Line].Alpha));
		// Hidden (not Collapsed) keeps the line's height, so the block under it never jumps.
		T->SetVisibility(Lines[Line].Shown.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}
}

void UEdenLocationWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickLine(0, InDeltaTime);
	TickLine(1, InDeltaTime);
}
