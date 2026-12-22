#include "UI/EdenHUD.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Environment/EdenDestructibleStructure.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenWorldEncounterSite.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"

#include "Blueprint/UserWidget.h"
#include "Components/InputComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "UI/EdenLocationWidget.h"
#include "UI/EdenMinimapComponent.h"
#include "UI/EdenMinimapWidget.h"
#include "UI/EdenQuestLineSubsystem.h"
#include "UI/EdenQuestLineWidget.h"
#include "UI/EdenZoneBannerWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Input/EdenInputBindings.h"
#include "UI/EdenAbilityBarWidget.h"
#include "UI/EdenControlsWidget.h"
#include "UI/EdenMagicHudWidget.h"
#include "UI/EdenClassMenuWidget.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Magic/EnzzoMagicPropSubsystem.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Characters/EdenOwlMageCharacter.h"
#include "Weapons/EdenDeerCombatComponent.h"

namespace
{
	template <typename TWidget>
	TWidget* CreateEdenWidget(APlayerController* PC, const TSoftClassPtr<TWidget>& SoftClass, int32 ZOrder)
	{
		UClass* Class = SoftClass.IsNull() ? nullptr : SoftClass.LoadSynchronous();
		if (!Class) { Class = TWidget::StaticClass(); }
		TWidget* W = CreateWidget<TWidget>(PC, Class);
		if (W) { W->AddToViewport(ZOrder); }
		return W;
	}
}

AEdenHUD::AEdenHUD()
{
	Minimap = CreateDefaultSubobject<UEdenMinimapComponent>(TEXT("Minimap"));
	MinimapWidgetClass = TSoftClassPtr<UEdenMinimapWidget>(FSoftObjectPath(TEXT("/Game/UI/Minimap/WBP_Minimap.WBP_Minimap_C")));
	QuestLineWidgetClass = TSoftClassPtr<UEdenQuestLineWidget>(FSoftObjectPath(TEXT("/Game/UI/Minimap/WBP_QuestLine.WBP_QuestLine_C")));
	ZoneBannerWidgetClass = TSoftClassPtr<UEdenZoneBannerWidget>(FSoftObjectPath(TEXT("/Game/UI/Zones/WBP_ZoneBanner.WBP_ZoneBanner_C")));
	DefaultQuestTitle = NSLOCTEXT("Eden", "DefaultQuestTitle", "The Living Canopy");
	DefaultQuestObjective = NSLOCTEXT("Eden", "DefaultQuestObjective", "Meet with the Forest Wardens");
	LegacyHudClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(TEXT("/Game/UI/RPG/WBP_RPGHud.WBP_RPGHud_C")));
	LegacyMenuClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(TEXT("/Game/UI/RPG/WBP_RPGMenu.WBP_RPGMenu_C")));
}

void AEdenHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = PlayerOwner;
	if (!PC || !PC->IsLocalController()) { return; }

	// Placeholder quest until a quest system exists.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UEdenQuestLineSubsystem* Quest = GI->GetSubsystem<UEdenQuestLineSubsystem>())
		{
			if (!Quest->HasQuest() && !DefaultQuestTitle.IsEmpty())
			{
				ApplyQuest(DefaultQuestTitle, DefaultQuestObjective, DefaultQuestPOI);
			}
		}
	}

	MinimapWidget = CreateEdenWidget<UEdenMinimapWidget>(PC, MinimapWidgetClass, 10);
	if (MinimapWidget) { MinimapWidget->SetMinimapComponent(Minimap); }
	QuestLineWidget = CreateEdenWidget<UEdenQuestLineWidget>(PC, QuestLineWidgetClass, 10);
	LocationWidget = CreateEdenWidget<UEdenLocationWidget>(PC, LocationWidgetClass, 10);
	ZoneBanner = CreateEdenWidget<UEdenZoneBannerWidget>(PC, ZoneBannerWidgetClass, 20);
	MagicHudWidget = CreateWidget<UEdenMagicHudWidget>(PC, UEdenMagicHudWidget::StaticClass());
	if (MagicHudWidget) { MagicHudWidget->AddToViewport(12); }
	if (bUseRoundAbilityBar)
	{
		AbilityBar = CreateWidget<UEdenAbilityBarWidget>(PC, UEdenAbilityBarWidget::StaticClass());
		if (AbilityBar) { AbilityBar->AddToViewport(10); AbilityBar->ApplyViewportPlacement(); }
		LegacyHudClass.LoadSynchronous();
		LegacyMenuClass.LoadSynchronous();
		// Use CoreTicker (not WorldTimerManager) so menu detection keeps running while the game is paused!
		TWeakObjectPtr<AEdenHUD> WeakHud(this);
		MenuTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakHud](float) -> bool
		{
			if (AEdenHUD* Self = WeakHud.Get())
			{
				Self->PollLegacyUI();
				return true;
			}
			return false;
		}), 0.1f);
		UE_LOG(LogTemp, Log, TEXT("EdenHUD: round ability bar %s"), AbilityBar ? TEXT("created") : TEXT("FAILED"));
	}
	UE_LOG(LogTemp, Log, TEXT("EdenHUD: BeginPlay minimap=%s questline=%s location=%s banner=%s"),
		MinimapWidget ? *MinimapWidget->GetClass()->GetName() : TEXT("null"),
		QuestLineWidget ? *QuestLineWidget->GetClass()->GetName() : TEXT("null"),
		LocationWidget ? *LocationWidget->GetClass()->GetName() : TEXT("null"),
		ZoneBanner ? *ZoneBanner->GetClass()->GetName() : TEXT("null"));

	// Test aid: -EdenUIShots=3,6,12 takes screenshots (with UI) at those seconds after BeginPlay.
	FString ShotList;
	if (FParse::Value(FCommandLine::Get(), TEXT("EdenUIShots="), ShotList, false))
	{
		TArray<FString> Parts;
		ShotList.ParseIntoArray(Parts, TEXT(","), true);
		for (const FString& Part : Parts)
		{
			const float Seconds = FCString::Atof(*Part);
			if (Seconds <= 0.f) { continue; }
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [Seconds]()
			{
				const FString Name = FString::Printf(TEXT("EdenUI_%05.1fs"), Seconds);
				FScreenshotRequest::RequestScreenshot(Name, /*bShowUI*/ true, /*bAddFilenameSuffix*/ false);
				UE_LOG(LogTemp, Log, TEXT("EdenHUD: screenshot requested %s"), *Name);
			}), Seconds, false);
		}
	}

	// Test aid: -EdenUICmds="0.4;Fly|2;edenshot Name|3;BugItGo x y z pitch yaw 0|50;quit" runs console commands / named UI screenshots
	// at those seconds after BeginPlay (used by tools/eden_v1_3_run_after_handoff.sh). "edenshot <Name>" saves Saved/Screenshots/<platform>/<Name>.
	FString CmdList;
	if (FParse::Value(FCommandLine::Get(), TEXT("EdenUICmds="), CmdList, false))
	{
		TArray<FString> Entries;
		CmdList.ParseIntoArray(Entries, TEXT("|"), true);
		for (const FString& Entry : Entries)
		{
			FString TimeStr, Cmd;
			if (!Entry.Split(TEXT(";"), &TimeStr, &Cmd)) { continue; }
			const float Seconds = FCString::Atof(*TimeStr);
			// Real-time core ticker (not the world timer) so the plan keeps running while the game is paused by the menu.
			TWeakObjectPtr<AEdenHUD> WeakThis(this);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis, Cmd](float) -> bool
			{
				AEdenHUD* Self = WeakThis.Get();
				if (!Self) { return false; }
				if (Cmd.StartsWith(TEXT("edenshot ")))
				{
					const FString Name = Cmd.RightChop(9).TrimStartAndEnd();
					FScreenshotRequest::RequestScreenshot(Name, /*bShowUI*/ true, /*bAddFilenameSuffix*/ false);
					UE_LOG(LogTemp, Log, TEXT("EdenHUD: screenshot requested %s"), *Name);
				}
				else if (Self->PlayerOwner)
				{
					UE_LOG(LogTemp, Log, TEXT("EdenHUD: console command '%s'"), *Cmd);
					Self->PlayerOwner->ConsoleCommand(Cmd, /*bWriteToLog*/ true);
				}
				return false; // one shot
			}), FMath::Max(0.05f, Seconds));
		}
	}

	if (bBindZoomKeys)
	{
		EnableInput(PC);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::Equals, IE_Pressed, this, &AEdenHUD::ZoomIn);
			InputComponent->BindKey(EKeys::Add, IE_Pressed, this, &AEdenHUD::ZoomIn);
			InputComponent->BindKey(EKeys::Hyphen, IE_Pressed, this, &AEdenHUD::ZoomOut);
			InputComponent->BindKey(EKeys::Subtract, IE_Pressed, this, &AEdenHUD::ZoomOut);
			// Rotate-with-camera toggle for testing (spec: "a later option").
			InputComponent->BindKey(EKeys::Backslash, IE_Pressed, this, &AEdenHUD::ToggleOrientation);

			// D-Pad + 2/3/4 Weapon/Class/Element/Hero quick-switch bindings
			InputComponent->BindKey(EKeys::Gamepad_DPad_Left,  IE_Pressed, this, &AEdenHUD::HandleDPadLeft);
			InputComponent->BindKey(EKeys::Two,                IE_Pressed, this, &AEdenHUD::HandleDPadLeft);
			InputComponent->BindKey(EKeys::Gamepad_DPad_Right, IE_Pressed, this, &AEdenHUD::HandleDPadRight);
			InputComponent->BindKey(EKeys::Three,              IE_Pressed, this, &AEdenHUD::HandleDPadRight);
			InputComponent->BindKey(EKeys::Gamepad_DPad_Down,  IE_Pressed, this, &AEdenHUD::HandleDPadDown);
			InputComponent->BindKey(EKeys::Four,               IE_Pressed, this, &AEdenHUD::HandleDPadDown);
		}
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UEdenInputBindingsSubsystem* BindSub = GI->GetSubsystem<UEdenInputBindingsSubsystem>())
		{
			BarActionHandle = BindSub->OnActionPressed.AddUObject(this, &AEdenHUD::HandleBarActionInput);
		}
	}
}

void AEdenHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MinimapWidget) { MinimapWidget->RemoveFromParent(); }
	if (QuestLineWidget) { QuestLineWidget->RemoveFromParent(); }
	if (LocationWidget) { LocationWidget->RemoveFromParent(); }
	if (ZoneBanner) { ZoneBanner->RemoveFromParent(); }
	if (MenuTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(MenuTickerHandle);
		MenuTickerHandle.Reset();
	}
	if (BarActionHandle.IsValid())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UEdenInputBindingsSubsystem* BindSub = GI->GetSubsystem<UEdenInputBindingsSubsystem>())
			{
				BindSub->OnActionPressed.Remove(BarActionHandle);
			}
		}
		BarActionHandle.Reset();
	}
	GetWorldTimerManager().ClearTimer(LegacyPollHandle);
	if (AbilityBar) { AbilityBar->RemoveFromParent(); }
	if (ControlsWidget) { ControlsWidget->OnClosed.RemoveAll(this); ControlsWidget->RemoveFromParent(); }
	Super::EndPlay(EndPlayReason);
}

void AEdenHUD::ZoomIn() { if (Minimap) { Minimap->ZoomIn(); } }
void AEdenHUD::ZoomOut() { if (Minimap) { Minimap->ZoomOut(); } }
void AEdenHUD::ToggleOrientation() { if (Minimap) { Minimap->ToggleOrientation(); } }

void AEdenHUD::ShowZoneBanner(const FText& Title, const FText& Subtitle)
{
	// Skip while a cutscene is playing.
	if (PlayerOwner && PlayerOwner->bCinematicMode) { UE_LOG(LogTemp, Log, TEXT("EdenHUD: banner skipped (cinematic)")); return; }
	UE_LOG(LogTemp, Log, TEXT("EdenHUD: ShowZoneBanner '%s' / '%s' (widget %s)"), *Title.ToString(), *Subtitle.ToString(), ZoneBanner ? TEXT("ok") : TEXT("null"));
	if (ZoneBanner) { ZoneBanner->ShowBanner(Title, Subtitle); }
}

void AEdenHUD::ApplyQuest(const FText& Title, const FText& Objective, FName ObjectivePOI)
{
	UGameInstance* GI = GetGameInstance();
	UEdenQuestLineSubsystem* Quest = GI ? GI->GetSubsystem<UEdenQuestLineSubsystem>() : nullptr;
	if (!Quest) { return; }
	Quest->SetQuest(Title, Objective);

	FVector Loc;
	if (!ObjectivePOI.IsNone() && Minimap)
	{
		// POIs are loaded in the component's BeginPlay, which runs before the owning actor's BeginPlay body continues.
		if (Minimap->FindPOILocation(ObjectivePOI, Loc))
		{
			UE_LOG(LogTemp, Log, TEXT("EdenHUD: quest '%s' objective POI %s at %s"), *Title.ToString(), *ObjectivePOI.ToString(), *Loc.ToString());
			Quest->SetObjectiveLocation(Loc);
			return;
		}
		UE_LOG(LogTemp, Warning, TEXT("EdenHUD: quest POI %s not found in DT_MapPOI"), *ObjectivePOI.ToString());
	}
	Quest->ClearObjectiveLocation();
}

// ---------------------------------------------------------------- round ability bar + Controls page

