#include "UI/EdenClassMenuWidget.h"
#include "UI/EdenHUD.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Characters/EdenOwlMageCharacter.h"
#include "Weapons/EdenDeerCombatComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"

namespace EdenClsStyle
{
	static const FLinearColor Gold(1.00f, 0.80f, 0.36f, 1.f);
	static const FLinearColor Cream(0.98f, 0.94f, 0.84f, 1.f);
	static const FLinearColor Muted(0.78f, 0.72f, 0.60f, 1.f);
	static FSlateBrush Rounded(const FLinearColor& Fill, const FLinearColor& Outline, float Width, float Radius)
	{
		return FSlateRoundedBoxBrush(Fill, Radius, Outline, Width);
	}
	static FSlateFontInfo Font(const char* Style, int32 Size) { return FCoreStyle::GetDefaultFontStyle(Style, Size); }
}

UEdenClassMenuWidget::UEdenClassMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UEdenClassMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UButton* UEdenClassMenuWidget::MakeButton(const FString& Label, int32 FontSize, TObjectPtr<UTextBlock>& OutText)
{
	using namespace EdenClsStyle;
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style;
	Style.SetNormal(Rounded(FLinearColor(0.07f, 0.055f, 0.045f, 0.95f), FLinearColor(0.55f, 0.41f, 0.20f, 1.f), 1.5f, 8.f));
	Style.SetHovered(Rounded(FLinearColor(0.16f, 0.12f, 0.07f, 0.98f), Gold, 2.f, 8.f));
	Style.SetPressed(Rounded(FLinearColor(0.24f, 0.17f, 0.08f, 1.f), Gold, 2.f, 8.f));
	Style.SetNormalPadding(FMargin(10.f, 6.f));
	Style.SetPressedPadding(FMargin(10.f, 7.f, 10.f, 5.f));
	B->SetStyle(Style);

	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Label));
	T->SetFont(Font("Bold", FontSize));
	T->SetColorAndOpacity(FSlateColor(Cream));
	T->SetJustification(ETextJustify::Center);
	B->AddChild(T);
	OutText = T;
	return B;
}

void UEdenClassMenuWidget::BuildTree()
{
	using namespace EdenClsStyle;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ClassMenuRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.62f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Dim))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
	}

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSize->SetWidthOverride(780.f);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PanelSize))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
	}

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrush(Rounded(FLinearColor(0.035f, 0.028f, 0.022f, 0.97f), FLinearColor(0.72f, 0.53f, 0.24f, 1.f), 2.f, 14.f));
	Panel->SetPadding(FMargin(28.f, 22.f));
	PanelSize->AddChild(Panel);

	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Rows"));
	Panel->SetContent(VB);

	auto AddText = [&](const FString& S, const char* Style, int32 Size, const FLinearColor& C, FMargin Pad) -> UTextBlock*
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S));
		T->SetFont(Font(Style, Size));
		T->SetColorAndOpacity(FSlateColor(C));
		T->SetJustification(ETextJustify::Center);
		T->SetAutoWrapText(true);
		if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(T))
		{
			VS->SetPadding(Pad);
			VS->SetHorizontalAlignment(HAlign_Fill);
		}
		return T;
	};

	AddText(TEXT("CLASS & MASTERY"), "Bold", 24, Gold, FMargin(0.f, 0.f, 0.f, 4.f));
	AddText(TEXT("Switch the Deer's combat class and elemental weapon channel, or swap to the Owl Mage."), "Regular", 12, Muted, FMargin(0.f, 0.f, 0.f, 14.f));

	// Hero party switcher
	HeroSwitchBtn = MakeButton(TEXT("SWITCH HERO"), 13, HeroSwitchLabel);
	HeroSwitchBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSwitchHero);
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(HeroSwitchBtn))
	{
		VS->SetPadding(FMargin(80.f, 0.f, 80.f, 14.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	// Deer combat classes
	AddText(TEXT("DEER COMBAT CLASS"), "Bold", 12, Muted, FMargin(0.f, 0.f, 0.f, 6.f));
	UHorizontalBox* ClassRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	ArcherBtn = MakeButton(TEXT("ARCHER"), 14, ArcherLabel);
	DaggerBtn = MakeButton(TEXT("DAGGER FIGHTER"), 14, DaggerLabel);
	SwordBtn  = MakeButton(TEXT("SWORD FIGHTER"), 14, SwordLabel);
	ArcherBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePickArcher);
	DaggerBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePickDagger);
	SwordBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePickSword);
	for (UButton* B : { ArcherBtn.Get(), DaggerBtn.Get(), SwordBtn.Get() })
	{
		if (UHorizontalBoxSlot* HS = ClassRow->AddChildToHorizontalBox(B))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(6.f, 0.f));
		}
	}
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(ClassRow))
	{
		VS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	// Weapon elements
	AddText(TEXT("WEAPON ELEMENT CHANNEL"), "Bold", 12, Muted, FMargin(0.f, 0.f, 0.f, 6.f));
	UHorizontalBox* ElemRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	const TCHAR* ElemNames[6] = { TEXT("NONE"), TEXT("FIRE"), TEXT("ICE"), TEXT("LIGHTNING"), TEXT("LIGHT"), TEXT("EARTH") };
	ElemButtons.Reset();
	ElemLabels.Reset();
	for (int32 i = 0; i < 6; ++i)
	{
		TObjectPtr<UTextBlock> L = nullptr;
		UButton* B = MakeButton(ElemNames[i], 11, L);
		ElemButtons.Add(B);
		ElemLabels.Add(L);
		if (UHorizontalBoxSlot* HS = ElemRow->AddChildToHorizontalBox(B))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(4.f, 0.f));
		}
	}
	ElemButtons[0]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElemNone);
	ElemButtons[1]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElemFire);
	ElemButtons[2]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElemIce);
	ElemButtons[3]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElemLightning);
	ElemButtons[4]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElemLight);
	ElemButtons[5]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElemEarth);

	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(ElemRow))
	{
		VS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	SlashStatusText = AddText(TEXT(" "), "Bold", 12, Cream, FMargin(0.f, 0.f, 0.f, 8.f));
	FeedbackText = AddText(TEXT(" "), "Bold", 12, Gold, FMargin(0.f, 0.f, 0.f, 12.f));

	TObjectPtr<UTextBlock> BackLbl = nullptr;
	BackBtn = MakeButton(TEXT("BACK"), 13, BackLbl);
	BackBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleBack);
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(BackBtn))
	{
		VS->SetHorizontalAlignment(HAlign_Center);
	}
}

void UEdenClassMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);
	Refresh();
}

UEdenDeerCombatComponent* UEdenClassMenuWidget::ResolveDeerCombat() const
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (APawn* P = PC->GetPawn())
		{
			return P->FindComponentByClass<UEdenDeerCombatComponent>();
		}
	}
	return nullptr;
}

void UEdenClassMenuWidget::StyleToggleButton(UButton* Btn, UTextBlock* Txt, bool bSelected) const
{
	using namespace EdenClsStyle;
	if (!Btn || !Txt) { return; }
	FButtonStyle Style = Btn->GetStyle();
	Style.SetNormal(bSelected
		? Rounded(FLinearColor(0.24f, 0.17f, 0.08f, 0.98f), Gold, 2.2f, 8.f)
		: Rounded(FLinearColor(0.07f, 0.055f, 0.045f, 0.95f), FLinearColor(0.55f, 0.41f, 0.20f, 1.f), 1.5f, 8.f));
	Btn->SetStyle(Style);
	Txt->SetColorAndOpacity(FSlateColor(bSelected ? Gold : Cream));
}

void UEdenClassMenuWidget::Refresh()
{
	APlayerController* PC = GetOwningPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const bool bIsOwl = Pawn && Pawn->IsA(AEdenOwlMageCharacter::StaticClass());

	if (HeroSwitchLabel)
	{
		HeroSwitchLabel->SetText(FText::FromString(bIsOwl
			? TEXT("ACTIVE HERO: OWL MAGE   (CLICK TO SWITCH TO DEER)")
			: TEXT("ACTIVE HERO: DEER WEAPON MASTER   (CLICK TO SWITCH TO OWL MAGE)")));
	}

	UEdenDeerCombatComponent* DC = ResolveDeerCombat();
	if (!DC)
	{
		return;
	}

	const FEdenWeaponMasteryState& M = DC->GetMasteryState();
	if (ArcherLabel) { ArcherLabel->SetText(FText::FromString(FString::Printf(TEXT("ARCHER (Lv %d)"), M.ArcherLevel))); }
	if (DaggerLabel) { DaggerLabel->SetText(FText::FromString(FString::Printf(TEXT("DAGGER (Lv %d)"), M.DaggerLevel))); }
	if (SwordLabel)  { SwordLabel->SetText(FText::FromString(FString::Printf(TEXT("SWORD (Lv %d)"), M.SwordLevel))); }

	StyleToggleButton(ArcherBtn, ArcherLabel, !bIsOwl && M.ActiveClass == EEdenDeerClass::Archer);
	StyleToggleButton(DaggerBtn, DaggerLabel, !bIsOwl && M.ActiveClass == EEdenDeerClass::Dagger);
	StyleToggleButton(SwordBtn,  SwordLabel,  !bIsOwl && M.ActiveClass == EEdenDeerClass::Sword);

	const TCHAR* ElemNames[6] = { TEXT("PHYSICAL"), TEXT("FIRE"), TEXT("ICE"), TEXT("LIGHTNING"), TEXT("LIGHT"), TEXT("EARTH") };
	for (int32 i = 0; i < ElemButtons.Num() && i < 6; ++i)
	{
		const EEdenWeaponElement E = static_cast<EEdenWeaponElement>(i);
		FString Text = ElemNames[i];
		if (i > 0 && M.ActiveClass == EEdenDeerClass::Archer)
		{
			const int32* Ammo = M.ElementalArrows.Find(E);
			Text += FString::Printf(TEXT(" (%d)"), Ammo ? *Ammo : 0);
		}
		if (ElemLabels.IsValidIndex(i) && ElemLabels[i])
		{
			ElemLabels[i]->SetText(FText::FromString(Text));
		}
		StyleToggleButton(ElemButtons[i], ElemLabels[i], !bIsOwl && M.ActiveElement == E);
	}

	if (SlashStatusText)
	{
		SlashStatusText->SetText(FText::FromString(FString::Printf(
			TEXT("SLASH MASTERY (Lv %d  •  %d XP):   Arc Slash [%s]   |   Spatial Cleave [%s]   |   Dimensional Slash [%s]"),
			M.SlashMasteryLevel,
			M.SlashXP,
			M.IsSlashUnlocked(EEdenSlashAbility::ArcSlash) ? TEXT("READY") : TEXT("LOCKED"),
			M.IsSlashUnlocked(EEdenSlashAbility::SpatialCleave) ? TEXT("READY") : TEXT("LOCKED"),
			M.IsSlashUnlocked(EEdenSlashAbility::DimensionalSlash) ? TEXT("READY") : TEXT("LOCKED"))));
	}
}

