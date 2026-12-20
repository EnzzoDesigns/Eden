#include "UI/EdenClassMenuWidget.h"
#include "UI/EdenHUD.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Characters/EdenOwlMageCharacter.h"
#include "Weapons/EdenDeerCombatComponent.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

namespace EdenWardenStyle
{
	static const FLinearColor GoldBright(1.00f, 0.82f, 0.36f, 1.0f);
	static const FLinearColor GoldTrim(0.76f, 0.57f, 0.24f, 1.0f);
	static const FLinearColor Cream(0.98f, 0.94f, 0.84f, 1.0f);
	static const FLinearColor Muted(0.76f, 0.72f, 0.62f, 1.0f);
	static const FLinearColor ObsidianBg(0.032f, 0.036f, 0.055f, 0.96f);
	static const FLinearColor CardDark(0.055f, 0.060f, 0.090f, 0.95f);
	static const FLinearColor EmeraldFill(0.06f, 0.24f, 0.14f, 0.96f);
	static const FLinearColor OwlAccent(0.68f, 0.48f, 1.00f, 1.0f);
	static const FLinearColor DeerAccent(0.35f, 0.85f, 0.52f, 1.0f);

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

UButton* UEdenClassMenuWidget::MakeStyledButton(const FString& Label, int32 FontSize, const FLinearColor& Fill, const FLinearColor& Outline, UTextBlock*& OutText, FMargin Pad)
{
	using namespace EdenWardenStyle;
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style;
	Style.SetNormal(Rounded(Fill, Outline, 1.5f, 8.f));
	Style.SetHovered(Rounded(Fill + FLinearColor(0.09f, 0.08f, 0.06f, 0.f), GoldBright, 2.2f, 8.f));
	Style.SetPressed(Rounded(Fill + FLinearColor(0.14f, 0.11f, 0.06f, 0.f), GoldBright, 2.2f, 8.f));
	Style.SetNormalPadding(Pad);
	Style.SetPressedPadding(FMargin(Pad.Left, Pad.Top + 1.f, Pad.Right, FMath::Max(0.f, Pad.Bottom - 1.f)));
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

UTexture2D* UEdenClassMenuWidget::LoadMenuTexture(const FString& FileName)
{
	const FString FullPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("UI/Menu"), FileName);
	if (UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(FullPath))
	{
		LoadedArtTextures.Add(Tex);
		return Tex;
	}
	return nullptr;
}

UButton* UEdenClassMenuWidget::MakeActionCard(const FString& Title, const FString& Subtitle, bool bPrimary, const FString& ArtFile, UTextBlock*& OutTitle, UTextBlock*& OutSub)
{
	using namespace EdenWardenStyle;
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style;
	const FLinearColor BorderCol = bPrimary ? GoldBright : GoldTrim;
	const float BorderW = bPrimary ? 2.8f : 1.6f;
	Style.SetNormal(Rounded(CardDark, BorderCol, BorderW, 10.f));
	Style.SetHovered(Rounded(FLinearColor(0.16f, 0.12f, 0.07f, 0.98f), GoldBright, 3.0f, 10.f));
	Style.SetPressed(Rounded(FLinearColor(0.22f, 0.16f, 0.08f, 1.0f), GoldBright, 3.0f, 10.f));
	Style.SetNormalPadding(FMargin(2.f));
	Style.SetPressedPadding(FMargin(2.f));
	B->SetStyle(Style);

	USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	CardSize->SetHeightOverride(155.f);

	UOverlay* Ov = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	CardSize->AddChild(Ov);

	if (UTexture2D* ArtTex = LoadMenuTexture(ArtFile))
	{
		UImage* ArtImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		ArtImg->SetBrushFromTexture(ArtTex, false);
		if (UOverlaySlot* OS = Ov->AddChildToOverlay(ArtImg))
		{
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
		}
	}

	// Bottom gradient scrim for crisp gold text over card artwork
	UBorder* TextScrim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TextScrim->SetBrushColor(FLinearColor(0.02f, 0.025f, 0.045f, 0.72f));
	TextScrim->SetPadding(FMargin(8.f, 8.f));
	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* T1 = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T1->SetText(FText::FromString(Title));
	T1->SetFont(Font("Bold", 13));
	T1->SetColorAndOpacity(FSlateColor(bPrimary ? GoldBright : Cream));
	T1->SetJustification(ETextJustify::Center);
	T1->SetAutoWrapText(true);
	VB->AddChildToVerticalBox(T1);

	UTextBlock* T2 = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T2->SetText(FText::FromString(Subtitle));
	T2->SetFont(Font("Regular", 10));
	T2->SetColorAndOpacity(FSlateColor(Muted));
	T2->SetJustification(ETextJustify::Center);
	T2->SetAutoWrapText(true);
	VB->AddChildToVerticalBox(T2);

	TextScrim->AddChild(VB);
	if (UOverlaySlot* OS = Ov->AddChildToOverlay(TextScrim))
	{
		OS->SetHorizontalAlignment(HAlign_Fill);
		OS->SetVerticalAlignment(VAlign_Bottom);
	}

	B->AddChild(CardSize);
	OutTitle = T1;
	OutSub = T2;
	return B;
}

void UEdenClassMenuWidget::BuildTree()
{
	using namespace EdenWardenStyle;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WardenMenuRoot"));
	WidgetTree->RootWidget = Root;

	// Full-bleed illustrated Eden: Thread & Ash backdrop (Owl & Guardian flanks + autumn canopy header)
	if (UTexture2D* BgTex = LoadMenuTexture(TEXT("menu_bg_full.png")))
	{
		UImage* BgImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("FullArtBackdrop"));
		BgImg->SetBrushFromTexture(BgTex, false);
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(BgImg))
		{
			S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			S->SetOffsets(FMargin(0.f));
		}
	}

	// Subtle dark readability scrim over full art backdrop
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BackdropDim"));
	Dim->SetBrushColor(FLinearColor(0.015f, 0.018f, 0.032f, 0.42f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Dim))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
	}

	// Top-right || PAUSED pill badge
	UBorder* PausedBadge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PausedBadge"));
	PausedBadge->SetBrush(Rounded(FLinearColor(0.03f, 0.035f, 0.055f, 0.92f), GoldTrim, 1.5f, 6.f));
	PausedBadge->SetPadding(FMargin(16.f, 7.f));
	UTextBlock* PausedTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	PausedTxt->SetText(FText::FromString(TEXT("||  PAUSED")));
	PausedTxt->SetFont(Font("Bold", 13));
	PausedTxt->SetColorAndOpacity(FSlateColor(Cream));
	PausedBadge->AddChild(PausedTxt);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PausedBadge))
	{
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(1.f, 0.f));
		S->SetPosition(FVector2D(-24.f, 18.f));
		S->SetAutoSize(true);
	}

	// Centered main Warden container
	USizeBox* CenterBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CenterBox"));
	CenterBox->SetWidthOverride(1080.f);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(CenterBox))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
	}

	MainFrameBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MainFrame"));
	MainFrameBorder->SetBrush(Rounded(ObsidianBg, GoldTrim, 2.f, 14.f));
	MainFrameBorder->SetPadding(FMargin(26.f, 18.f));
	CenterBox->AddChild(MainFrameBorder);

	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainColumn"));
	MainFrameBorder->SetContent(VB);

	auto AddCenteredText = [&](const FString& Text, const char* Style, int32 Size, const FLinearColor& Col, FMargin Pad) -> UTextBlock*
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Text));
		T->SetFont(Font(Style, Size));
		T->SetColorAndOpacity(FSlateColor(Col));
		T->SetJustification(ETextJustify::Center);
		T->SetAutoWrapText(true);
		if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(T))
		{
			VS->SetPadding(Pad);
			VS->SetHorizontalAlignment(HAlign_Fill);
		}
		return T;
	};

	// Emblem Header
	AddCenteredText(TEXT("EDEN"), "Bold", 28, GoldBright, FMargin(0.f, 0.f, 0.f, 0.f));
	AddCenteredText(TEXT("THREAD & ASH"), "Bold", 11, GoldTrim, FMargin(0.f, 0.f, 0.f, 12.f));

	// Top Tab Bar: CHARACTER | INVENTORY | SKILLS & MAGIC | FAST TRAVEL | QUESTS | CONTROLS | SETTINGS
	UHorizontalBox* TabBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TopTabBar"));
	auto AddTab = [&](const FString& Name, bool bActive) -> UButton*
	{
		UTextBlock* L = nullptr;
		UButton* B = MakeStyledButton(Name, 11, bActive ? FLinearColor(0.18f, 0.13f, 0.05f, 0.98f) : CardDark, bActive ? GoldBright : GoldTrim, L, FMargin(8.f, 7.f));
		if (bActive && L) { L->SetColorAndOpacity(FSlateColor(GoldBright)); }
		if (UHorizontalBoxSlot* HS = TabBar->AddChildToHorizontalBox(B))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(4.f, 0.f));
		}
		return B;
	};
	AddTab(TEXT("CHARACTER"), true)->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleTabCharacter);
	AddTab(TEXT("INVENTORY"), false)->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleTabInventory);
	AddTab(TEXT("SKILLS & MAGIC"), false)->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleTabSkillsMagic);
	AddTab(TEXT("FAST TRAVEL"), false)->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleTabFastTravel);
	AddTab(TEXT("QUESTS"), false)->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleTabQuests);
	AddTab(TEXT("CONTROLS"), false)->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleTabControls);
	AddTab(TEXT("SETTINGS"), false)->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleTabSettings);

	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(TabBar))
	{
		VS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	// Section header: WARDEN CHARACTER & EXPEDITION STATUS
	AddCenteredText(TEXT("WARDEN CHARACTER & EXPEDITION STATUS"), "Bold", 11, GoldTrim, FMargin(0.f, 0.f, 0.f, 6.f));

	// Character Portrait Switcher + Live Expedition Status Row
	UHorizontalBox* HeroRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeroRow"));

	UTextBlock* PrevLbl = nullptr;
	UButton* PrevBtn = MakeStyledButton(TEXT("<"), 16, CardDark, GoldTrim, PrevLbl, FMargin(10.f, 18.f));
	PrevBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePrevNextHero);
	if (UHorizontalBoxSlot* HS = HeroRow->AddChildToHorizontalBox(PrevBtn)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f)); }

	HeroCardOwlBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	HeroCardOwlBorder->SetPadding(FMargin(3.f));
	OwlPortraitBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	{
		USizeBox* PSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		PSize->SetWidthOverride(130.f);
		PSize->SetHeightOverride(86.f);
		UOverlay* POv = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		PSize->AddChild(POv);
		if (UTexture2D* OwlTex = LoadMenuTexture(TEXT("portrait_owl.png")))
		{
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Img->SetBrushFromTexture(OwlTex, false);
			if (UOverlaySlot* OS = POv->AddChildToOverlay(Img)) { OS->SetHorizontalAlignment(HAlign_Fill); OS->SetVerticalAlignment(VAlign_Fill); }
		}
		OwlPortraitLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		OwlPortraitLabel->SetText(FText::FromString(TEXT("OWL MAGE")));
		OwlPortraitLabel->SetFont(Font("Bold", 10));
		OwlPortraitLabel->SetColorAndOpacity(FSlateColor(GoldBright));
		OwlPortraitLabel->SetJustification(ETextJustify::Center);
		if (UOverlaySlot* OS = POv->AddChildToOverlay(OwlPortraitLabel)) { OS->SetHorizontalAlignment(HAlign_Fill); OS->SetVerticalAlignment(VAlign_Bottom); }
		OwlPortraitBtn->AddChild(PSize);
	}
	OwlPortraitBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSelectOwl);
	HeroCardOwlBorder->AddChild(OwlPortraitBtn);
	if (UHorizontalBoxSlot* HS = HeroRow->AddChildToHorizontalBox(HeroCardOwlBorder)) { HS->SetPadding(FMargin(4.f, 0.f)); HS->SetVerticalAlignment(VAlign_Center); }

	HeroCardDeerBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	HeroCardDeerBorder->SetPadding(FMargin(3.f));
	DeerPortraitBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	{
		USizeBox* PSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		PSize->SetWidthOverride(130.f);
		PSize->SetHeightOverride(86.f);
		UOverlay* POv = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		PSize->AddChild(POv);
		if (UTexture2D* DeerTex = LoadMenuTexture(TEXT("portrait_deer.png")))
		{
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Img->SetBrushFromTexture(DeerTex, false);
			if (UOverlaySlot* OS = POv->AddChildToOverlay(Img)) { OS->SetHorizontalAlignment(HAlign_Fill); OS->SetVerticalAlignment(VAlign_Fill); }
		}
		DeerPortraitLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		DeerPortraitLabel->SetText(FText::FromString(TEXT("DEER WARDEN")));
		DeerPortraitLabel->SetFont(Font("Bold", 10));
		DeerPortraitLabel->SetColorAndOpacity(FSlateColor(GoldBright));
		DeerPortraitLabel->SetJustification(ETextJustify::Center);
		if (UOverlaySlot* OS = POv->AddChildToOverlay(DeerPortraitLabel)) { OS->SetHorizontalAlignment(HAlign_Fill); OS->SetVerticalAlignment(VAlign_Bottom); }
		DeerPortraitBtn->AddChild(PSize);
	}
	DeerPortraitBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSelectDeer);
	HeroCardDeerBorder->AddChild(DeerPortraitBtn);
	if (UHorizontalBoxSlot* HS = HeroRow->AddChildToHorizontalBox(HeroCardDeerBorder)) { HS->SetPadding(FMargin(4.f, 0.f)); HS->SetVerticalAlignment(VAlign_Center); }

	UTextBlock* NextLbl = nullptr;
	UButton* NextBtn = MakeStyledButton(TEXT(">"), 16, CardDark, GoldTrim, NextLbl, FMargin(10.f, 18.f));
	NextBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePrevNextHero);
	if (UHorizontalBoxSlot* HS = HeroRow->AddChildToHorizontalBox(NextBtn)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(6.f, 0.f, 14.f, 0.f)); }

	// Right-side live character stats block
	UVerticalBox* StatsCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	HeroTitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	HeroTitleText->SetFont(Font("Bold", 15));
	HeroTitleText->SetColorAndOpacity(FSlateColor(GoldBright));
	StatsCol->AddChildToVerticalBox(HeroTitleText);

	HeroStatsLine1 = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	HeroStatsLine1->SetFont(Font("Bold", 12));
	HeroStatsLine1->SetColorAndOpacity(FSlateColor(Cream));
	if (UVerticalBoxSlot* S = StatsCol->AddChildToVerticalBox(HeroStatsLine1)) { S->SetPadding(FMargin(0.f, 4.f, 0.f, 2.f)); }

	HeroStatsLine2 = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	HeroStatsLine2->SetFont(Font("Regular", 11));
	HeroStatsLine2->SetColorAndOpacity(FSlateColor(Muted));
	StatsCol->AddChildToVerticalBox(HeroStatsLine2);

	if (UHorizontalBoxSlot* HS = HeroRow->AddChildToHorizontalBox(StatsCol))
	{
		HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HS->SetVerticalAlignment(VAlign_Center);
	}
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(HeroRow))
	{
		VS->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	// Context-sensitive Loadout Row: DEER Classes & Elements (shown when Deer selected)
	DeerClassRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* AL = nullptr; UTextBlock* DL = nullptr; UTextBlock* SL = nullptr;
	ArcherBtn = MakeStyledButton(TEXT("ARCHER"), 11, CardDark, GoldTrim, AL, FMargin(8.f, 5.f));
	DaggerBtn = MakeStyledButton(TEXT("DAGGER FIGHTER"), 11, CardDark, GoldTrim, DL, FMargin(8.f, 5.f));
	SwordBtn  = MakeStyledButton(TEXT("SWORD FIGHTER"), 11, CardDark, GoldTrim, SL, FMargin(8.f, 5.f));
	ArcherLabel = AL; DaggerLabel = DL; SwordLabel = SL;
	ArcherBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePickArcher);
	DaggerBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePickDagger);
	SwordBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandlePickSword);
	for (UButton* B : { ArcherBtn.Get(), DaggerBtn.Get(), SwordBtn.Get() })
	{
		if (UHorizontalBoxSlot* HS = DeerClassRow->AddChildToHorizontalBox(B))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(4.f, 0.f));
		}
	}
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(DeerClassRow)) { VS->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f)); VS->SetHorizontalAlignment(HAlign_Fill); }

	DeerElementRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	const TCHAR* ENames[6] = { TEXT("PHYSICAL"), TEXT("FIRE"), TEXT("ICE"), TEXT("LIGHTNING"), TEXT("LIGHT"), TEXT("EARTH") };
	for (int32 i = 0; i < 6; ++i)
	{
		UTextBlock* L = nullptr;
		UButton* B = MakeStyledButton(ENames[i], 10, CardDark, GoldTrim, L, FMargin(6.f, 4.f));
		ElemButtons.Add(B); ElemLabels.Add(L);
		if (UHorizontalBoxSlot* HS = DeerElementRow->AddChildToHorizontalBox(B))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(3.f, 0.f));
		}
	}
	ElemButtons[0]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElem0);
	ElemButtons[1]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElem1);
	ElemButtons[2]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElem2);
	ElemButtons[3]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElem3);
	ElemButtons[4]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElem4);
	ElemButtons[5]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleElem5);
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(DeerElementRow)) { VS->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f)); VS->SetHorizontalAlignment(HAlign_Fill); }

	// Context-sensitive Loadout Row: OWL 7 Spells (shown when Owl selected)
	OwlSpellRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	const TCHAR* SNames[7] = { TEXT("FIREBOLT"), TEXT("GRAVITY"), TEXT("BLAST"), TEXT("SINGULARITY"), TEXT("WIND"), TEXT("FROST"), TEXT("EXPLOSION") };
	for (int32 i = 0; i < 7; ++i)
	{
		UTextBlock* L = nullptr;
		UButton* B = MakeStyledButton(SNames[i], 10, CardDark, OwlAccent, L, FMargin(5.f, 5.f));
		OwlSpellButtons.Add(B); OwlSpellLabels.Add(L);
		if (UHorizontalBoxSlot* HS = OwlSpellRow->AddChildToHorizontalBox(B))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(3.f, 0.f));
		}
	}
	OwlSpellButtons[0]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSpell0);
	OwlSpellButtons[1]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSpell1);
	OwlSpellButtons[2]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSpell2);
	OwlSpellButtons[3]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSpell3);
	OwlSpellButtons[4]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSpell4);
	OwlSpellButtons[5]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSpell5);
	OwlSpellButtons[6]->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleSpell6);
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(OwlSpellRow)) { VS->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f)); VS->SetHorizontalAlignment(HAlign_Fill); }

	// 4 Large Action Cards: RESUME ADVENTURE | CAMPFIRE | RETURN TO SANCTUARY | GAME SESSION
	UHorizontalBox* CardsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionCardsRow"));
	UTextBlock* T1 = nullptr; UTextBlock* S1 = nullptr;
	UTextBlock* T2 = nullptr; UTextBlock* S2 = nullptr;
	UTextBlock* T3 = nullptr; UTextBlock* S3 = nullptr;
	UTextBlock* T4 = nullptr; UTextBlock* S4 = nullptr;

	ResumeCardBtn = MakeActionCard(TEXT("RESUME\nADVENTURE"), TEXT("Return to Eden"), true, TEXT("card_resume.png"), T1, S1);
	ResumeCardTitle = T1; ResumeCardSub = S1;
	UButton* CampBtn = MakeActionCard(TEXT("CAMPFIRE"), TEXT("REST & RESUPPLY"), false, TEXT("card_campfire.png"), T2, S2);
	UButton* SancBtn = MakeActionCard(TEXT("RETURN TO\nLIVING CANOPY"), TEXT("SANCTUARY"), false, TEXT("card_sanctuary.png"), T3, S3);
	UButton* SessBtn = MakeActionCard(TEXT("GAME SESSION"), TEXT("CONTROLS & OPTIONS"), false, TEXT("card_session.png"), T4, S4);

	ResumeCardBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleResumeAdventure);
	CampBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleCampfireRest);
	SancBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleReturnSanctuary);
	SessBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleGameSession);

	for (UButton* Card : { ResumeCardBtn.Get(), CampBtn, SancBtn, SessBtn })
	{
		if (UHorizontalBoxSlot* HS = CardsRow->AddChildToHorizontalBox(Card))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(5.f, 0.f));
		}
	}
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(CardsRow))
	{
		VS->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	// Reclaimed Haven — Hub Restoration (3 Emerald Buttons)
	AddCenteredText(TEXT("RECLAIMED HAVEN  —  HUB RESTORATION (40 Gold Each)"), "Bold", 11, GoldTrim, FMargin(0.f, 0.f, 0.f, 6.f));
	UHorizontalBox* HubRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HubRow"));
	UTextBlock* H1 = nullptr; UTextBlock* H2 = nullptr; UTextBlock* H3 = nullptr;
	UButton* ForgeBtn = MakeStyledButton(TEXT("Restore Forge (+12 ATK)"), 11, EmeraldFill, GoldTrim, H1, FMargin(10.f, 8.f));
	UButton* ConsBtn  = MakeStyledButton(TEXT("Restore Conservatory (8 Vessel)"), 11, EmeraldFill, GoldTrim, H2, FMargin(10.f, 8.f));
	UButton* LibBtn   = MakeStyledButton(TEXT("Restore Library (+15 ATK)"), 11, EmeraldFill, GoldTrim, H3, FMargin(10.f, 8.f));
	ForgeBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleRestoreForge);
	ConsBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleRestoreConservatory);
	LibBtn->OnClicked.AddDynamic(this, &UEdenClassMenuWidget::HandleRestoreLibrary);
	for (UButton* HB : { ForgeBtn, ConsBtn, LibBtn })
	{
		if (UHorizontalBoxSlot* HS = HubRow->AddChildToHorizontalBox(HB))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(5.f, 0.f));
		}
	}
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(HubRow))
	{
		VS->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	// Status bar
	UBorder* StatusBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	StatusBox->SetBrush(Rounded(FLinearColor(0.03f, 0.03f, 0.045f, 0.92f), GoldTrim, 1.f, 6.f));
	StatusBox->SetPadding(FMargin(12.f, 6.f));
	StatusBannerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	StatusBannerText->SetText(FText::FromString(TEXT("Ready — Choose any tab above. Press [M] or [Esc] to resume.")));
	StatusBannerText->SetFont(Font("Regular", 11));
	StatusBannerText->SetColorAndOpacity(FSlateColor(Cream));
	StatusBox->AddChild(StatusBannerText);
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(StatusBox))
	{
		VS->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		VS->SetHorizontalAlignment(HAlign_Fill);
	}

	// Footer controls legend
	FooterHintsText = AddCenteredText(
		TEXT("[Start / M] Menu   |   [LT / RMB] Aim   |   [RT / LMB] Shoot   |   [L3 / Shift] Sprint   |   [D-Pad] Weapons"),
		"Regular", 10, Muted, FMargin(0.f, 2.f, 0.f, 0.f));
}

void UEdenClassMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);
	Refresh();
}

bool UEdenClassMenuWidget::IsOwlActive() const
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (APawn* P = PC->GetPawn())
		{
			return P->IsA(AEdenOwlMageCharacter::StaticClass());
		}
	}
	return false;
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

UEnzzoMagicComponent* UEdenClassMenuWidget::ResolveOwlMagic() const
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (APawn* P = PC->GetPawn())
		{
			return P->FindComponentByClass<UEnzzoMagicComponent>();
		}
	}
	return nullptr;
}

void UEdenClassMenuWidget::StyleToggleButton(UButton* Btn, UTextBlock* Txt, bool bSelected, const FLinearColor& Accent) const
{
	using namespace EdenWardenStyle;
	if (!Btn || !Txt) { return; }
	FButtonStyle Style = Btn->GetStyle();
	Style.SetNormal(bSelected
		? Rounded(FLinearColor(0.20f, 0.14f, 0.06f, 0.98f), Accent, 2.2f, 8.f)
		: Rounded(CardDark, GoldTrim, 1.2f, 8.f));
	Btn->SetStyle(Style);
	Txt->SetColorAndOpacity(FSlateColor(bSelected ? GoldBright : Cream));
}

void UEdenClassMenuWidget::SetStatusMessage(const FString& Msg)
{
	if (StatusBannerText)
	{
		StatusBannerText->SetText(FText::FromString(Msg));
	}
}