void AEdenHUD::PollLegacyUI()
{
	UClass* HudClass = LegacyHudClass.Get();
	if (HudClass)
	{
		TArray<UUserWidget*> Found;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Found, HudClass, false);
		for (UUserWidget* W : Found)
		{
			if (!W) { continue; }
			// The old rectangular row (BOW / VOLLEY / PIERCE / DASH / WARD / VESSEL / MENU). Collapsed, not deleted: bUseRoundAbilityBar=false brings it back.
			if (UWidget* Row = W->GetWidgetFromName(TEXT("SkillBarBorder")))
			{
				if (Row->GetVisibility() != ESlateVisibility::Collapsed)
				{
					Row->SetVisibility(ESlateVisibility::Collapsed);
					if (!bLoggedLegacyHidden) { UE_LOG(LogTemp, Log, TEXT("EdenHUD: legacy skill row collapsed (%s)"), *W->GetName()); bLoggedLegacyHidden = true; }
				}
			}
			if (AbilityBar)
			{
				if (UTextBlock* Pot = Cast<UTextBlock>(W->GetWidgetFromName(TEXT("Txt_PotionBtn"))))
				{
					const FString S = Pot->GetText().ToString();
					int32 Open = INDEX_NONE, Close = INDEX_NONE;
					S.FindLastChar(TEXT('('), Open);
					S.FindLastChar(TEXT(')'), Close);
					AbilityBar->SetVesselCount(Open != INDEX_NONE && Close > Open ? S.Mid(Open + 1, Close - Open - 1).TrimStartAndEnd() : FString());
				}
			}
		}
	}

	// Add a CONTROLS tab to the pause menu (runtime only; the WBP asset is not changed).
	UClass* MenuClass = LegacyMenuClass.Get();
	if (!MenuClass) { return; }
	InjectedMenus.RemoveAll([](const TWeakObjectPtr<UUserWidget>& Ptr) { return !Ptr.IsValid(); });
	TArray<UUserWidget*> Menus;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Menus, MenuClass, false);
	for (UUserWidget* Menu : Menus)
	{
		if (!Menu || !Menu->WidgetTree || InjectedMenus.Contains(Menu)) { continue; }
		UHorizontalBox* Tabs = Cast<UHorizontalBox>(Menu->GetWidgetFromName(TEXT("TabBarHBox")));
		if (!Tabs) { continue; }
		UButton* Ref = Cast<UButton>(Menu->GetWidgetFromName(TEXT("Btn_Tab_Settings")));
		UTextBlock* RefText = Cast<UTextBlock>(Menu->GetWidgetFromName(TEXT("Txt_Btn_Tab_Settings")));
		UButton* Btn = Menu->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_Tab_Controls_Eden"));
		if (Ref) { Btn->SetStyle(Ref->GetStyle()); }
		UTextBlock* Txt = Menu->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Btn_Tab_Controls_Eden"));
		Txt->SetText(NSLOCTEXT("Eden", "ControlsTab", "CONTROLS"));
		if (RefText)
		{
			Txt->SetFont(RefText->GetFont());
			Txt->SetColorAndOpacity(RefText->GetColorAndOpacity());
			Txt->SetJustification(ETextJustify::Center);
		}
		Btn->AddChild(Txt);
		if (UHorizontalBoxSlot* NewSlot = Tabs->AddChildToHorizontalBox(Btn))
		{
			if (UHorizontalBoxSlot* RefSlot = Ref ? Cast<UHorizontalBoxSlot>(Ref->Slot) : nullptr)
			{
				NewSlot->SetPadding(RefSlot->GetPadding());
				NewSlot->SetSize(RefSlot->GetSize());
				NewSlot->SetHorizontalAlignment(RefSlot->GetHorizontalAlignment());
				NewSlot->SetVerticalAlignment(RefSlot->GetVerticalAlignment());
			}
		}
		Btn->OnClicked.AddDynamic(this, &AEdenHUD::OpenControls);

		// Add a CLASS tab beside CONTROLS for Deer Class / Element / Hero switching
		UButton* ClassBtn = Menu->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_Tab_Class_Eden"));
		if (Ref) { ClassBtn->SetStyle(Ref->GetStyle()); }
		UTextBlock* ClassTxt = Menu->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Btn_Tab_Class_Eden"));
		ClassTxt->SetText(NSLOCTEXT("Eden", "ClassTab", "CLASS"));
		if (RefText)
		{
			ClassTxt->SetFont(RefText->GetFont());
			ClassTxt->SetColorAndOpacity(RefText->GetColorAndOpacity());
			ClassTxt->SetJustification(ETextJustify::Center);
		}
		ClassBtn->AddChild(ClassTxt);
		if (UHorizontalBoxSlot* ClassSlot = Tabs->AddChildToHorizontalBox(ClassBtn))
		{
			if (UHorizontalBoxSlot* RefSlot = Ref ? Cast<UHorizontalBoxSlot>(Ref->Slot) : nullptr)
			{
				ClassSlot->SetPadding(RefSlot->GetPadding());
				ClassSlot->SetSize(RefSlot->GetSize());
				ClassSlot->SetHorizontalAlignment(RefSlot->GetHorizontalAlignment());
				ClassSlot->SetVerticalAlignment(RefSlot->GetVerticalAlignment());
			}
		}
		ClassBtn->OnClicked.AddDynamic(this, &AEdenHUD::OpenClassMenu);

		InjectedMenus.Add(Menu);
		UE_LOG(LogTemp, Log, TEXT("EdenHUD: CONTROLS and CLASS tabs added to %s"), *Menu->GetName());
	}

	// Automatically present the styled Warden Menu whenever WBP_RPGMenu opens (M / Tab / Start).
	UUserWidget* OpenLegacy = FindOpenMenu();
	const bool bIsLegacyOpen = (OpenLegacy != nullptr);
	const bool bClassMenuOpen = (ClassMenuWidget && ClassMenuWidget->IsInViewport());

	if (bIsLegacyOpen && !bWasLegacyMenuOpen && !bShowingLegacySubTab && !bClassMenuOpen)
	{
		OpenClassMenu();
	}
	else if (!bIsLegacyOpen && !SuppressedLegacyMenu.IsValid() && bWasLegacyMenuOpen)
	{
		bShowingLegacySubTab = false;
	}
	bWasLegacyMenuOpen = bIsLegacyOpen || SuppressedLegacyMenu.IsValid();
}

UUserWidget* AEdenHUD::FindOpenMenu() const
{
	UClass* MenuClass = LegacyMenuClass.Get();
	if (!MenuClass) { return nullptr; }
	TArray<UUserWidget*> Menus;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Menus, MenuClass, false);
	for (UUserWidget* M : Menus)
	{
		if (M && M->IsInViewport() && M->IsVisible()) { return M; }
	}
	return nullptr;
}

