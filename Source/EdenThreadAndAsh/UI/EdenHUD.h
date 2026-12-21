// Eden game HUD: owns the minimap component and creates the minimap, quest line and zone banner widgets.
// Hook-up: set the game mode's HUD Class to EdenHUD (tools/eden_ui_03_create_data_and_blueprints.py does this
// for BP_EdenGameMode, with a backup). No existing C++ file needs to change.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "GameFramework/HUD.h"
#include "EdenHUD.generated.h"

class UEdenMinimapComponent;
class UEdenLocationWidget;
class UEdenMinimapWidget;
class UEdenQuestLineWidget;
class UEdenZoneBannerWidget;
class UEdenAbilityBarWidget;
class UEdenControlsWidget;
class UEdenMagicHudWidget;
class UEdenClassMenuWidget;
class UUserWidget;
enum class EEdenBarAction : uint8;

UCLASS()
class EDENTHREADANDASH_API AEdenHUD : public AHUD
{
	GENERATED_BODY()

public:
	AEdenHUD();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Eden|HUD")
	TObjectPtr<UEdenMinimapComponent> Minimap;

	/** Widget classes. If the soft WBP class exists it is used, otherwise the native C++ class. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD")
	TSoftClassPtr<UEdenMinimapWidget> MinimapWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD")
	TSoftClassPtr<UEdenQuestLineWidget> QuestLineWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD")
	TSoftClassPtr<UEdenZoneBannerWidget> ZoneBannerWidgetClass;

	/** Region + place lines under the minimap. Empty = the native C++ widget (no WBP needed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD")
	TSoftClassPtr<UEdenLocationWidget> LocationWidgetClass;

	/** Placeholder quest shown until a quest system exists (spec: "The Living Canopy" / "Meet with the Forest Wardens"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD|Quest")
	FText DefaultQuestTitle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD|Quest")
	FText DefaultQuestObjective;

	/** DT_MapPOI row the default objective marker points at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD|Quest")
	FName DefaultQuestPOI = TEXT("ForestWardensHall");

	/** Bind +/- (and numpad +/-) for minimap zoom. Uses legacy key bindings next to Enhanced Input. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD")
	bool bBindZoomKeys = true;

	UFUNCTION(BlueprintCallable, Category = "Eden|HUD")
	void ShowZoneBanner(const FText& Title, const FText& Subtitle);

	/** Sets the quest line and, if the POI row exists, the objective marker. */
	UFUNCTION(BlueprintCallable, Category = "Eden|HUD")
	void ApplyQuest(const FText& Title, const FText& Objective, FName ObjectivePOI);

	UFUNCTION(BlueprintPure, Category = "Eden|HUD")
	UEdenZoneBannerWidget* GetZoneBanner() const { return ZoneBanner; }

	/** Round controller-style ability buttons (UEdenAbilityBarWidget) instead of WBP_RPGHud's rectangular skill row (collapsed at runtime). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eden|HUD|Abilities")
	bool bUseRoundAbilityBar = true;

	/** Opens the Controls (rebinding) page. Also reachable from the pause menu's CONTROLS tab. */
	UFUNCTION(BlueprintCallable, Category = "Eden|HUD|Abilities")
	void OpenControls();

	UFUNCTION(BlueprintCallable, Category = "Eden|HUD|Abilities")
	void CloseControls();

	/** Opens the Class & Mastery switcher page. Reachable from the pause menu's CLASS tab. */
	UFUNCTION(BlueprintCallable, Category = "Eden|HUD|Class")
	void OpenClassMenu();

	UFUNCTION(BlueprintCallable, Category = "Eden|HUD|Class")
	void CloseClassMenu();

	void MarkUserChoseLegacyTab() { bShowingLegacySubTab = true; }