void UEdenClassMenuWidget::Refresh()
{
	using namespace EdenWardenStyle;
	const bool bOwl = IsOwlActive();
	const FLinearColor ActiveAccent = bOwl ? OwlAccent : DeerAccent;

	// Dynamic translucent frame & portrait highlight depending on selected character
	if (MainFrameBorder)
	{
		const FLinearColor FrameBg = bOwl
			? FLinearColor(0.036f, 0.025f, 0.070f, 0.82f)
			: FLinearColor(0.022f, 0.038f, 0.034f, 0.82f);
		MainFrameBorder->SetBrush(Rounded(FrameBg, bOwl ? OwlAccent : GoldTrim, 2.2f, 14.f));
	}
	if (HeroCardOwlBorder)
	{
		HeroCardOwlBorder->SetBrush(Rounded(FLinearColor::Transparent, bOwl ? GoldBright : FLinearColor(0.25f, 0.25f, 0.30f, 0.4f), bOwl ? 3.f : 1.f, 10.f));
	}
	if (HeroCardDeerBorder)
	{
		HeroCardDeerBorder->SetBrush(Rounded(FLinearColor::Transparent, !bOwl ? GoldBright : FLinearColor(0.25f, 0.25f, 0.30f, 0.4f), !bOwl ? 3.f : 1.f, 10.f));
	}

	AEdenPlayerCharacter* Hero = nullptr;
	if (APlayerController* PC = GetOwningPlayer())
	{
		Hero = Cast<AEdenPlayerCharacter>(PC->GetPawn());
	}
	const int32 CurHP = Hero ? FMath::RoundToInt(Hero->CurrentHealth) : 100;
	const int32 MaxHP = Hero ? FMath::RoundToInt(Hero->MaxHealth) : 100;
	const int32 CurST = Hero ? FMath::RoundToInt(Hero->CurrentStamina) : 100;
	const int32 MaxST = Hero ? FMath::RoundToInt(Hero->MaxStamina) : 100;

	if (DeerClassRow)   { DeerClassRow->SetVisibility(bOwl ? ESlateVisibility::Collapsed : ESlateVisibility::Visible); }
	if (DeerElementRow) { DeerElementRow->SetVisibility(bOwl ? ESlateVisibility::Collapsed : ESlateVisibility::Visible); }
	if (OwlSpellRow)    { OwlSpellRow->SetVisibility(bOwl ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); }

	if (bOwl)
	{
		UEnzzoMagicComponent* Magic = ResolveOwlMagic();
		const EEnzzoMagicLabSpell CurSpell = Magic ? Magic->GetSelectedLabSpell() : EEnzzoMagicLabSpell::Firebolt;

		if (HeroTitleText) { HeroTitleText->SetText(FText::FromString(TEXT("Owl Warden — Arcane Grimoire Weaver"))); }
		if (HeroStatsLine1)
		{
			HeroStatsLine1->SetText(FText::FromString(FString::Printf(
				TEXT("MAG 32   |   ST %d/%d   |   HP %d/%d   |   Stance: Grimoire Active"), CurST, MaxST, CurHP, MaxHP)));
		}
		if (HeroStatsLine2)
		{
			HeroStatsLine2->SetText(FText::FromString(TEXT("Rune Combos: Sunder (Explosion)  •  Hollow (Singularity)  •  Hourglass (Time)")));
		}
		for (int32 i = 0; i < OwlSpellButtons.Num(); ++i)
		{
			StyleToggleButton(OwlSpellButtons[i], OwlSpellLabels[i], static_cast<int32>(CurSpell) == i, OwlAccent);
		}
		if (ResumeCardSub) { ResumeCardSub->SetText(FText::FromString(TEXT("Continue as Owl Mage"))); }
		if (FooterHintsText)
		{
			FooterHintsText->SetText(FText::FromString(TEXT("[M] Menu   |   [LMB] Cast Spell   |   [Hold E] Telekinesis   |   [Hold Q] Charged Blast   |   [G] Grimoire")));
		}
	}
	else
	{
		UEdenDeerCombatComponent* DC = ResolveDeerCombat();
		const FEdenWeaponMasteryState M = DC ? DC->GetMasteryState() : FEdenWeaponMasteryState{};
		const TCHAR* ClassTitle = M.ActiveClass == EEdenDeerClass::Archer ? TEXT("Thornwatch Archer")
			: (M.ActiveClass == EEdenDeerClass::Dagger ? TEXT("Shadowleaf Dagger Fighter") : TEXT("Ashblade Sword Fighter"));

		if (HeroTitleText) { HeroTitleText->SetText(FText::FromString(FString::Printf(TEXT("Deer Warden — %s"), ClassTitle))); }
		if (HeroStatsLine1)
		{
			HeroStatsLine1->SetText(FText::FromString(FString::Printf(
				TEXT("ATK %d   |   ST %d/%d   |   HP %d/%d   |   Slash Mastery Lv %d"),
				25 + (M.ActiveClass == EEdenDeerClass::Sword ? 15 : 0), CurST, MaxST, CurHP, MaxHP, M.SlashMasteryLevel)));
		}
		if (HeroStatsLine2)
		{
			HeroStatsLine2->SetText(FText::FromString(FString::Printf(
				TEXT("Slashes: Arc [%s]  •  Spatial Cleave [%s]  •  Dimensional Slash [%s]  (%d XP)"),
				M.IsSlashUnlocked(EEdenSlashAbility::ArcSlash) ? TEXT("Ready") : TEXT("Locked"),
				M.IsSlashUnlocked(EEdenSlashAbility::SpatialCleave) ? TEXT("Ready") : TEXT("Locked"),
				M.IsSlashUnlocked(EEdenSlashAbility::DimensionalSlash) ? TEXT("Ready") : TEXT("Locked"),
				M.SlashXP)));
		}
		if (ArcherLabel) { ArcherLabel->SetText(FText::FromString(FString::Printf(TEXT("ARCHER (Lv %d)"), M.ArcherLevel))); }
		if (DaggerLabel) { DaggerLabel->SetText(FText::FromString(FString::Printf(TEXT("DAGGER (Lv %d)"), M.DaggerLevel))); }
		if (SwordLabel)  { SwordLabel->SetText(FText::FromString(FString::Printf(TEXT("SWORD (Lv %d)"), M.SwordLevel))); }
		StyleToggleButton(ArcherBtn, ArcherLabel, M.ActiveClass == EEdenDeerClass::Archer, ActiveAccent);
		StyleToggleButton(DaggerBtn, DaggerLabel, M.ActiveClass == EEdenDeerClass::Dagger, ActiveAccent);
		StyleToggleButton(SwordBtn,  SwordLabel,  M.ActiveClass == EEdenDeerClass::Sword,  ActiveAccent);

		const TCHAR* ENames[6] = { TEXT("PHYSICAL"), TEXT("FIRE"), TEXT("ICE"), TEXT("LIGHTNING"), TEXT("LIGHT"), TEXT("EARTH") };
		for (int32 i = 0; i < ElemButtons.Num() && i < 6; ++i)
		{
			const EEdenWeaponElement E = static_cast<EEdenWeaponElement>(i);
			FString Label = ENames[i];
			if (i > 0 && M.ActiveClass == EEdenDeerClass::Archer)
			{
				const int32* Ammo = M.ElementalArrows.Find(E);
				Label += FString::Printf(TEXT(" (%d)"), Ammo ? *Ammo : 0);
			}
			if (ElemLabels[i]) { ElemLabels[i]->SetText(FText::FromString(Label)); }
			StyleToggleButton(ElemButtons[i], ElemLabels[i], M.ActiveElement == E, GoldBright);
		}
		if (ResumeCardSub) { ResumeCardSub->SetText(FText::FromString(TEXT("Continue as Deer Warden"))); }
		if (FooterHintsText)
		{
			FooterHintsText->SetText(FText::FromString(TEXT("[Start / M] Menu   |   [LT / RMB] Aim   |   [RT / LMB] Attack / Shoot   |   [Shift] Sprint   |   [Q / E] Skills")));
		}
	}
}