void AEdenHUD::OpenControls()
{
	APlayerController* PC = PlayerOwner;
	if (!PC) { return; }
	if (!ControlsWidget)
	{
		ControlsWidget = CreateWidget<UEdenControlsWidget>(PC, UEdenControlsWidget::StaticClass());
		if (!ControlsWidget) { return; }
		ControlsWidget->OnClosed.AddUObject(this, &AEdenHUD::HandleControlsClosed);
	}
	if (!ControlsWidget->IsInViewport())
	{
		bCursorBeforeControls = PC->bShowMouseCursor;
		ControlsWidget->AddToViewport(200);
	}
	ControlsWidget->Refresh();
	FInputModeUIOnly Mode;
	if (UButton* First = ControlsWidget->GetFirstFocusTarget()) { Mode.SetWidgetToFocus(First->TakeWidget()); }
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
	UE_LOG(LogTemp, Log, TEXT("EdenHUD: Controls page opened"));
}

void AEdenHUD::CloseControls()
{
	if (ControlsWidget && ControlsWidget->IsInViewport()) { ControlsWidget->Close(); }
}

void AEdenHUD::OpenClassMenu()
{
	APlayerController* PC = PlayerOwner;
	if (!PC) { return; }
	if (!ClassMenuWidget)
	{
		ClassMenuWidget = CreateWidget<UEdenClassMenuWidget>(PC, UEdenClassMenuWidget::StaticClass());
		if (!ClassMenuWidget) { return; }
		ClassMenuWidget->OnClosed.AddUObject(this, &AEdenHUD::HandleClassMenuClosed);
	}
	if (UUserWidget* Legacy = FindOpenMenu())
	{
		SuppressedLegacyMenu = Legacy;
		ClassMenuWidget->SetLinkedLegacyMenu(Legacy);
		// Collapse the old menu while our styled Warden Menu is active so nothing bleeds through
		Legacy->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (!ClassMenuWidget->IsInViewport())
	{
		bCursorBeforeControls = PC->bShowMouseCursor;
		ClassMenuWidget->AddToViewport(999);
	}
	ClassMenuWidget->Refresh();
	FInputModeUIOnly Mode;
	if (UButton* First = ClassMenuWidget->GetFirstFocusTarget()) { Mode.SetWidgetToFocus(First->TakeWidget()); }
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
}

void AEdenHUD::CloseClassMenu()
{
	if (ClassMenuWidget && ClassMenuWidget->IsInViewport()) { ClassMenuWidget->Close(); }
}

void AEdenHUD::HandleClassMenuClosed()
{
	if (SuppressedLegacyMenu.IsValid())
	{
		if (bShowingLegacySubTab)
		{
			// User picked Inventory / Skills / Quests / Settings -> reveal the legacy tab
			SuppressedLegacyMenu->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			// Never RemoveFromParent() behind BP_EdenHUD's back (which prevented re-opening on the 2nd press!).
			SuppressedLegacyMenu->SetVisibility(ESlateVisibility::Collapsed);
			if (UWorld* W = GetWorld()) { UGameplayStatics::SetGamePaused(W, false); }
		}
		SuppressedLegacyMenu.Reset();
	}
	bWasLegacyMenuOpen = false;
	bShowingLegacySubTab = false;
	HandleControlsClosed();
}

void AEdenHUD::HandleControlsClosed()
{
	APlayerController* PC = PlayerOwner;
	if (!PC) { return; }
	if (UUserWidget* Menu = FindOpenMenu())
	{
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Menu->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = bCursorBeforeControls;
	}
	UE_LOG(LogTemp, Log, TEXT("EdenHUD: Controls page closed"));
}

namespace
{
	bool ParseEdenDevice(const FString& S, EEdenInputDevice& Out)
	{
		if (S.StartsWith(TEXT("pad"), ESearchCase::IgnoreCase) || S.StartsWith(TEXT("game"), ESearchCase::IgnoreCase) || S.StartsWith(TEXT("con"), ESearchCase::IgnoreCase)) { Out = EEdenInputDevice::Gamepad; return true; }
		if (S.StartsWith(TEXT("k"), ESearchCase::IgnoreCase) || S.StartsWith(TEXT("mouse"), ESearchCase::IgnoreCase)) { Out = EEdenInputDevice::KeyboardMouse; return true; }
		return false;
	}
	UEdenInputBindingsSubsystem* EdenBindingsOf(const AActor* A)
	{
		UGameInstance* GI = A ? A->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UEdenInputBindingsSubsystem>() : nullptr;
	}
}

void AEdenHUD::EdenControls() { OpenControls(); }
void AEdenHUD::EdenControlsClose() { CloseControls(); }

void AEdenHUD::EdenInputDevice(const FString& Device)
{
	UEdenInputBindingsSubsystem* B = EdenBindingsOf(this);
	if (!B) { return; }
	EEdenInputDevice D;
	if (Device.StartsWith(TEXT("auto"), ESearchCase::IgnoreCase)) { B->ForceDevice(B->GetLastDevice(), false); }
	else if (ParseEdenDevice(Device, D)) { B->ForceDevice(D, true); }
	UE_LOG(LogTemp, Log, TEXT("EdenInput: device now %s"), B->GetLastDevice() == EEdenInputDevice::Gamepad ? TEXT("Gamepad") : TEXT("KeyboardMouse"));
}

void AEdenHUD::EdenRebind(const FString& Action, const FString& Device, const FString& KeyName)
{
	UEdenInputBindingsSubsystem* B = EdenBindingsOf(this);
	EEdenBarAction A; EEdenInputDevice D;
	const FKey Key(*KeyName);
	if (!B || !FEdenBindingSet::FindAction(FName(*Action), A) || !ParseEdenDevice(Device, D) || !Key.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("EdenInput: usage EdenRebind <Bow|Volley|Pierce|Dash|Ward|Vessel|Menu> <Pad|Kb> <KeyName> (got '%s' '%s' '%s')"), *Action, *Device, *KeyName);
		return;
	}
	FString Msg;
	const EEdenRebindResult R = B->Rebind(A, D, Key, &Msg);
	UE_LOG(LogTemp, Log, TEXT("EdenInput: EdenRebind result=%d '%s'"), (int32)R, *Msg);
	if (ControlsWidget) { ControlsWidget->Refresh(); }
}

void AEdenHUD::EdenControlsCapture(const FString& Action, const FString& Device)
{
	EEdenBarAction A; EEdenInputDevice D;
	if (!FEdenBindingSet::FindAction(FName(*Action), A) || !ParseEdenDevice(Device, D)) { return; }
	OpenControls();
	if (ControlsWidget) { ControlsWidget->BeginCapture(A, D); }
}

void AEdenHUD::EdenBindingsReset()
{
	if (UEdenInputBindingsSubsystem* B = EdenBindingsOf(this)) { B->ResetToDefaults(); }
	if (ControlsWidget) { ControlsWidget->Refresh(); }
}

