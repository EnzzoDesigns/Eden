// Styled Eden: Thread & Ash Pause / Character & Mastery Menu matching the Warden UI design.
// Dynamically re-themes and updates controls depending on the selected character (Deer vs Owl),
// while forwarding all existing tabs and hub actions to WBP_RPGMenu so zero functionality is lost.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapons/EdenWeaponTypes.h"
#include "Magic/EnzzoMagicRules.h"
#include "EdenClassMenuWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class UTexture2D;
class UTextBlock;
class UHorizontalBox;
class UWidgetSwitcher;
class UEdenDeerCombatComponent;
class UEnzzoMagicComponent;

DECLARE_MULTICAST_DELEGATE(FEdenClassMenuClosed);

UCLASS()
class EDENTHREADANDASH_API UEdenClassMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenClassMenuWidget(const FObjectInitializer& ObjectInitializer);

	void SetLinkedLegacyMenu(UUserWidget* InLegacyMenu) { LinkedLegacyMenu = InLegacyMenu; }
	void Refresh();
	void Close();
	void SelectTab(int32 TabIndex) { SetActiveTab(TabIndex); }
	UButton* GetFirstFocusTarget() const { return ResumeCardBtn; }

	FEdenClassMenuClosed OnClosed;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildTree();
	UButton* MakeStyledButton(const FString& Label, int32 FontSize, const FLinearColor& Fill, const FLinearColor& Outline, UTextBlock*& OutText, FMargin Pad = FMargin(10.f, 6.f));
	UButton* MakeActionCard(const FString& Title, const FString& Subtitle, bool bPrimary, const FString& ArtFile, UTextBlock*& OutTitle, UTextBlock*& OutSub);
	UTexture2D* LoadMenuTexture(const FString& FileName);
	void StyleToggleButton(UButton* Btn, UTextBlock* Txt, bool bSelected, const FLinearColor& Accent) const;
	bool ForwardToLegacyButton(const TArray<FString>& Keywords);
	void SwitchToLegacyTab(const TArray<FString>& TabKeywords);

	UEdenDeerCombatComponent* ResolveDeerCombat() const;
	UEnzzoMagicComponent* ResolveOwlMagic() const;
	bool IsOwlActive() const;
	void SetStatusMessage(const FString& Msg);

	// Top tabs
	UFUNCTION() void HandleTabCharacter();
	UFUNCTION() void HandleTabInventory();
	UFUNCTION() void HandleTabSkillsMagic();
	UFUNCTION() void HandleTabFastTravel();
	UFUNCTION() void HandleTabQuests();
	UFUNCTION() void HandleTabControls();
	UFUNCTION() void HandleTabSettings();

	// Hero switcher
	UFUNCTION() void HandleSelectOwl();
	UFUNCTION() void HandleSelectDeer();
	UFUNCTION() void HandlePrevNextHero();

	// Deer classes & elements
	UFUNCTION() void HandlePickArcher();
	UFUNCTION() void HandlePickDagger();
	UFUNCTION() void HandlePickSword();
	UFUNCTION() void HandleElem0();
	UFUNCTION() void HandleElem1();
	UFUNCTION() void HandleElem2();
	UFUNCTION() void HandleElem3();
	UFUNCTION() void HandleElem4();
	UFUNCTION() void HandleElem5();

	// Owl spell quick-select
	UFUNCTION() void HandleSpell0();
	UFUNCTION() void HandleSpell1();
	UFUNCTION() void HandleSpell2();
	UFUNCTION() void HandleSpell3();
	UFUNCTION() void HandleSpell4();
	UFUNCTION() void HandleSpell5();
	UFUNCTION() void HandleSpell6();

	// 4 Action cards & 3 Hub restoration buttons
	UFUNCTION() void HandleResumeAdventure();
	UFUNCTION() void HandleCampfireRest();
	UFUNCTION() void HandleReturnSanctuary();
	UFUNCTION() void HandleGameSession();
	UFUNCTION() void HandleRestoreForge();
	UFUNCTION() void HandleRestoreConservatory();
	UFUNCTION() void HandleRestoreLibrary();

	void SelectDeerClass(EEdenDeerClass Class);
	void SelectDeerElement(EEdenWeaponElement Elem);
	void SelectOwlSpell(EEnzzoMagicLabSpell Spell);
	void SetActiveTab(int32 TabIndex);

	UFUNCTION() void HandleFastTravelSanctuary();
	UFUNCTION() void HandleFastTravelRiverheart();
	UFUNCTION() void HandleFastTravelBayhold();
	UFUNCTION() void HandleOpenFullControls();

	TWeakObjectPtr<UUserWidget> LinkedLegacyMenu;
	int32 ActiveTabIndex = 0;

	// Dynamic theme containers
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> LoadedArtTextures;
	UPROPERTY(Transient) TObjectPtr<UBorder> MainFrameBorder;
	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> TabSwitcher;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> TabButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> TabLabels;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InventoryDetailText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SkillsDetailText;
	UPROPERTY(Transient) TObjectPtr<UBorder> HeroCardOwlBorder;
	UPROPERTY(Transient) TObjectPtr<UBorder> HeroCardDeerBorder;
	UPROPERTY(Transient) TObjectPtr<UButton> OwlPortraitBtn;
	UPROPERTY(Transient) TObjectPtr<UButton> DeerPortraitBtn;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OwlPortraitLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DeerPortraitLabel;

	// Dynamic character info
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeroTitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeroStatsLine1;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeroStatsLine2;

	// Context-sensitive loadout rows (Deer vs Owl)
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> DeerClassRow;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> DeerElementRow;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> OwlSpellRow;

	UPROPERTY(Transient) TObjectPtr<UButton> ArcherBtn;
	UPROPERTY(Transient) TObjectPtr<UButton> DaggerBtn;
	UPROPERTY(Transient) TObjectPtr<UButton> SwordBtn;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ArcherLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DaggerLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SwordLabel;

	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> ElemButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ElemLabels;

	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> OwlSpellButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> OwlSpellLabels;

	// 4 Action cards
	UPROPERTY(Transient) TObjectPtr<UButton> ResumeCardBtn;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResumeCardTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResumeCardSub;

	// Bottom status & dynamic control hints
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusBannerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FooterHintsText;
};