bool UEdenClassMenuWidget::ForwardToLegacyButton(const TArray<FString>& Keywords)
{
	UUserWidget* Legacy = LinkedLegacyMenu.Get();
	if (!Legacy || !Legacy->WidgetTree)
	{
		return false;
	}
	UButton* Matched = nullptr;
	Legacy->WidgetTree->ForEachWidget([&](UWidget* W)
	{
		if (Matched) { return; }
		UButton* Btn = Cast<UButton>(W);
		if (!Btn) { return; }
		const FString Name = Btn->GetName();
		for (const FString& K : Keywords)
		{
			if (Name.Contains(K, ESearchCase::IgnoreCase))
			{
				Matched = Btn;
				return;
			}
		}
		if (UTextBlock* ChildTxt = Cast<UTextBlock>(Btn->GetContent()))
		{
			const FString Txt = ChildTxt->GetText().ToString();
			for (const FString& K : Keywords)
			{
				if (Txt.Contains(K, ESearchCase::IgnoreCase))
				{
					Matched = Btn;
					return;
				}
			}
		}
	});
	if (Matched)
	{
		Matched->OnClicked.Broadcast();
		return true;
	}
	return false;
}

void UEdenClassMenuWidget::SwitchToLegacyTab(const TArray<FString>& TabKeywords)
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AEdenHUD* Hud = Cast<AEdenHUD>(PC->GetHUD()))
		{
			Hud->MarkUserChoseLegacyTab();
		}
	}
	if (ForwardToLegacyButton(TabKeywords))
	{
		Close();
	}
	else
	{
		SetStatusMessage(TEXT("Tab forwarded — open the RPG menu to view."));
	}
}

