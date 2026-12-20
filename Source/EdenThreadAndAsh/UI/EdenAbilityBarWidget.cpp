#include "UI/EdenAbilityBarWidget.h"
#include "Characters/EdenOwlMageCharacter.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Weapons/EdenDeerCombatComponent.h"

#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/SizeBox.h"
#include "Engine/GameInstance.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace EdenBar
{
	static const FLinearColor Gold(1.00f, 0.80f, 0.36f, 1.f);
	static const FLinearColor GoldGlow(1.00f, 0.72f, 0.24f, 1.f);
	static const FLinearColor Bronze(0.78f, 0.56f, 0.24f, 1.f);
	static const FLinearColor Cream(0.98f, 0.94f, 0.84f, 1.f);
	static const FLinearColor Disc(0.020f, 0.016f, 0.012f, 0.92f);
	static FSlateRoundedBoxBrush Round(const FLinearColor& Fill, const FLinearColor& Outline, float Width)
	{
		FSlateRoundedBoxBrush B(Fill, Outline, Width);
		B.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		return B;
	}
}

UEdenAbilityBarWidget::UEdenAbilityBarWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	GlowBrush = EdenBar::Round(FLinearColor(1.f, 0.72f, 0.24f, 1.f), FLinearColor::Transparent, 0.f);
	DiscBrush = EdenBar::Round(EdenBar::Disc, EdenBar::Bronze, 2.5f);
	InnerRingBrush = EdenBar::Round(FLinearColor::Transparent, FLinearColor(0.50f, 0.36f, 0.16f, 0.85f), 1.f);
	HoverRingBrush = EdenBar::Round(FLinearColor::Transparent, EdenBar::Gold, 2.f);
	BadgeBrush = EdenBar::Round(FLinearColor(0.045f, 0.035f, 0.03f, 0.96f), FLinearColor(0.60f, 0.45f, 0.22f, 1.f), 1.25f);
	BigBadgeBrush = EdenBar::Round(FLinearColor(0.045f, 0.035f, 0.03f, 0.96f), FLinearColor(0.70f, 0.52f, 0.25f, 1.f), 1.5f);
	BuildLayout();
}

void UEdenAbilityBarWidget::BuildLayout()
{
	Slots.Reset();
	const EEdenBarAction Order[] = { EEdenBarAction::Menu, EEdenBarAction::Vessel, EEdenBarAction::Ward, EEdenBarAction::Volley, EEdenBarAction::Pierce, EEdenBarAction::Dash, EEdenBarAction::Bow };
	const float Pad = 14.f;                 // room for the glow
	const float CenterY = Pad + BigButtonSize * 0.5f;
	float X = Pad;
	for (EEdenBarAction A : Order)
	{
		const float S = (A == EEdenBarAction::Bow) ? BigButtonSize : ButtonSize;
		Slots.Add({ A, FVector2f(X + S * 0.5f, CenterY + (A == EEdenBarAction::Bow ? 0.f : 6.f)), S });
		X += S + Gap;
	}
}

void UEdenAbilityBarWidget::ApplyViewportPlacement()
{
	// Set the whole slot at once: the SetPosition/SetDesiredSizeInViewport helpers reset the anchors to the top-left.
	UGameViewportSubsystem* Subsystem = UGameViewportSubsystem::Get();
	if (!Subsystem) { return; }
	const FVector2D Sz = GetBarSize();
	FGameViewportWidgetSlot ViewportSlot = Subsystem->GetWidgetSlot(this);
	ViewportSlot.Anchors = FAnchors(1.f, 1.f);
	ViewportSlot.Alignment = FVector2D(1.f, 1.f);
	ViewportSlot.Offsets = FMargin(-ScreenMargin.X, -ScreenMargin.Y, Sz.X, Sz.Y);
	Subsystem->SetWidgetSlot(this, ViewportSlot);
}

