#include "UI/EdenMagicHudWidget.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"

namespace EdenMagicHudStyle
{
	static const FLinearColor Gold(1.00f, 0.80f, 0.36f, 1.0f);
	static const FLinearColor Cream(0.98f, 0.94f, 0.84f, 1.0f);
	static const FLinearColor Cyan(0.37f, 0.89f, 1.00f, 1.0f);
	static const FLinearColor Violet(0.71f, 0.55f, 1.00f, 1.0f);
	static const FLinearColor Muted(0.78f, 0.72f, 0.60f, 1.0f);
	static FSlateFontInfo Font(const char* Style, int32 Size) { return FCoreStyle::GetDefaultFontStyle(Style, Size); }
}

UEdenMagicHudWidget::UEdenMagicHudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
}

TSharedRef<SWidget> UEdenMagicHudWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UEdenMagicHudWidget::BuildTree()
{
	using namespace EdenMagicHudStyle;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MagicHudRoot"));
	WidgetTree->RootWidget = Root;

	// Center-screen aiming crosshair (collapsed outside Magic Stance)
	auto MakePip = [this, Root](const TCHAR* Name, FVector2D Offset, FVector2D Size) -> UBorder*
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		B->SetBrushColor(Cream);
		B->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(B))
		{
			S->SetAnchors(FAnchors(0.5f, 0.5f));
			S->SetAlignment(FVector2D(0.5f, 0.5f));
			S->SetPosition(Offset);
			S->SetSize(Size);
		}
		return B;
	};
	CrosshairDot    = MakePip(TEXT("CrosshairDot"),    FVector2D(0.f, 0.f),    FVector2D(4.f, 4.f));
	CrosshairTop    = MakePip(TEXT("CrosshairTop"),    FVector2D(0.f, -10.f),  FVector2D(2.f, 7.f));
	CrosshairBottom = MakePip(TEXT("CrosshairBottom"), FVector2D(0.f, 10.f),   FVector2D(2.f, 7.f));
	CrosshairLeft   = MakePip(TEXT("CrosshairLeft"),   FVector2D(-10.f, 0.f),  FVector2D(7.f, 2.f));
	CrosshairRight  = MakePip(TEXT("CrosshairRight"),  FVector2D(10.f, 0.f),   FVector2D(7.f, 2.f));

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MagicHudSize"));
	Box->SetWidthOverride(540.0f);
	if (UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Box))
	{
		Slot->SetAnchors(FAnchors(0.5f, 1.0f));
		Slot->SetAlignment(FVector2D(0.5f, 1.0f));
		Slot->SetPosition(FVector2D(0.0f, -26.0f));
		Slot->SetAutoSize(true);
	}

	RootPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MagicHudPanel"));
	FSlateRoundedBoxBrush PanelBrush(FLinearColor(0.035f, 0.028f, 0.022f, 0.88f), 10.0f, FLinearColor(0.72f, 0.53f, 0.24f, 0.95f), 1.5f);
	RootPanel->SetBrush(PanelBrush);
	RootPanel->SetPadding(FMargin(14.0f, 10.0f));
	Box->AddChild(RootPanel);

	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MagicHudColumn"));
	RootPanel->SetContent(VB);

	auto MakeText = [this, VB](const TCHAR* Name, const char* Style, int32 Size, const FLinearColor& Color, FMargin Pad) -> UTextBlock*
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		T->SetFont(Font(Style, Size));
		T->SetColorAndOpacity(FSlateColor(Color));
		T->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(T))
		{
			VS->SetPadding(Pad);
			VS->SetHorizontalAlignment(HAlign_Fill);
		}
		return T;
	};

	HeaderText = MakeText(TEXT("MagicHeader"), "Bold", 11, Gold, FMargin(0.f, 0.f, 0.f, 4.f));
	HeaderText->SetText(FText::FromString(TEXT("GRIMOIRE STANCE  •  LMB Firebolt  |  Hold to Channel Magic Circles")));

	// Owl Mage Arcane MP Bar (drains on cast / hold, replenishes over time)
	MPText = MakeText(TEXT("OwlMPText"), "Bold", 10, Cyan, FMargin(0.f, 0.f, 0.f, 2.f));
	MPText->SetText(FText::FromString(TEXT("MP 100 / 100")));

	MPBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("OwlMPBar"));
	MPBar->SetPercent(1.0f);
	MPBar->SetFillColorAndOpacity(FLinearColor(0.22f, 0.52f, 1.00f, 1.0f));
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(MPBar))
	{
		VS->SetPadding(FMargin(8.f, 0.f, 8.f, 6.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	SpellSlotsText = MakeText(TEXT("SpellSlots"), "Bold", 12, Cream, FMargin(0.f, 0.f, 0.f, 6.f));

	ChargeBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ChargeBar"));
	ChargeBar->SetPercent(0.0f);
	ChargeBar->SetFillColorAndOpacity(Violet);
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(ChargeBar))
	{
		VS->SetPadding(FMargin(8.f, 0.f, 8.f, 6.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	TargetStatusText = MakeText(TEXT("TargetStatus"), "Bold", 11, Cyan, FMargin(0.f, 0.f, 0.f, 2.f));
	RuneStatusText = MakeText(TEXT("RuneStatus"), "Regular", 10, Muted, FMargin(0.f, 0.f, 0.f, 2.f));
	CounterText = MakeText(TEXT("CounterText"), "Regular", 10, Muted, FMargin(0.f, 0.f, 0.f, 0.f));

	RootPanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UEdenMagicHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

UEnzzoMagicComponent* UEdenMagicHudWidget::ResolveMagicComponent()
{
	APlayerController* PC = GetOwningPlayer();
	APawn* CurrentPawn = PC ? PC->GetPawn() : nullptr;
	if (CurrentPawn != CachedPawn.Get())
	{
		CachedPawn = CurrentPawn;
		CachedMagic = CurrentPawn ? CurrentPawn->FindComponentByClass<UEnzzoMagicComponent>() : nullptr;
	}
	return CachedMagic.Get();
}

void UEdenMagicHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	UEnzzoMagicComponent* Magic = ResolveMagicComponent();
	if (!Magic || !RootPanel)
	{
		return;
	}

	const FEnzzoMagicHudState State = Magic->GetMagicHudState();
	auto SetCrosshairVis = [this](ESlateVisibility Vis, const FLinearColor& Color)
	{
		for (UBorder* Pip : { CrosshairDot.Get(), CrosshairTop.Get(), CrosshairBottom.Get(), CrosshairLeft.Get(), CrosshairRight.Get() })
		{
			if (Pip)
			{
				Pip->SetVisibility(Vis);
				Pip->SetBrushColor(Color);
			}
		}
	};

	if (!State.bMagicStanceActive)
	{
		if (RootPanel->GetVisibility() != ESlateVisibility::Collapsed)
		{
			RootPanel->SetVisibility(ESlateVisibility::Collapsed);
			SetCrosshairVis(ESlateVisibility::Collapsed, EdenMagicHudStyle::Cream);
		}
		return;
	}

	if (RootPanel->GetVisibility() != ESlateVisibility::Visible)
	{
		RootPanel->SetVisibility(ESlateVisibility::Visible);
	}

	const FLinearColor ReticleColor = State.bInPerfectWindow
		? FLinearColor(1.0f, 0.86f, 0.22f, 1.0f)
		: (!State.HoldingLabel.IsEmpty()
			? FLinearColor::White
			: (State.bCharging ? EdenMagicHudStyle::Violet : (!State.TargetLabel.IsEmpty() ? EdenMagicHudStyle::Cyan : EdenMagicHudStyle::Cream)));
	SetCrosshairVis(ESlateVisibility::Visible, ReticleColor);

	// Update Owl MP Bar & Status
	const float MpRatio = State.MaxMP > 0.0f ? FMath::Clamp(State.CurrentMP / State.MaxMP, 0.0f, 1.0f) : 0.0f;
	if (MPBar)
	{
		MPBar->SetPercent(MpRatio);
		const FLinearColor MpCol = (MpRatio < 0.22f)
			? FLinearColor(0.95f, 0.28f, 0.22f, 1.0f)
			: (State.bInPerfectWindow
				? FLinearColor(1.0f, 0.84f, 0.20f, 1.0f)
				: (State.bIsChanneling ? FLinearColor(0.55f, 0.35f, 1.00f, 1.0f) : FLinearColor(0.20f, 0.56f, 1.00f, 1.0f)));
		MPBar->SetFillColorAndOpacity(MpCol);
	}
	if (MPText)
	{
		FString Suffix;
		if (State.bPerfectReleaseFlash)
		{
			Suffix = TEXT("  ★ PERFECT RELEASE (1.85x)!");
		}
		else if (State.bInPerfectWindow)
		{
			Suffix = TEXT("  ★ PERFECT TIMING (1.85x) — RELEASE NOW!");
		}
		else if (State.bFireboltBursting)
		{
			Suffix = TEXT("  •  BURST FIRE (0.62x Rapid)");
		}
		else if (State.bIsChanneling)
		{
			Suffix = FString::Printf(TEXT("  •  AMPLIFYING (%.2fx)"), State.ChannelPowerMultiplier);
		}
		else if (MpRatio < 0.99f)
		{
			Suffix = TEXT("  •  REGEN");
		}
		MPText->SetText(FText::FromString(FString::Printf(TEXT("ARCANE MP  %d / %d%s"), FMath::RoundToInt(State.CurrentMP), FMath::RoundToInt(State.MaxMP), *Suffix)));
	}

	if (SpellSlotsText && State.CooldownFractions.Num() >= FEnzzoMagicLabConfig::NumSpells)
	{
		static const TCHAR* Names[FEnzzoMagicLabConfig::NumSpells] = {
			TEXT("Fire"), TEXT("Grav"), TEXT("Blast"), TEXT("Singul"), TEXT("Wind"), TEXT("Frost"), TEXT("Explode")
		};
		FString Line;
		for (int32 i = 0; i < FEnzzoMagicLabConfig::NumSpells; ++i)
		{
			if (i > 0) { Line += TEXT(" | "); }
			const bool bSel = (static_cast<int32>(State.SelectedSpell) == i);
			const float CdSec = State.CooldownSecondsRemaining.IsValidIndex(i) ? State.CooldownSecondsRemaining[i] : 0.0f;
			const FString CdTag = CdSec > 0.05f ? FString::Printf(TEXT(" %.1fs"), CdSec) : TEXT("");
			Line += bSel ? FString::Printf(TEXT("[*%s*%s]"), Names[i], *CdTag) : FString::Printf(TEXT("%s%s"), Names[i], *CdTag);
		}
		SpellSlotsText->SetText(FText::FromString(Line));
	}

	if (ChargeBar)
	{
		const bool bShowResonance = State.bCharging || (State.bIsChanneling && !State.bFireboltBursting);
		ChargeBar->SetVisibility(bShowResonance ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		ChargeBar->SetPercent(State.bCharging ? FMath::Max(State.ChargeLevel, State.ResonanceProgress) : State.ResonanceProgress);
		ChargeBar->SetFillColorAndOpacity(State.bInPerfectWindow
			? FLinearColor(1.0f, 0.85f, 0.18f, 1.0f)
			: EdenMagicHudStyle::Violet);
	}

	if (TargetStatusText)
	{
		if (!State.HoldingLabel.IsEmpty())
		{
			TargetStatusText->SetText(FText::FromString(FString::Printf(TEXT("HOLDING: %s  (Release to Throw)"), *State.HoldingLabel)));
			TargetStatusText->SetVisibility(ESlateVisibility::Visible);
		}
		else if (!State.TargetLabel.IsEmpty())
		{
			TargetStatusText->SetText(FText::FromString(FString::Printf(TEXT("TARGET: %s"), *State.TargetLabel)));
			TargetStatusText->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			TargetStatusText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (RuneStatusText)
	{
		const TCHAR* StateName =
			State.LabCastState == EEnzzoLabCastState::Charging ? TEXT("CHARGING") :
			State.LabCastState == EEnzzoLabCastState::Releasing ? TEXT("RELEASING") :
			State.LabCastState == EEnzzoLabCastState::Interrupted ? TEXT("INTERRUPTED") : TEXT("READY");

		FString RuneLine = FString::Printf(TEXT("Cast: %s"), StateName);
		if (State.RuneProgress.Signs.Num() > 0)
		{
			RuneLine += TEXT("  •  Runes: ");
			for (const FEnzzoRuneSignProgress& S : State.RuneProgress.Signs)
			{
				RuneLine += (S.Key == EEnzzoRuneKey::Vael) ? (S.bWasHold ? TEXT("V+ ") : TEXT("V ")) : (S.bWasHold ? TEXT("O+ ") : TEXT("O "));
			}
		}
		else if (!State.LastRecognizedComboId.IsNone())
		{
			RuneLine += FString::Printf(TEXT("  •  Sign: %s"), *State.LastRecognizedComboId.ToString().ToUpper());
		}
		RuneStatusText->SetText(FText::FromString(RuneLine));
	}

	if (CounterText)
	{
		if (State.BrokenPropCount > 0 || State.DummyDamageTotal > 0)
		{
			CounterText->SetText(FText::FromString(FString::Printf(TEXT("Broken: %d   •   Dummy DMG: %d"), State.BrokenPropCount, State.DummyDamageTotal)));
			CounterText->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			CounterText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}