// ---- Tab Handlers ----
void UEdenClassMenuWidget::HandleTabCharacter()   { Refresh(); }
void UEdenClassMenuWidget::HandleTabInventory()   { SwitchToLegacyTab({ TEXT("Inventory"), TEXT("Bag") }); }
void UEdenClassMenuWidget::HandleTabSkillsMagic() { SwitchToLegacyTab({ TEXT("Skills"), TEXT("Magic") }); }
void UEdenClassMenuWidget::HandleTabFastTravel()  { SwitchToLegacyTab({ TEXT("Travel"), TEXT("Map") }); }
void UEdenClassMenuWidget::HandleTabQuests()      { SwitchToLegacyTab({ TEXT("Quest") }); }
void UEdenClassMenuWidget::HandleTabSettings()    { SwitchToLegacyTab({ TEXT("Settings") }); }
void UEdenClassMenuWidget::HandleTabControls()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AEdenHUD* Hud = Cast<AEdenHUD>(PC->GetHUD()))
		{
			Close();
			Hud->OpenControls();
		}
	}
}

// ---- Hero Switching ----
void UEdenClassMenuWidget::HandleSelectOwl()
{
	if (!IsOwlActive()) { HandlePrevNextHero(); }
}

void UEdenClassMenuWidget::HandleSelectDeer()
{
	if (IsOwlActive()) { HandlePrevNextHero(); }
}