void AEdenHUD::EdenBindingsDump()
{
	UEdenInputBindingsSubsystem* B = EdenBindingsOf(this);
	if (!B) { return; }
	const FEdenBindingSet& S = B->GetBindings();
	for (const FEdenBarActionDef& X : FEdenBindingSet::Defs())
	{
		UE_LOG(LogTemp, Log, TEXT("EdenInput: %s pad=%s kb=%s badge=%s"), *X.Id.ToString(),
			*FEdenBindingSet::BadgeText(S.Gamepad[(int32)X.Action]), *FEdenBindingSet::BadgeText(S.Keyboard[(int32)X.Action]),
			AbilityBar ? *AbilityBar->CurrentBadge(X.Action) : TEXT("(no bar)"));
	}
	TMap<FKey, FKey> Remap; TSet<FKey> Swallow;
	S.BuildRoutes(Remap, Swallow);
	for (const TPair<FKey, FKey>& P : Remap) { UE_LOG(LogTemp, Log, TEXT("EdenInput: route %s -> %s"), *P.Key.ToString(), *P.Value.ToString()); }
	for (const FKey& K : Swallow) { UE_LOG(LogTemp, Log, TEXT("EdenInput: swallow %s"), *K.ToString()); }
}

void AEdenHUD::EdenBarDebug()
{
	if (!AbilityBar) { UE_LOG(LogTemp, Log, TEXT("EdenBarDebug: no bar")); return; }
	const FGeometry& G = AbilityBar->GetCachedGeometry();
	const FVector2D Abs = FVector2D(G.GetAbsolutePosition());
	const FVector2D AbsSz = FVector2D(G.GetAbsoluteSize());
	FVector2D VP = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport) { GEngine->GameViewport->GetViewportSize(VP); }
	UE_LOG(LogTemp, Log, TEXT("EdenBarDebug: inViewport=%d vis=%d paints=%d slots=%d absPos=%s absSize=%s localSize=%s viewport=%s"),
		AbilityBar->IsInViewport() ? 1 : 0, (int32)AbilityBar->GetVisibility(), AbilityBar->GetPaintCount(), AbilityBar->GetSlotCount(),
		*Abs.ToString(), *AbsSz.ToString(), *FVector2D(G.GetLocalSize()).ToString(), *VP.ToString());
}

void AEdenHUD::EdenMagicToggle()
{
	if (AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(PlayerOwner ? PlayerOwner->GetPawn() : nullptr))
	{
		if (!Hero->bCanUseMagic)
		{
			UE_LOG(LogTemp, Log, TEXT("EdenMagicToggle: Magic is reserved for the Owl Mage. Run 'EdenSwitchHero' to switch."));
			return;
		}
		if (UEnzzoMagicComponent* Magic = Hero->FindComponentByClass<UEnzzoMagicComponent>())
		{
			Magic->ToggleMagicStance();
		}
	}
}

void AEdenHUD::EdenMagicSpell(int32 SpellIndex)
{
	if (APawn* Pawn = PlayerOwner ? PlayerOwner->GetPawn() : nullptr)
	{
		if (UEnzzoMagicComponent* Magic = Pawn->FindComponentByClass<UEnzzoMagicComponent>())
		{
			const int32 Clamped = FMath::Clamp(SpellIndex, 0, static_cast<int32>(EEnzzoMagicLabSpell::Count) - 1);
			Magic->SelectLabSpell(static_cast<EEnzzoMagicLabSpell>(Clamped));
		}
	}
}

void AEdenHUD::EdenMagicSpawnArena()
{
	UWorld* World = GetWorld();
	APawn* Pawn = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!World || !Pawn) { return; }
	if (UEnzzoMagicPropSubsystem* Sub = World->GetSubsystem<UEnzzoMagicPropSubsystem>())
	{
		const FVector Origin = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 450.0f;
		Sub->SpawnTestArenaProps(Origin);
	}
}

void AEdenHUD::EdenMagicResetArena()
{
	if (UWorld* World = GetWorld())
	{
		if (UEnzzoMagicPropSubsystem* Sub = World->GetSubsystem<UEnzzoMagicPropSubsystem>())
		{
			Sub->ResetTestArenaProps();
		}
	}
}

void AEdenHUD::EdenSwitchHero()
{
	APlayerController* PC = PlayerOwner;
	UWorld* World = GetWorld();
	if (!PC || !World)
	{
		return;
	}

	APawn* CurrentPawn = PC->GetPawn();
	if (!CurrentPawn)
	{
		return;
	}

	AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(CurrentPawn);
	if (!Hero)
	{
		return;
	}

	// Toggle Owl Mage / Deer Warden in-place on BP_EdenPlayerCharacter so BP_EdenHUD's
	// Cast To BP_EdenPlayerCharacter succeeds on 100% of frames (zero Blueprint Runtime Errors!).
	const bool bSwitchingToOwl = !Hero->bCanUseMagic;
	Hero->bCanUseMagic = bSwitchingToOwl;
	Hero->bUseControllerRotationYaw = bSwitchingToOwl;
	if (UCharacterMovementComponent* MoveComp = Hero->GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = !bSwitchingToOwl;
	}
	if (UEnzzoMagicComponent* Magic = Hero->FindComponentByClass<UEnzzoMagicComponent>())
	{
		Magic->SetMagicStanceActive(bSwitchingToOwl);
	}
	Hero->ApplyMannequinPlaceholderMesh(bSwitchingToOwl);
	UE_LOG(LogTemp, Log, TEXT("EdenSwitchHero: Active Hero = %s (%s)"),
		bSwitchingToOwl ? TEXT("Owl Mage") : TEXT("Deer Warden"), *Hero->GetName());
}