FVector2D UEdenAbilityBarWidget::GetBarSize() const
{
	const float Pad = 14.f;
	const float W = Pad * 2.f + ButtonSize * 6.f + BigButtonSize + Gap * 6.f;
	const float H = Pad + BigButtonSize + 6.f + 24.f + 8.f;
	return FVector2D(W, H);
}

TSharedRef<SWidget> UEdenAbilityBarWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("AbilityBarSize"));
		const FVector2D Sz = GetBarSize();
		Box->SetWidthOverride(Sz.X);
		Box->SetHeightOverride(Sz.Y);
		Box->SetVisibility(ESlateVisibility::Visible);
		WidgetTree->RootWidget = Box;
	}
	return Super::RebuildWidget();
}

void UEdenAbilityBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);
	if (UGameInstance* GI = GetGameInstance())
	{
		Bindings = GI->GetSubsystem<UEdenInputBindingsSubsystem>();
		if (Bindings.IsValid()) { PressedHandle = Bindings->OnActionPressed.AddUObject(this, &UEdenAbilityBarWidget::HandleActionPressed); }
	}
	UE_LOG(LogTemp, Log, TEXT("EdenAbilityBar: constructed, badges %s | %s | %s | %s | %s | %s | %s"),
		*CurrentBadge(EEdenBarAction::Menu), *CurrentBadge(EEdenBarAction::Vessel), *CurrentBadge(EEdenBarAction::Ward), *CurrentBadge(EEdenBarAction::Volley),
		*CurrentBadge(EEdenBarAction::Pierce), *CurrentBadge(EEdenBarAction::Dash), *CurrentBadge(EEdenBarAction::Bow));
}

void UEdenAbilityBarWidget::NativeDestruct()
{
	if (Bindings.IsValid() && PressedHandle.IsValid()) { Bindings->OnActionPressed.Remove(PressedHandle); }
	Super::NativeDestruct();
}

FString UEdenAbilityBarWidget::CurrentBadge(EEdenBarAction Action) const
{
	const FEdenBindingSet Set = Bindings.IsValid() ? Bindings->GetBindings() : FEdenBindingSet::Defaults();
	const EEdenInputDevice Dev = Bindings.IsValid() ? Bindings->GetLastDevice() : EEdenInputDevice::Gamepad;
	return BadgeFor(Set, Action, Dev);
}

void UEdenAbilityBarWidget::HandleActionPressed(EEdenBarAction Action)
{
	Flash[(int32)Action] = 0.22f;
}

void UEdenAbilityBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (float& F : Flash) { F = FMath::Max(0.f, F - InDeltaTime); }
}

int32 UEdenAbilityBarWidget::HitTest(const FVector2f& Local) const
{
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (FVector2f::Distance(Local, Slots[i].Center) <= Slots[i].Size * 0.5f + 2.f) { return i; }
	}
	return INDEX_NONE;
}

FReply UEdenAbilityBarWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const int32 Hit = HitTest(FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())));
		if (Hit != INDEX_NONE && Bindings.IsValid())
		{
			Bindings->TapAction(Slots[Hit].Action);
			return FReply::Handled();
		}
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UEdenAbilityBarWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Hovered = HitTest(FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())));
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

void UEdenAbilityBarWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Hovered = INDEX_NONE;
	Super::NativeOnMouseLeave(InMouseEvent);
}

namespace EdenBar
{
	static void Arc(TArray<FVector2f>& P, float Cx, float Cy, float R, float A0Deg, float A1Deg, int32 Steps)
	{
		for (int32 i = 0; i <= Steps; ++i)
		{
			const float A = FMath::DegreesToRadians(FMath::Lerp(A0Deg, A1Deg, (float)i / Steps));
			P.Add(FVector2f(Cx + R * FMath::Cos(A), Cy + R * FMath::Sin(A)));
		}
	}
	static void Arrow(TArray<TArray<FVector2f>>& L, FVector2f From, FVector2f To, float Head)
	{
		L.Add({ From, To });
		const FVector2f Dir = (To - From).GetSafeNormal();
		const FVector2f N(-Dir.Y, Dir.X);
		L.Add({ To - Dir * Head + N * Head * 0.6f, To, To - Dir * Head - N * Head * 0.6f });
	}
}