void UEdenClassMenuWidget::HandlePrevNextHero()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AEdenHUD* Hud = Cast<AEdenHUD>(PC->GetHUD()))
		{
			Hud->EdenSwitchHero();
			SetStatusMessage(IsOwlActive() ? TEXT("Switched active Warden to Owl Mage.") : TEXT("Switched active Warden to Deer Weapon Master."));
			Refresh();
		}
	}
}

// ---- Deer Class / Element & Owl Spell ----
void UEdenClassMenuWidget::SelectDeerClass(EEdenDeerClass Class)
{
	if (UEdenDeerCombatComponent* DC = ResolveDeerCombat())
	{
		DC->SwitchCombatClass(Class);
		SetStatusMessage(TEXT("Updated Deer combat class."));
		Refresh();
	}
}

void UEdenClassMenuWidget::SelectDeerElement(EEdenWeaponElement Elem)
{
	if (UEdenDeerCombatComponent* DC = ResolveDeerCombat())
	{
		DC->SetActiveElement(Elem);
		SetStatusMessage(TEXT("Updated active weapon element channel."));
		Refresh();
	}
}

void UEdenClassMenuWidget::SelectOwlSpell(EEnzzoMagicLabSpell Spell)
{
	if (UEnzzoMagicComponent* Magic = ResolveOwlMagic())
	{
		Magic->SelectLabSpell(Spell);
		SetStatusMessage(TEXT("Updated active Grimoire spell."));
		Refresh();
	}
}