void AEdenHUD::EdenDeerClass(int32 ClassIndex)
{
	if (APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr)
	{
		if (UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
		{
			DC->SwitchCombatClass(static_cast<EEdenDeerClass>(FMath::Clamp(ClassIndex, 0, 2)));
		}
	}
}

void AEdenHUD::EdenDeerElement(int32 ElementIndex)
{
	if (APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr)
	{
		if (UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
		{
			DC->SetActiveElement(static_cast<EEdenWeaponElement>(FMath::Clamp(ElementIndex, 0, 5)));
		}
	}
}

void AEdenHUD::EdenDeerSlash(int32 SlashLevel)
{
	if (APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr)
	{
		if (UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
		{
			DC->CastSlashAbility(static_cast<EEdenSlashAbility>(FMath::Clamp(SlashLevel, 1, 3)));
		}
	}
}

void AEdenHUD::EdenDeerUnlockSlashes()
{
	if (APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr)
	{
		if (UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
		{
			DC->UnlockAllSlashAbilities();
		}
	}
}

void AEdenHUD::EdenOpenMenu()
{
	OpenClassMenu();
}

void AEdenHUD::HandleDPadLeft()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!P) { return; }
	const AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(P);
	if (Hero && Hero->IsZigZagBlitzSlowMoActive()) { return; }
	if (P->IsA(AEdenOwlMageCharacter::StaticClass()) || (Hero && Hero->bCanUseMagic))
	{
		if (UEnzzoMagicComponent* M = P->FindComponentByClass<UEnzzoMagicComponent>())
		{
			const int32 Prev = (static_cast<int32>(M->GetSelectedLabSpell()) + FEnzzoMagicLabConfig::NumSpells - 1) % FEnzzoMagicLabConfig::NumSpells;
			M->SelectLabSpell(static_cast<EEnzzoMagicLabSpell>(Prev));
		}
	}
	else if (UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
	{
		DC->CycleCombatClass();
	}
}

void AEdenHUD::HandleDPadRight()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!P) { return; }
	const AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(P);
	if (Hero && Hero->IsZigZagBlitzSlowMoActive()) { return; }
	if (P->IsA(AEdenOwlMageCharacter::StaticClass()) || (Hero && Hero->bCanUseMagic))
	{
		if (UEnzzoMagicComponent* M = P->FindComponentByClass<UEnzzoMagicComponent>())
		{
			M->CycleSpell();
		}
	}
	else if (UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
	{
		DC->CycleElement();
	}
}

void AEdenHUD::HandleDPadDown()
{
	EdenSwitchHero();
}

void AEdenHUD::HandleBarActionInput(EEdenBarAction Action)
{
	if (Action == EEdenBarAction::Menu)
	{
		if (ClassMenuWidget && ClassMenuWidget->IsInViewport())
		{
			ClassMenuWidget->Close();
		}
		else
		{
			OpenClassMenu();
		}
		return;
	}

	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(P);
	if (!P || !Hero) { return; }

	const UEdenInputBindingsSubsystem* BindingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEdenInputBindingsSubsystem>() : nullptr;
	const bool bIsGamepad = BindingsSub && BindingsSub->GetLastDevice() == EEdenInputDevice::Gamepad;

	if (Action == EEdenBarAction::Dash)
	{
		// Gamepad B and keyboard C are bound directly with Tap-vs-Hold in AEdenPlayerCharacter::HandleBlitzDashPressed/Released
		return;
	}
	if (Action == EEdenBarAction::Vessel)
	{
		Hero->CurrentHealth = FMath::Min(Hero->MaxHealth, Hero->CurrentHealth + 35.0f);
		Hero->CurrentStamina = Hero->MaxStamina;
		if (UEnzzoMagicComponent* M = Hero->FindComponentByClass<UEnzzoMagicComponent>())
		{
			M->CurrentMP = FMath::Min(M->MaxMP, M->CurrentMP + 50.0f);
		}
		return;
	}

	// On Gamepad, Bow (RT), Volley (X), and Pierce (Y) are handled directly with true Hold-to-Charge -> Release-to-Attack
	// in AEdenPlayerCharacter (never double-fire or toggle on press here!).
	if (bIsGamepad && (Action == EEdenBarAction::Bow || Action == EEdenBarAction::Volley || Action == EEdenBarAction::Pierce))
	{
		return;
	}

	const bool bIsOwl = P->IsA(AEdenOwlMageCharacter::StaticClass()) || Hero->bCanUseMagic;
	if (bIsOwl)
	{
		UEnzzoMagicComponent* M = Hero->FindComponentByClass<UEnzzoMagicComponent>();
		if (!M) { return; }
		if (!M->IsMagicStanceActive()) { M->SetMagicStanceActive(true); }

		switch (Action)
		{
		case EEdenBarAction::Bow:
			M->BeginCast();
			break;
		case EEdenBarAction::Volley:
			M->SelectLabSpell(EEnzzoMagicLabSpell::ChargedBlast);
			if (M->IsChargingBlast()) { M->EndCharge(); }
			else { M->BeginCharge(); }
			break;
		case EEdenBarAction::Pierce:
			M->SelectLabSpell(EEnzzoMagicLabSpell::Wind);
			M->CastWind();
			break;
		case EEdenBarAction::Ward:
			M->SelectLabSpell(EEnzzoMagicLabSpell::Explosion);
			if (M->GetSpellCooldownRemaining(EEnzzoMagicLabSpell::Explosion) <= 0.0f)
			{
				M->BeginExplosionCharge();
			}
			else
			{
				M->SelectLabSpell(EEnzzoMagicLabSpell::Singularity);
				M->BeginSingularity();
			}
			break;
		default:
			break;
		}
		return;
	}

	UEdenDeerCombatComponent* DC = Hero->FindComponentByClass<UEdenDeerCombatComponent>();
	const bool bArcher = !DC || DC->GetActiveClass() == EEdenDeerClass::Archer;

	switch (Action)
	{
	case EEdenBarAction::Bow:
		if (bArcher)
		{
			Hero->StartFireBow();
			Hero->ReleaseFireBow();
		}
		else
		{
			DC->PerformMeleeStrike();
		}
		break;
	case EEdenBarAction::Volley:
		if (bArcher) { Hero->CastAbilityX(); }
		else { DC->CastSlashAbility(EEdenSlashAbility::ArcSlash); }
		break;
	case EEdenBarAction::Pierce:
		if (bArcher) { Hero->CastAbilityY(); }
		else if (!DC->CastSlashAbility(EEdenSlashAbility::SpatialCleave))
		{
			DC->CastSlashAbility(EEdenSlashAbility::ArcSlash);
		}
		break;
	case EEdenBarAction::Ward:
		if (DC)
		{
			if (!DC->CastSlashAbility(EEdenSlashAbility::DimensionalSlash))
			{
				DC->CastSlashAbility(EEdenSlashAbility::ArcSlash);
			}
		}
		break;
	default:
		break;
	}
}

void AEdenHUD::EdenCloseMenu()
{
	if (ClassMenuWidget && ClassMenuWidget->IsInViewport())
	{
		ClassMenuWidget->Close();
	}
}

void AEdenHUD::EdenMenuTab(int32 TabIndex)
{
	if (ClassMenuWidget && ClassMenuWidget->IsInViewport())
	{
		ClassMenuWidget->SelectTab(TabIndex);
	}
}

void AEdenHUD::EdenCastActiveSpell()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!P) { return; }
	if (UEnzzoMagicComponent* M = P->FindComponentByClass<UEnzzoMagicComponent>())
	{
		if (!M->IsMagicStanceActive()) { M->SetMagicStanceActive(true); }
		M->BeginCast();
	}
}

void AEdenHUD::EdenDetonateExplosionNow()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!P) { return; }
	if (UEnzzoMagicComponent* M = P->FindComponentByClass<UEnzzoMagicComponent>())
	{
		if (!M->IsMagicStanceActive()) { M->SetMagicStanceActive(true); }
		M->SelectLabSpell(EEnzzoMagicLabSpell::Explosion);
		M->TriggerInstantExplosionForTest();
	}
}

void AEdenHUD::EdenMeleeAttack()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!P) { return; }
	if (UEdenDeerCombatComponent* DC = P->FindComponentByClass<UEdenDeerCombatComponent>())
	{
		DC->PerformMeleeStrike();
	}
}

