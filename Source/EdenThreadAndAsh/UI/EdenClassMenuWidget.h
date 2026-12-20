// Pause-menu Class & Weapon Mastery switcher for the Deer (Archer / Dagger / Sword,
// 6 weapon elements, Slash Mastery display) and Hero Party switch (Deer <-> Owl).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapons/EdenWeaponTypes.h"
#include "EdenClassMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UEdenDeerCombatComponent;

DECLARE_MULTICAST_DELEGATE(FEdenClassMenuClosed);

UCLASS()
class EDENTHREADANDASH_API UEdenClassMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEdenClassMenuWidget(const FObjectInitializer& ObjectInitializer);

	void Refresh();
	void Close();
	UButton* GetFirstFocusTarget() const { return ArcherBtn; }

	FEdenClassMenuClosed OnClosed;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildTree();
	UButton* MakeButton(const FString& Label, int32 FontSize, TObjectPtr<UTextBlock>& OutText);
	UEdenDeerCombatComponent* ResolveDeerCombat() const;
	void StyleToggleButton(UButton* Btn, UTextBlock* Txt, bool bSelected) const;

	UFUNCTION() void HandleSwitchHero();
	UFUNCTION() void HandlePickArcher();
	UFUNCTION() void HandlePickDagger();
	UFUNCTION() void HandlePickSword();
	UFUNCTION() void HandleElemNone();
	UFUNCTION() void HandleElemFire();
	UFUNCTION() void HandleElemIce();
	UFUNCTION() void HandleElemLightning();
	UFUNCTION() void HandleElemLight();
	UFUNCTION() void HandleElemEarth();
	UFUNCTION() void HandleBack();

	void SelectClass(EEdenDeerClass Class);
	void SelectElement(EEdenWeaponElement Element);

	UPROPERTY(Transient) TObjectPtr<UButton> HeroSwitchBtn;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeroSwitchLabel;

	UPROPERTY(Transient) TObjectPtr<UButton> ArcherBtn;
	UPROPERTY(Transient) TObjectPtr<UButton> DaggerBtn;
	UPROPERTY(Transient) TObjectPtr<UButton> SwordBtn;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ArcherLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DaggerLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SwordLabel;

	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> ElemButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ElemLabels;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlashStatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;
	UPROPERTY(Transient) TObjectPtr<UButton> BackBtn;
};