void UEdenAbilityBarWidget::PaintGlyph(EEdenBarAction Action, const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const FVector2f& C, float R, float Alpha) const
{
	using namespace EdenBar;

	// Determine active character & Deer class so attack buttons change dynamically
	bool bOwl = false;
	EEdenDeerClass DeerClass = EEdenDeerClass::Archer;
	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (const APawn* P = PC->GetPawn())
		{
			const AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(P);
			bOwl = P->IsA(AEdenOwlMageCharacter::StaticClass()) || (Hero && Hero->bCanUseMagic);
			if (!bOwl)
			{
				if (const UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
				{
					DeerClass = DC->GetActiveClass();
				}
			}
		}
	}

	TArray<TArray<FVector2f>> L;   // polylines in unit space (-1..1, y down)
	switch (Action)
	{
	case EEdenBarAction::Bow:
	{
		if (bOwl)
		{
			// Arcane flame / Firebolt glyph
			L.Add({ FVector2f(0.f, -0.85f), FVector2f(0.45f, -0.1f), FVector2f(0.32f, 0.55f), FVector2f(0.f, 0.8f), FVector2f(-0.32f, 0.55f), FVector2f(-0.45f, -0.1f), FVector2f(0.f, -0.85f) });
			L.Add({ FVector2f(0.f, -0.35f), FVector2f(0.18f, 0.25f), FVector2f(0.f, 0.5f), FVector2f(-0.18f, 0.25f), FVector2f(0.f, -0.35f) });
		}
		else if (DeerClass == EEdenDeerClass::Sword)
		{
			// Broadsword glyph (vertical blade + crossguard + pommel)
			L.Add({ FVector2f(0.f, -0.88f), FVector2f(0.14f, -0.6f), FVector2f(0.12f, 0.35f), FVector2f(-0.12f, 0.35f), FVector2f(-0.14f, -0.6f), FVector2f(0.f, -0.88f) });
			L.Add({ FVector2f(-0.5f, 0.35f), FVector2f(0.5f, 0.35f) });
			L.Add({ FVector2f(0.f, 0.35f), FVector2f(0.f, 0.82f) });
		}
		else if (DeerClass == EEdenDeerClass::Dagger)
		{
			// Crossed Dual Daggers glyph
			L.Add({ FVector2f(-0.72f, -0.72f), FVector2f(0.55f, 0.55f) });
			L.Add({ FVector2f(0.25f, 0.55f), FVector2f(0.55f, 0.25f) });
			L.Add({ FVector2f(0.72f, -0.72f), FVector2f(-0.55f, 0.55f) });
			L.Add({ FVector2f(-0.25f, 0.55f), FVector2f(-0.55f, 0.25f) });
		}
		else
		{
			TArray<FVector2f> Bow; Arc(Bow, -0.55f, 0.f, 1.05f, -55.f, 55.f, 14); L.Add(Bow);
			L.Add({ Bow[0], FVector2f(-0.25f, 0.f), Bow.Last() });            // drawn string
			Arrow(L, FVector2f(-0.25f, 0.f), FVector2f(0.9f, 0.f), 0.28f);
		}
		break;
	}
	case EEdenBarAction::Volley:
		if (bOwl)
		{
			// Charged Blast star/orb glyph
			TArray<FVector2f> Orb; Arc(Orb, 0.f, 0.f, 0.42f, 0.f, 360.f, 16); L.Add(Orb);
			L.Add({ FVector2f(0.f, -0.85f), FVector2f(0.f, 0.85f) });
			L.Add({ FVector2f(-0.85f, 0.f), FVector2f(0.85f, 0.f) });
		}
		else if (DeerClass != EEdenDeerClass::Archer)
		{
			// Crescent Arc Slash glyph
			TArray<FVector2f> Outer; Arc(Outer, -0.2f, 0.f, 0.85f, -65.f, 65.f, 14); L.Add(Outer);
			TArray<FVector2f> Inner; Arc(Inner, -0.4f, 0.f, 0.72f, -55.f, 55.f, 12); L.Add(Inner);
		}
		else
		{
			for (float Ang : { -62.f, -40.f, -18.f })
			{
				const float A = FMath::DegreesToRadians(Ang);
				const FVector2f O(-0.7f, 0.6f);
				Arrow(L, O, O + FVector2f(FMath::Cos(A), FMath::Sin(A)) * 1.45f, 0.24f);
			}
		}
		break;
	case EEdenBarAction::Pierce:
		if (bOwl)
		{
			// Gravity vortex swirl glyph
			TArray<FVector2f> Outer; Arc(Outer, 0.f, 0.f, 0.72f, 0.f, 270.f, 16); L.Add(Outer);
			TArray<FVector2f> Inner; Arc(Inner, 0.f, 0.f, 0.35f, 90.f, 360.f, 12); L.Add(Inner);
		}
		else if (DeerClass != EEdenDeerClass::Archer)
		{
			// Spatial Cleave diagonal cut line glyph
			L.Add({ FVector2f(-0.8f, 0.75f), FVector2f(0.8f, -0.75f) });
			L.Add({ FVector2f(-0.45f, -0.35f), FVector2f(-0.15f, -0.1f) });
			L.Add({ FVector2f(0.15f, 0.1f), FVector2f(0.45f, 0.35f) });
		}
		else
		{
			Arrow(L, FVector2f(-0.9f, 0.f), FVector2f(0.9f, 0.f), 0.3f);
			L.Add({ FVector2f(0.15f, -0.65f), FVector2f(0.15f, -0.18f) });
			L.Add({ FVector2f(0.15f, 0.18f), FVector2f(0.15f, 0.65f) });
		}
		break;
	case EEdenBarAction::Dash:
		L.Add({ FVector2f(-0.55f, -0.55f), FVector2f(-0.05f, 0.f), FVector2f(-0.55f, 0.55f) });
		L.Add({ FVector2f(0.1f, -0.55f), FVector2f(0.6f, 0.f), FVector2f(0.1f, 0.55f) });
		L.Add({ FVector2f(-0.95f, -0.25f), FVector2f(-0.72f, -0.25f) });
		L.Add({ FVector2f(-0.95f, 0.25f), FVector2f(-0.72f, 0.25f) });
		break;
	case EEdenBarAction::Ward:
		L.Add({ FVector2f(0.f, -0.8f), FVector2f(0.65f, -0.55f), FVector2f(0.58f, 0.12f), FVector2f(0.f, 0.82f), FVector2f(-0.58f, 0.12f), FVector2f(-0.65f, -0.55f), FVector2f(0.f, -0.8f) });
		L.Add({ FVector2f(0.f, -0.42f), FVector2f(0.f, 0.42f) });
		L.Add({ FVector2f(-0.3f, -0.05f), FVector2f(0.3f, -0.05f) });
		break;
	case EEdenBarAction::Vessel:
	{
		L.Add({ FVector2f(-0.3f, -0.82f), FVector2f(0.3f, -0.82f) });
		L.Add({ FVector2f(-0.17f, -0.82f), FVector2f(-0.17f, -0.38f) });
		L.Add({ FVector2f(0.17f, -0.82f), FVector2f(0.17f, -0.38f) });
		TArray<FVector2f> Body; Arc(Body, 0.f, 0.17f, 0.58f, -73.f, 253.f, 22); L.Add(Body);
		L.Add({ FVector2f(-0.48f, 0.3f), FVector2f(0.48f, 0.3f) });
		break;
	}
	case EEdenBarAction::Menu:
		for (float Y : { -0.42f, 0.f, 0.42f }) { L.Add({ FVector2f(-0.58f, Y), FVector2f(0.58f, Y) }); }
		break;
	default: break;
	}
	const float Scale = R * 0.52f;
	const bool bBig = Action == EEdenBarAction::Bow;
	for (const TArray<FVector2f>& Line : L)
	{
		TArray<FVector2f> P;
		for (const FVector2f& U : Line) { P.Add(C + U * Scale); }
		FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), P, ESlateDrawEffect::None, GoldGlow.CopyWithNewOpacity(0.22f * Alpha), true, bBig ? 7.f : 6.f);
		FSlateDrawElement::MakeLines(Out, Layer + 1, G.ToPaintGeometry(), P, ESlateDrawEffect::None, Gold.CopyWithNewOpacity(Alpha), true, bBig ? 2.8f : 2.3f);
	}
}