	// Console / test commands (also usable from -EdenUICmds):
	//   EdenControls | EdenControlsClose | EdenInputDevice Gamepad|Keyboard|Auto | EdenRebind <Action> <Pad|Kb> <KeyName>
	//   EdenControlsCapture <Action> <Pad|Kb> | EdenBindingsReset | EdenBindingsDump
	UFUNCTION(Exec) void EdenControls();
	UFUNCTION(Exec) void EdenControlsClose();
	UFUNCTION(Exec) void EdenInputDevice(const FString& Device);
	UFUNCTION(Exec) void EdenRebind(const FString& Action, const FString& Device, const FString& KeyName);
	UFUNCTION(Exec) void EdenControlsCapture(const FString& Action, const FString& Device);
	UFUNCTION(Exec) void EdenBindingsReset();
	UFUNCTION(Exec) void EdenBindingsDump();
	UFUNCTION(Exec) void EdenBarDebug();
	UFUNCTION(Exec) void EdenMagicToggle();
	UFUNCTION(Exec) void EdenMagicSpell(int32 SpellIndex);
	UFUNCTION(Exec) void EdenMagicSpawnArena();
	UFUNCTION(Exec) void EdenMagicResetArena();
	UFUNCTION(Exec) void EdenSwitchHero();
	UFUNCTION(Exec) void EdenDeerClass(int32 ClassIndex);
	UFUNCTION(Exec) void EdenDeerElement(int32 ElementIndex);
	UFUNCTION(Exec) void EdenDeerSlash(int32 SlashLevel);
	UFUNCTION(Exec) void EdenDeerUnlockSlashes();
	UFUNCTION(Exec) void EdenOpenMenu();
	UFUNCTION(Exec) void EdenCloseMenu();
	UFUNCTION(Exec) void EdenMenuTab(int32 TabIndex);
	UFUNCTION(Exec) void EdenCastActiveSpell();
	UFUNCTION(Exec) void EdenDetonateExplosionNow();
	UFUNCTION(Exec) void EdenMeleeAttack();
	UFUNCTION(Exec) void EdenSpawnBuilding();
	UFUNCTION(Exec) void EdenSpawnCamp();
	UFUNCTION(Exec) void EdenSpawnCave();
	UFUNCTION(Exec) void EdenSpawnDungeon();
	UFUNCTION(Exec) void EdenSingularityLevel(int32 Level);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

private:
	void ZoomIn();
	void ZoomOut();
	void ToggleOrientation();
	void HandleDPadLeft();
	void HandleDPadRight();
	void HandleDPadDown();
	void HandleBarActionInput(EEdenBarAction Action);

	UPROPERTY(Transient) TObjectPtr<UEdenMinimapWidget> MinimapWidget;
	UPROPERTY(Transient) TObjectPtr<UEdenQuestLineWidget> QuestLineWidget;
	UPROPERTY(Transient) TObjectPtr<UEdenLocationWidget> LocationWidget;
	UPROPERTY(Transient) TObjectPtr<UEdenZoneBannerWidget> ZoneBanner;

	// Ability bar + Controls page
	void PollLegacyUI();
	void HandleControlsClosed();
	void HandleClassMenuClosed();
	UUserWidget* FindOpenMenu() const;
	UPROPERTY(Transient) TObjectPtr<UEdenAbilityBarWidget> AbilityBar;
	UPROPERTY(Transient) TObjectPtr<UEdenControlsWidget> ControlsWidget;
	UPROPERTY(Transient) TObjectPtr<UEdenMagicHudWidget> MagicHudWidget;
	UPROPERTY(Transient) TObjectPtr<UEdenClassMenuWidget> ClassMenuWidget;
	bool bWasLegacyMenuOpen = false;
	bool bShowingLegacySubTab = false;
	TWeakObjectPtr<APawn> SavedArcherPawn;
	TWeakObjectPtr<APawn> SavedOwlMagePawn;
	TSoftClassPtr<UUserWidget> LegacyHudClass;
	TSoftClassPtr<UUserWidget> LegacyMenuClass;
	TArray<TWeakObjectPtr<UUserWidget>> InjectedMenus;
	FTimerHandle LegacyPollHandle;
	FTSTicker::FDelegateHandle MenuTickerHandle;
	FDelegateHandle BarActionHandle;
	TWeakObjectPtr<UUserWidget> SuppressedLegacyMenu;
	bool bCursorBeforeControls = false;
	bool bLoggedLegacyHidden = false;
};