void UEdenClassMenuWidget::SelectClass(EEdenDeerClass Class)
{
	if (UEdenDeerCombatComponent* DC = ResolveDeerCombat())
	{
		DC->SwitchCombatClass(Class);
		if (FeedbackText)
		{
			const TCHAR* Name = Class == EEdenDeerClass::Archer ? TEXT("Archer") : (Class == EEdenDeerClass::Dagger ? TEXT("Dagger Fighter") : TEXT("Sword Fighter"));
			FeedbackText->SetText(FText::FromString(FString::Printf(TEXT("Switched Deer class to %s."), Name)));
		}
		Refresh();
	}
}

void UEdenClassMenuWidget::SelectElement(EEdenWeaponElement Element)
{
	if (UEdenDeerCombatComponent* DC = ResolveDeerCombat())
	{
		DC->SetActiveElement(Element);
		Refresh();
	}
}

void UEdenClassMenuWidget::HandleSwitchHero()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AEdenHUD* Hud = Cast<AEdenHUD>(PC->GetHUD()))
		{
			Hud->EdenSwitchHero();
			Refresh();
		}
	}
}

void UEdenClassMenuWidget::HandlePickArcher()    { SelectClass(EEdenDeerClass::Archer); }
void UEdenClassMenuWidget::HandlePickDagger()    { SelectClass(EEdenDeerClass::Dagger); }
void UEdenClassMenuWidget::HandlePickSword()     { SelectClass(EEdenDeerClass::Sword); }
void UEdenClassMenuWidget::HandleElemNone()      { SelectElement(EEdenWeaponElement::None); }
void UEdenClassMenuWidget::HandleElemFire()      { SelectElement(EEdenWeaponElement::Fire); }
void UEdenClassMenuWidget::HandleElemIce()       { SelectElement(EEdenWeaponElement::Ice); }
void UEdenClassMenuWidget::HandleElemLightning() { SelectElement(EEdenWeaponElement::Lightning); }
void UEdenClassMenuWidget::HandleElemLight()     { SelectElement(EEdenWeaponElement::Light); }
void UEdenClassMenuWidget::HandleElemEarth()     { SelectElement(EEdenWeaponElement::Earth); }
void UEdenClassMenuWidget::HandleBack()          { Close(); }

FReply UEdenClassMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		Close();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UEdenClassMenuWidget::Close()
{
	RemoveFromParent();
	OnClosed.Broadcast();
}