void AEdenHUD::EdenSpawnBuilding()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!P || !W) { return; }
	const FVector SpawnLoc = P->GetActorLocation() + P->GetActorForwardVector() * 720.0f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	W->SpawnActor<AEdenDestructibleStructure>(AEdenDestructibleStructure::StaticClass(), SpawnLoc, P->GetActorRotation(), Params);
}

void AEdenHUD::EdenSpawnCamp()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!P || !W) { return; }
	if (UEdenDestructionManagerSubsystem* Mgr = W->GetSubsystem<UEdenDestructionManagerSubsystem>())
	{
		Mgr->SpawnEncounterSiteAt(TEXT("Custom_EnemyCamp"), EEdenEncounterSiteKind::EnemyCamp, P->GetActorLocation() + P->GetActorForwardVector() * 1400.0f);
	}
}

void AEdenHUD::EdenSpawnCave()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!P || !W) { return; }
	if (UEdenDestructionManagerSubsystem* Mgr = W->GetSubsystem<UEdenDestructionManagerSubsystem>())
	{
		Mgr->SpawnEncounterSiteAt(TEXT("Custom_Cave"), EEdenEncounterSiteKind::Cave, P->GetActorLocation() + P->GetActorForwardVector() * 1400.0f);
	}
}

void AEdenHUD::EdenSpawnDungeon()
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!P || !W) { return; }
	if (UEdenDestructionManagerSubsystem* Mgr = W->GetSubsystem<UEdenDestructionManagerSubsystem>())
	{
		Mgr->SpawnEncounterSiteAt(TEXT("Custom_Dungeon"), EEdenEncounterSiteKind::Dungeon, P->GetActorLocation() + P->GetActorForwardVector() * 1600.0f);
	}
}

void AEdenHUD::EdenSingularityLevel(int32 Level)
{
	APawn* P = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!P) { return; }
	if (UEnzzoMagicComponent* M = P->FindComponentByClass<UEnzzoMagicComponent>())
	{
		M->SetSingularityAllUpgradeLevels(Level);
		UE_LOG(LogTemp, Log, TEXT("EdenSingularityLevel: set all 5 Singularity upgrades to Level %d"), FMath::Clamp(Level, 1, 5));
	}
}

void AEdenHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas || !PlayerOwner) { return; }
	const AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(PlayerOwner->GetPawn());
	if (!Hero) { return; }

	const FEdenZigZagBlitzHudState S = Hero->GetZigZagBlitzHudState();
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	UFont* LargeFont = GEngine ? GEngine->GetLargeFont() : Font;
	const float CX = Canvas->SizeX * 0.5f;
	const float CY = Canvas->SizeY * 0.30f;

	// Draw 3D-projected reticle: golden [LOCKED] on hostile enemy (Combat Blitz), cyan [BLITZ POINT] on Free Blitz destination!
	if (S.State == EEdenBlitzState::Charging || S.State == EEdenBlitzState::SlowMoInput)
	{
		const FVector MarkerPos = S.bHasEnemyTarget ? (S.TargetWorldLocation + FVector(0.f, 0.f, 95.f)) : S.TargetWorldLocation;
		const FVector Proj = Canvas->Project(MarkerPos);
		if (Proj.Z > 0.0f)
		{
			const float RX = Proj.X;
			const float RY = Proj.Y;
			const float Sz = S.bHasEnemyTarget ? 28.0f : 20.0f;
			const FLinearColor ReticleCol = S.bHasEnemyTarget
				? FLinearColor(1.0f, 0.85f, 0.14f, 0.95f)
				: FLinearColor(0.32f, 0.88f, 1.0f, 0.90f);
			DrawRect(ReticleCol, RX - Sz, RY - Sz, 12.0f, 3.0f);
			DrawRect(ReticleCol, RX - Sz, RY - Sz, 3.0f, 12.0f);
			DrawRect(ReticleCol, RX + Sz - 12.0f, RY - Sz, 12.0f, 3.0f);
			DrawRect(ReticleCol, RX + Sz - 3.0f, RY - Sz, 3.0f, 12.0f);
			DrawRect(ReticleCol, RX - Sz, RY + Sz - 3.0f, 12.0f, 3.0f);
			DrawRect(ReticleCol, RX - Sz, RY + Sz - 12.0f, 3.0f, 12.0f);
			DrawRect(ReticleCol, RX + Sz - 12.0f, RY + Sz - 3.0f, 12.0f, 3.0f);
			DrawRect(ReticleCol, RX + Sz - 3.0f, RY + Sz - 12.0f, 3.0f, 12.0f);
			DrawText(S.bHasEnemyTarget ? TEXT("LOCKED") : TEXT("BLITZ POINT"), ReticleCol, RX - 32.0f, RY - Sz - 18.0f, Font, 1.0f);
		}
	}

	// 1) Low stamina notice
	if (S.LowStaminaBannerRemaining > 0.0f && S.State == EEdenBlitzState::Idle)
	{
		const float W = 440.0f, H = 42.0f;
		DrawRect(FLinearColor(0.18f, 0.03f, 0.03f, 0.85f), CX - W * 0.5f, CY - H * 0.5f, W, H);
		DrawText(FString::Printf(TEXT("NOT ENOUGH STAMINA  (ZIG-ZAG BLITZ NEEDS %.0f STAMINA)"), Hero->ZigZagBlitzStaminaCost),
			FLinearColor(1.0f, 0.35f, 0.25f, 1.0f), CX - 205.0f, CY - 10.0f, Font, 1.15f);
		return;
	}

	// 2) Hold-B Charging Bar
	if (S.State == EEdenBlitzState::Charging)
	{
		const float W = 380.0f, H = 76.0f;
		const float X = CX - W * 0.5f, Y = CY - H * 0.5f;
		DrawRect(FLinearColor(0.04f, 0.04f, 0.07f, 0.86f), X, Y, W, H);
		DrawRect(FLinearColor(0.95f, 0.78f, 0.18f, 0.90f), X, Y, W, 3.0f);
		DrawRect(FLinearColor(0.95f, 0.78f, 0.18f, 0.90f), X, Y + H - 3.0f, W, 3.0f);

		const float DistFeet = S.TargetDistanceCm / 30.48f;
		const FString Title = FString::Printf(TEXT("CHARGING ZIG-ZAG BLITZ...   (%d STEPS • %.0f FT)"), S.RequiredSteps, DistFeet);
		DrawText(Title, FLinearColor(1.0f, 0.90f, 0.35f, 1.0f), X + 18.0f, Y + 12.0f, Font, 1.15f);

		const float BarW = W - 36.0f, BarH = 16.0f;
		DrawRect(FLinearColor(0.14f, 0.14f, 0.18f, 1.0f), X + 18.0f, Y + 44.0f, BarW, BarH);
		DrawRect(FLinearColor(1.0f, 0.82f, 0.12f, 1.0f), X + 18.0f, Y + 44.0f, BarW * FMath::Clamp(S.ChargeProgress, 0.0f, 1.0f), BarH);
		return;
	}

	// 3) Slow-Motion Left / Right Combination Prompt
	if (S.State == EEdenBlitzState::SlowMoInput && S.RequiredSteps > 0)
	{
		// Dramatic anime slow-motion screen tint + cinematic letterbox bars + speed-blur edge streaks
		DrawRect(FLinearColor(0.05f, 0.08f, 0.16f, 0.16f), 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY);
		if (S.bIsMovingStep)
		{
			const FLinearColor StreakCol(1.0f, 0.90f, 0.35f, 0.22f);
			for (int32 s = 0; s < 6; ++s)
			{
				const float SY = Canvas->SizeY * (0.14f + s * 0.14f);
				const float Len = 110.0f + (s % 2) * 70.0f;
				DrawRect(StreakCol, 0.0f, SY, Len, 3.0f);
				DrawRect(StreakCol, Canvas->SizeX - Len, SY + 12.0f, Len, 3.0f);
			}
		}
		DrawRect(FLinearColor(0.02f, 0.02f, 0.04f, 0.85f), 0.0f, 0.0f, Canvas->SizeX, 26.0f);
		DrawRect(FLinearColor(0.02f, 0.02f, 0.04f, 0.85f), 0.0f, Canvas->SizeY - 26.0f, Canvas->SizeX, 26.0f);
		DrawRect(FLinearColor(0.98f, 0.80f, 0.14f, 0.75f), 0.0f, 26.0f, Canvas->SizeX, 2.0f);
		DrawRect(FLinearColor(0.98f, 0.80f, 0.14f, 0.75f), 0.0f, Canvas->SizeY - 28.0f, Canvas->SizeX, 2.0f);

		const float PillW = (S.RequiredSteps > 8) ? 46.0f : 58.0f;
		const float PillGap = (S.RequiredSteps > 8) ? 7.0f : 10.0f;
		const float PillsTotalW = S.RequiredSteps * PillW + FMath::Max(0, S.RequiredSteps - 1) * PillGap;
		const float PanelW = FMath::Max(460.0f, PillsTotalW + 64.0f);
		const float PanelH = 164.0f;
		const float X = CX - PanelW * 0.5f;
		const float Y = CY - PanelH * 0.5f;

		// Dark panel with glowing gold thunder frame
		DrawRect(FLinearColor(0.03f, 0.03f, 0.06f, 0.90f), X, Y, PanelW, PanelH);
		DrawRect(FLinearColor(1.0f, 0.84f, 0.18f, 0.95f), X, Y, PanelW, 4.0f);
		DrawRect(FLinearColor(1.0f, 0.84f, 0.18f, 0.95f), X, Y + PanelH - 4.0f, PanelW, 4.0f);

		const float DistFeet = S.TargetDistanceCm / 30.48f;
		const FString Header = (S.Mode == EEdenBlitzMode::CombatHostile && S.bHasEnemyTarget)
			? FString::Printf(TEXT("COMBAT BLITZ  —  LOCKED: %s  (%.0f FT • %d STEPS)"), *S.TargetDisplayName, DistFeet, S.RequiredSteps)
			: FString::Printf(TEXT("FREE BLITZ  —  %s  (%.0f FT • %d STEPS)"), S.TargetDisplayName.IsEmpty() ? TEXT("WORLD POINT") : *S.TargetDisplayName, DistFeet, S.RequiredSteps);
		DrawText(Header, FLinearColor(1.0f, 0.92f, 0.45f, 1.0f), X + 22.0f, Y + 12.0f, Font, 1.15f);

		// Big flashing active direction prompt
		const FString ActiveCallout = (S.ExpectedDirection < 0)
			? TEXT("<<<   FLICK LEFT   <<<")
			: TEXT(">>>   FLICK RIGHT   >>>");
		DrawText(ActiveCallout, FLinearColor(1.0f, 0.98f, 0.65f, 1.0f), CX - 135.0f, Y + 40.0f, LargeFont, 1.55f);

		// Draw each Left/Right step pill
		const float StartPillX = CX - PillsTotalW * 0.5f;
		const float PillY = Y + 86.0f;
		const float PillH = 38.0f;
		for (int32 i = 0; i < S.RequiredSteps; ++i)
		{
			const float PX = StartPillX + i * (PillW + PillGap);
			const bool bIsLeft = (i % 2 == 0);
			const bool bDone = (i < S.CompletedSteps);
			const bool bActive = (i == S.CompletedSteps);

			FLinearColor BgCol = bDone
				? FLinearColor(0.12f, 0.62f, 0.28f, 0.95f)
				: (bActive ? FLinearColor(1.0f, 0.78f, 0.12f, 1.0f) : FLinearColor(0.14f, 0.15f, 0.20f, 0.92f));
			FLinearColor TxtCol = bActive
				? FLinearColor(0.05f, 0.05f, 0.07f, 1.0f)
				: FLinearColor(0.95f, 0.95f, 0.98f, 1.0f);

			DrawRect(BgCol, PX, PillY, PillW, PillH);
			const FString Label = bDone ? (bIsLeft ? TEXT("OK L") : TEXT("OK R")) : (bIsLeft ? TEXT("< L") : TEXT("R >"));
			DrawText(Label, TxtCol, PX + 11.0f, PillY + 9.0f, Font, 1.25f);
		}

		// Real-time slow-mo countdown bar
		const float Ratio = FMath::Clamp(S.SlowMoTimeRemaining / FMath::Max(0.1f, S.SlowMoTimeMax), 0.0f, 1.0f);
		const float BarW = PanelW - 44.0f;
		const FLinearColor BarCol = FLinearColor::LerpUsingHSV(FLinearColor(1.0f, 0.22f, 0.12f, 1.0f), FLinearColor(1.0f, 0.85f, 0.15f, 1.0f), Ratio);
		DrawRect(FLinearColor(0.12f, 0.12f, 0.16f, 1.0f), X + 22.0f, Y + 138.0f, BarW, 12.0f);
		DrawRect(BarCol, X + 22.0f, Y + 138.0f, BarW * Ratio, 12.0f);
		return;
	}

	// 4) Executing Lightning Zig-Zag Flash banner
	if (S.State == EEdenBlitzState::Executing)
	{
		const float W = 380.0f, H = 44.0f;
		DrawRect(FLinearColor(0.06f, 0.05f, 0.02f, 0.85f), CX - W * 0.5f, CY - H * 0.5f, W, H);
		DrawText(TEXT("THUNDERCLAP ZIG-ZAG BLITZ!"), FLinearColor(1.0f, 0.92f, 0.28f, 1.0f), CX - 148.0f, CY - 12.0f, LargeFont, 1.4f);
	}
}