void UEdenClassMenuWidget::HandlePickArcher() { SelectDeerClass(EEdenDeerClass::Archer); }
void UEdenClassMenuWidget::HandlePickDagger() { SelectDeerClass(EEdenDeerClass::Dagger); }
void UEdenClassMenuWidget::HandlePickSword()  { SelectDeerClass(EEdenDeerClass::Sword); }
void UEdenClassMenuWidget::HandleElem0() { SelectDeerElement(EEdenWeaponElement::None); }
void UEdenClassMenuWidget::HandleElem1() { SelectDeerElement(EEdenWeaponElement::Fire); }
void UEdenClassMenuWidget::HandleElem2() { SelectDeerElement(EEdenWeaponElement::Ice); }
void UEdenClassMenuWidget::HandleElem3() { SelectDeerElement(EEdenWeaponElement::Lightning); }
void UEdenClassMenuWidget::HandleElem4() { SelectDeerElement(EEdenWeaponElement::Light); }
void UEdenClassMenuWidget::HandleElem5() { SelectDeerElement(EEdenWeaponElement::Earth); }
void UEdenClassMenuWidget::HandleSpell0() { SelectOwlSpell(EEnzzoMagicLabSpell::Firebolt); }
void UEdenClassMenuWidget::HandleSpell1() { SelectOwlSpell(EEnzzoMagicLabSpell::Gravity); }
void UEdenClassMenuWidget::HandleSpell2() { SelectOwlSpell(EEnzzoMagicLabSpell::ChargedBlast); }
void UEdenClassMenuWidget::HandleSpell3() { SelectOwlSpell(EEnzzoMagicLabSpell::Singularity); }
void UEdenClassMenuWidget::HandleSpell4() { SelectOwlSpell(EEnzzoMagicLabSpell::Wind); }
void UEdenClassMenuWidget::HandleSpell5() { SelectOwlSpell(EEnzzoMagicLabSpell::Frost); }
void UEdenClassMenuWidget::HandleSpell6() { SelectOwlSpell(EEnzzoMagicLabSpell::Explosion); }