int32 UEdenAbilityBarWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	++PaintCount;
	const FEdenBindingSet Set = Bindings.IsValid() ? Bindings->GetBindings() : FEdenBindingSet::Defaults();
	const EEdenInputDevice Dev = Bindings.IsValid() ? Bindings->GetLastDevice() : EEdenInputDevice::Gamepad;
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	auto Box = [&](const FSlateBrush* Brush, const FVector2f& Center, const FVector2f& Size, const FLinearColor& Tint, int32 L)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, L, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Center - Size * 0.5f)), Brush, ESlateDrawEffect::None, Brush->TintColor.GetSpecifiedColor() * Tint); // MakeBox doesn't apply the brush tint itself
	};
	auto Text = [&](const FString& S, const FSlateFontInfo& Font, const FVector2f& Center, const FLinearColor& Color, int32 L)
	{
		const FVector2f Sz = FVector2f(Measure->Measure(S, Font));
		FSlateDrawElement::MakeText(OutDrawElements, L, AllottedGeometry.ToPaintGeometry(Sz, FSlateLayoutTransform(Center - Sz * 0.5f)), S, Font, ESlateDrawEffect::None, Color);
	};

	const int32 Base = Layer + 1;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const FSlotLayout& S = Slots[i];
		const int32 Ai = (int32)S.Action;
		const bool bBig = S.Action == EEdenBarAction::Bow;
		const float F = FMath::Clamp(Flash[Ai] / 0.22f, 0.f, 1.f);
		const bool bHover = (i == Hovered);
		// soft glow (3 rings, fading out)
		for (int32 k = 3; k >= 1; --k)
		{
			const float Grow = 5.f * k;
			Box(&GlowBrush, S.Center, FVector2f(S.Size + Grow, S.Size + Grow), FLinearColor(1.f, 1.f, 1.f, (0.05f + 0.10f * F) / k * (bBig ? 1.3f : 1.f)), Base);
		}
		Box(&DiscBrush, S.Center, FVector2f(S.Size, S.Size), FLinearColor::White, Base + 1);
		Box(&InnerRingBrush, S.Center, FVector2f(S.Size - 10.f, S.Size - 10.f), FLinearColor::White, Base + 2);
		if (bHover || F > 0.f) { Box(&HoverRingBrush, S.Center, FVector2f(S.Size - 2.f, S.Size - 2.f), FLinearColor(1.f, 1.f, 1.f, FMath::Max(bHover ? 0.8f : 0.f, F)), Base + 2); }

		// Query live cooldown seconds for this action button (Owl spells & Deer slashes)
		float CooldownSec = 0.0f;
		if (const APlayerController* PC = GetOwningPlayer())
		{
			if (const APawn* P = PC->GetPawn())
			{
				const AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(P);
				const bool bOwl = P->IsA(AEdenOwlMageCharacter::StaticClass()) || (Hero && Hero->bCanUseMagic);
				if (bOwl)
				{
					if (const UEnzzoMagicComponent* M = P->FindComponentByClass<UEnzzoMagicComponent>())
					{
						if (S.Action == EEdenBarAction::Bow)         { CooldownSec = M->GetActiveSpellCooldownRemaining(); }
						else if (S.Action == EEdenBarAction::Volley) { CooldownSec = M->GetSpellCooldownRemaining(EEnzzoMagicLabSpell::ChargedBlast); }
						else if (S.Action == EEdenBarAction::Pierce) { CooldownSec = M->GetSpellCooldownRemaining(EEnzzoMagicLabSpell::Wind); }
						else if (S.Action == EEdenBarAction::Ward)   { CooldownSec = M->GetSpellCooldownRemaining(EEnzzoMagicLabSpell::Explosion); }
					}
				}
				else if (const UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
				{
					if (S.Action == EEdenBarAction::Volley && DC->GetActiveClass() != EEdenDeerClass::Archer)
					{
						CooldownSec = DC->GetSlashCooldownRemaining(EEdenSlashAbility::ArcSlash);
					}
					else if (S.Action == EEdenBarAction::Pierce && DC->GetActiveClass() != EEdenDeerClass::Archer)
					{
						CooldownSec = DC->GetSlashCooldownRemaining(EEdenSlashAbility::SpatialCleave);
					}
					else if (S.Action == EEdenBarAction::Ward)
					{
						CooldownSec = DC->GetSlashCooldownRemaining(EEdenSlashAbility::DimensionalSlash);
					}
				}
			}
		}

		const bool bOnCooldown = CooldownSec > 0.05f;
		PaintGlyph(S.Action, AllottedGeometry, OutDrawElements, Base + 3, S.Center, S.Size * 0.5f, bOnCooldown ? 0.28f : (0.85f + 0.15f * F));

		if (bOnCooldown)
		{
			// Dark cooldown disc overlay + bold live countdown timer (e.g., "3.4s")
			Box(&DiscBrush, S.Center, FVector2f(S.Size - 6.f, S.Size - 6.f), FLinearColor(0.05f, 0.04f, 0.08f, 0.72f), Base + 5);
			FSlateFontInfo CdFont = FCoreStyle::GetDefaultFontStyle("Bold", bBig ? 16 : 13);
			CdFont.OutlineSettings.OutlineSize = 2;
			CdFont.OutlineSettings.OutlineColor = FLinearColor::Black;
			const FString CdStr = FString::Printf(TEXT("%.1fs"), CooldownSec);
			Text(CdStr, CdFont, S.Center, FLinearColor(1.0f, 0.86f, 0.35f, 1.0f), Base + 6);
		}

		// badge
		const FString Badge = FEdenBindingSet::BadgeText(Set.Get(S.Action, Dev));
		FSlateFontInfo BadgeFont = FCoreStyle::GetDefaultFontStyle("Bold", bBig ? 12 : 10);
		const FVector2f TextSz = FVector2f(Measure->Measure(Badge, BadgeFont));
		const float BH = bBig ? 26.f : 22.f;
		const float BW = FMath::Max(BH, TextSz.X + 12.f);
		const FVector2f BadgeCenter(S.Center.X, S.Center.Y + S.Size * 0.5f + BH * 0.5f - 6.f);
		Box(bBig ? &BigBadgeBrush : &BadgeBrush, BadgeCenter, FVector2f(BW, BH), FLinearColor::White, Base + 5);
		Text(Badge, BadgeFont, BadgeCenter, EdenBar::Cream, Base + 6);

		if (S.Action == EEdenBarAction::Vessel && !VesselCount.IsEmpty())
		{
			FSlateFontInfo CountFont = FCoreStyle::GetDefaultFontStyle("Bold", 9);
			CountFont.OutlineSettings.OutlineSize = 1;
			CountFont.OutlineSettings.OutlineColor = FLinearColor::Black;
			Text(VesselCount, CountFont, FVector2f(S.Center.X, S.Center.Y - S.Size * 0.5f - 2.f), EdenBar::Cream, Base + 6);
		}
	}
	return Base + 7;
}