// ---- 4 Action Cards & 3 Hub Restoration Buttons ----
void UEdenClassMenuWidget::HandleResumeAdventure()
{
	ForwardToLegacyButton({ TEXT("Resume") });
	Close();
}

void UEdenClassMenuWidget::HandleCampfireRest()
{
	ForwardToLegacyButton({ TEXT("Campfire"), TEXT("Rest") });
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(PC->GetPawn()))
		{
			Hero->CurrentHealth = Hero->MaxHealth;
			Hero->CurrentStamina = Hero->MaxStamina;
			if (Hero->DeerCombatComponent)
			{
				Hero->DeerCombatComponent->Mastery.ElementalArrows.Reset();
				Hero->DeerCombatComponent->Mastery.InitDefaults();
			}
		}
	}
	SetStatusMessage(TEXT("Rested at Campfire — HP, Stamina, and Elemental Arrows resupplied."));
	Refresh();
}

void UEdenClassMenuWidget::HandleReturnSanctuary()
{
	if (ForwardToLegacyButton({ TEXT("Sanctuary"), TEXT("Canopy"), TEXT("Return") }))
	{
		Close();
	}
	else
	{
		SetStatusMessage(TEXT("Returning to Living Canopy Sanctuary..."));
	}
}

void UEdenClassMenuWidget::HandleGameSession()
{
	if (!ForwardToLegacyButton({ TEXT("Session"), TEXT("Save"), TEXT("Quit") }))
	{
		HandleTabControls();
	}
}

void UEdenClassMenuWidget::HandleRestoreForge()
{
	SetStatusMessage(ForwardToLegacyButton({ TEXT("Forge") }) ? TEXT("Forge restoration requested.") : TEXT("Forge upgrade ready (requires 40 Gold)."));
}

void UEdenClassMenuWidget::HandleRestoreConservatory()
{
	SetStatusMessage(ForwardToLegacyButton({ TEXT("Conservatory") }) ? TEXT("Conservatory restoration requested.") : TEXT("Conservatory upgrade ready (requires 40 Gold)."));
}

void UEdenClassMenuWidget::HandleRestoreLibrary()
{
	SetStatusMessage(ForwardToLegacyButton({ TEXT("Library") }) ? TEXT("Library restoration requested.") : TEXT("Library upgrade ready (requires 40 Gold)."));
}

FReply UEdenClassMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::M || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		HandleResumeAdventure();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UEdenClassMenuWidget::Close()
{
	RemoveFromParent();
	OnClosed.Broadcast();
}
