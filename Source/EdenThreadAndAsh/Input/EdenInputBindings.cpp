#include "Input/EdenInputBindings.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogEdenInput, Log, All);

// ---------------------------------------------------------------- definitions

const TArray<FEdenBarActionDef>& FEdenBindingSet::Defs()
{
	static TArray<FEdenBarActionDef> D;
	if (D.Num() == 0)
	{
		auto Add = [](EEdenBarAction A, const TCHAR* Id, const FText& Name, const FKey& SlotPad, const FKey& SlotKb, const FKey& DefPad, const FKey& DefKb)
		{
			FEdenBarActionDef X; X.Action = A; X.Id = Id; X.DisplayName = Name;
			X.SlotGamepad = SlotPad; X.SlotKeyboard = SlotKb; X.DefaultGamepad = DefPad; X.DefaultKeyboard = DefKb;
			D.Add(X);
		};
		// Slot keys = what the game reacts to today (from the Dec 14 T3D dump of BP_EdenHUD / IMC_Default / BP_EdenPlayerCharacter):
		//  Bow    : RT (BP UpdateAimAndShoot + IA_FireBow) | 1 (BP CastCombatSkill 1 = Warden arrow)
		//  Volley : X  (IA_AbilityX -> C++ CastAbilityX 3-arrow volley + montage) | Q (IA_AbilityX)
		//  Pierce : Y  (IA_AbilityY -> C++ CastAbilityY piercing shot; Y/E also = BP TryInteractNearby) | E
		//  Dash   : B  (IA_Dodge -> C++ PerformDodge dash + roll montage; B also closes menu/dialogue) | C (IA_Dodge)
		//  Ward   : no pad key today | 5 (BP CastCombatSkill 5)
		//  Vessel : D-Pad Up (IA_DPad_Up -> UseHealthPotion) | F (BP UseHealthPotion)
		//  Menu   : Start (BP ToggleRPGMenu) | M (BP ToggleRPGMenu)
		Add(EEdenBarAction::Bow,    TEXT("Bow"),    NSLOCTEXT("EdenInput", "Bow", "Bow"),       EKeys::Gamepad_RightTrigger,      EKeys::One,   EKeys::Gamepad_RightTrigger,      EKeys::One);
		Add(EEdenBarAction::Volley, TEXT("Volley"), NSLOCTEXT("EdenInput", "Volley", "Volley"), EKeys::Gamepad_FaceButton_Left,   EKeys::Q,     EKeys::Gamepad_FaceButton_Left,   EKeys::Q);
		Add(EEdenBarAction::Pierce, TEXT("Pierce"), NSLOCTEXT("EdenInput", "Pierce", "Pierce"), EKeys::Gamepad_FaceButton_Top,    EKeys::E,     EKeys::Gamepad_FaceButton_Top,    EKeys::E);
		Add(EEdenBarAction::Dash,   TEXT("Dash"),   NSLOCTEXT("EdenInput", "Dash", "Dash"),     EKeys::Gamepad_FaceButton_Right,  EKeys::C,     EKeys::Gamepad_FaceButton_Right,  EKeys::C);
		Add(EEdenBarAction::Ward,   TEXT("Ward"),   NSLOCTEXT("EdenInput", "Ward", "Ward"),     FKey(),                           EKeys::Five,  EKeys::Gamepad_Special_Left,      EKeys::Five);
		Add(EEdenBarAction::Vessel, TEXT("Vessel"), NSLOCTEXT("EdenInput", "Vessel", "Vessel"), EKeys::Gamepad_DPad_Up,          EKeys::F,     EKeys::Gamepad_DPad_Up,          EKeys::F);
		Add(EEdenBarAction::Menu,   TEXT("Menu"),   NSLOCTEXT("EdenInput", "Menu", "Menu"),     EKeys::Gamepad_Special_Right,     EKeys::M,     EKeys::Gamepad_Special_Right,     EKeys::M);
	}
	return D;
}

FEdenBindingSet FEdenBindingSet::Defaults()
{
	FEdenBindingSet S;
	for (const FEdenBarActionDef& D : Defs())
	{
		S.Gamepad[(int32)D.Action] = D.DefaultGamepad;
		S.Keyboard[(int32)D.Action] = D.DefaultKeyboard;
	}
	return S;
}

bool FEdenBindingSet::FindAction(FName Id, EEdenBarAction& Out)
{
	for (const FEdenBarActionDef& D : Defs())
	{
		if (D.Id == Id || D.Id.ToString().Equals(Id.ToString(), ESearchCase::IgnoreCase)) { Out = D.Action; return true; }
	}
	return false;
}

bool FEdenBindingSet::IsFixedKey(const FKey& Key, FString* OutUsedBy)
{
	struct FFixed { FKey Key; const TCHAR* What; };
	static const TArray<FFixed> Fixed = {
		{ EKeys::W, TEXT("Move") }, { EKeys::A, TEXT("Move") }, { EKeys::S, TEXT("Move") }, { EKeys::D, TEXT("Move") },
		{ EKeys::SpaceBar, TEXT("Jump") }, { EKeys::LeftShift, TEXT("Sprint") }, { EKeys::LeftAlt, TEXT("Crouch") },
		{ EKeys::LeftControl, TEXT("Dodge (2nd key)") }, { EKeys::V, TEXT("Climb") }, { EKeys::X, TEXT("Melee") },
		{ EKeys::R, TEXT("Finisher") }, { EKeys::Tab, TEXT("Menu (2nd key)") }, { EKeys::Escape, TEXT("Close / cancel") },
		{ EKeys::Two, TEXT("Weapons") }, { EKeys::Three, TEXT("Weapons") }, { EKeys::Four, TEXT("Weapons") },
		{ EKeys::Equals, TEXT("Minimap zoom") }, { EKeys::Hyphen, TEXT("Minimap zoom") }, { EKeys::Add, TEXT("Minimap zoom") },
		{ EKeys::Subtract, TEXT("Minimap zoom") }, { EKeys::Backslash, TEXT("Minimap rotate") }, { EKeys::Tilde, TEXT("Console") },
		{ EKeys::LeftMouseButton, TEXT("Shoot") }, { EKeys::RightMouseButton, TEXT("Aim") },
		{ EKeys::Gamepad_FaceButton_Bottom, TEXT("Jump") }, { EKeys::Gamepad_LeftTrigger, TEXT("Aim") },
		{ EKeys::Gamepad_LeftThumbstick, TEXT("Sprint") }, { EKeys::Gamepad_RightThumbstick, TEXT("Crouch") },
		{ EKeys::Gamepad_LeftShoulder, TEXT("Climb / menu tabs") }, { EKeys::Gamepad_RightShoulder, TEXT("Finisher / menu tabs") },
		{ EKeys::Gamepad_DPad_Left, TEXT("Weapons") }, { EKeys::Gamepad_DPad_Right, TEXT("Weapons") }, { EKeys::Gamepad_DPad_Down, TEXT("Weapons") },
	};
	for (const FFixed& F : Fixed)
	{
		if (F.Key == Key) { if (OutUsedBy) { *OutUsedBy = F.What; } return true; }
	}
	return false;
}

bool FEdenBindingSet::IsKeyAllowedForDevice(const FKey& Key, EEdenInputDevice Device)
{
	if (!Key.IsValid() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D() || Key.IsTouch() || Key.IsGesture()) { return false; }
	const FString N = Key.GetFName().ToString();
	if (N.Contains(TEXT("Stick_")) || N.StartsWith(TEXT("MouseScroll")) || N.StartsWith(TEXT("MouseWheel"))) { return false; }
	return Device == EEdenInputDevice::Gamepad ? Key.IsGamepadKey() : !Key.IsGamepadKey();
}

FString FEdenBindingSet::BadgeText(const FKey& Key)
{
	if (!Key.IsValid()) { return TEXT("-"); }
	static const TMap<FName, FString> Names = {
		{ EKeys::Gamepad_FaceButton_Bottom.GetFName(), TEXT("A") }, { EKeys::Gamepad_FaceButton_Right.GetFName(), TEXT("B") },
		{ EKeys::Gamepad_FaceButton_Left.GetFName(), TEXT("X") },   { EKeys::Gamepad_FaceButton_Top.GetFName(), TEXT("Y") },
		{ EKeys::Gamepad_LeftShoulder.GetFName(), TEXT("LB") },     { EKeys::Gamepad_RightShoulder.GetFName(), TEXT("RB") },
		{ EKeys::Gamepad_LeftTrigger.GetFName(), TEXT("LT") },      { EKeys::Gamepad_RightTrigger.GetFName(), TEXT("RT") },
		{ EKeys::Gamepad_LeftThumbstick.GetFName(), TEXT("L3") },   { EKeys::Gamepad_RightThumbstick.GetFName(), TEXT("R3") },
		{ EKeys::Gamepad_DPad_Up.GetFName(), TEXT("D-UP") },        { EKeys::Gamepad_DPad_Down.GetFName(), TEXT("D-DN") },
		{ EKeys::Gamepad_DPad_Left.GetFName(), TEXT("D-LT") },      { EKeys::Gamepad_DPad_Right.GetFName(), TEXT("D-RT") },
		{ EKeys::Gamepad_Special_Right.GetFName(), TEXT("START") }, { EKeys::Gamepad_Special_Left.GetFName(), TEXT("VIEW") },
		{ EKeys::Zero.GetFName(), TEXT("0") }, { EKeys::One.GetFName(), TEXT("1") }, { EKeys::Two.GetFName(), TEXT("2") },
		{ EKeys::Three.GetFName(), TEXT("3") }, { EKeys::Four.GetFName(), TEXT("4") }, { EKeys::Five.GetFName(), TEXT("5") },
		{ EKeys::Six.GetFName(), TEXT("6") }, { EKeys::Seven.GetFName(), TEXT("7") }, { EKeys::Eight.GetFName(), TEXT("8") },
		{ EKeys::Nine.GetFName(), TEXT("9") },
		{ EKeys::SpaceBar.GetFName(), TEXT("SPACE") }, { EKeys::LeftShift.GetFName(), TEXT("SHIFT") }, { EKeys::RightShift.GetFName(), TEXT("R-SHIFT") },
		{ EKeys::LeftControl.GetFName(), TEXT("CTRL") }, { EKeys::RightControl.GetFName(), TEXT("R-CTRL") },
		{ EKeys::LeftAlt.GetFName(), TEXT("ALT") }, { EKeys::RightAlt.GetFName(), TEXT("R-ALT") },
		{ EKeys::LeftCommand.GetFName(), TEXT("CMD") }, { EKeys::RightCommand.GetFName(), TEXT("R-CMD") },
		{ EKeys::Escape.GetFName(), TEXT("ESC") }, { EKeys::Enter.GetFName(), TEXT("ENTER") }, { EKeys::BackSpace.GetFName(), TEXT("BKSP") },
		{ EKeys::CapsLock.GetFName(), TEXT("CAPS") }, { EKeys::Tab.GetFName(), TEXT("TAB") },
		{ EKeys::LeftMouseButton.GetFName(), TEXT("LMB") }, { EKeys::RightMouseButton.GetFName(), TEXT("RMB") },
		{ EKeys::MiddleMouseButton.GetFName(), TEXT("MMB") }, { EKeys::ThumbMouseButton.GetFName(), TEXT("M4") }, { EKeys::ThumbMouseButton2.GetFName(), TEXT("M5") },
		{ EKeys::Up.GetFName(), TEXT("UP") }, { EKeys::Down.GetFName(), TEXT("DOWN") }, { EKeys::Left.GetFName(), TEXT("LEFT") }, { EKeys::Right.GetFName(), TEXT("RIGHT") },
	};
	if (const FString* S = Names.Find(Key.GetFName())) { return *S; }
	FString S = Key.GetDisplayName(false).ToString().ToUpper();
	if (S.Len() > 6) { S = S.Left(6); }
	return S;
}

FKey FEdenBindingSet::SlotKey(EEdenBarAction A, EEdenInputDevice D) const
{
	const FEdenBarActionDef& X = Def(A);
	if (D == EEdenInputDevice::Gamepad && X.SlotGamepad.IsValid()) { return X.SlotGamepad; }
	return X.SlotKeyboard;
}

bool FEdenBindingSet::FindByKey(const FKey& Key, EEdenBarAction& OutAction, EEdenInputDevice& OutDevice) const
{
	if (!Key.IsValid()) { return false; }
	for (int32 i = 0; i < NumActions; ++i)
	{
		if (Gamepad[i] == Key) { OutAction = (EEdenBarAction)i; OutDevice = EEdenInputDevice::Gamepad; return true; }
		if (Keyboard[i] == Key) { OutAction = (EEdenBarAction)i; OutDevice = EEdenInputDevice::KeyboardMouse; return true; }
	}
	return false;
}

EEdenRebindResult FEdenBindingSet::Rebind(EEdenBarAction A, EEdenInputDevice D, const FKey& NewKey, EEdenBarAction* OutSwappedWith, FString* OutMessage)
{
	const FString ActionName = Def(A).DisplayName.ToString();
	if (!IsKeyAllowedForDevice(NewKey, D))
	{
		if (OutMessage) { *OutMessage = FString::Printf(TEXT("%s can't go on the %s column."), *BadgeText(NewKey), D == EEdenInputDevice::Gamepad ? TEXT("controller") : TEXT("keyboard")); }
		return EEdenRebindResult::RefusedDevice;
	}
	FKey& Slot = GetMutable(A, D);
	if (Slot == NewKey)
	{
		if (OutMessage) { *OutMessage = FString::Printf(TEXT("%s is already on %s."), *ActionName, *BadgeText(NewKey)); }
		return EEdenRebindResult::Unchanged;
	}
	FString UsedBy;
	if (IsFixedKey(NewKey, &UsedBy))
	{
		if (OutMessage) { *OutMessage = FString::Printf(TEXT("%s is used by %s, which can't be moved. Pick another."), *BadgeText(NewKey), *UsedBy); }
		return EEdenRebindResult::RefusedFixed;
	}
	EEdenBarAction Other; EEdenInputDevice OtherDev;
	if (FindByKey(NewKey, Other, OtherDev))
	{
		const FKey Old = Slot;
		GetMutable(Other, OtherDev) = Old;
		Slot = NewKey;
		if (OutSwappedWith) { *OutSwappedWith = Other; }
		if (OutMessage) { *OutMessage = FString::Printf(TEXT("%s is now %s. Swapped: %s is now %s."), *ActionName, *BadgeText(NewKey), *Def(Other).DisplayName.ToString(), *BadgeText(Old)); }
		return EEdenRebindResult::Swapped;
	}
	Slot = NewKey;
	if (OutMessage) { *OutMessage = FString::Printf(TEXT("%s is now %s."), *ActionName, *BadgeText(NewKey)); }
	return EEdenRebindResult::Ok;
}

TArray<FString> FEdenBindingSet::Validate() const
{
	TArray<FString> Problems;
	TMap<FKey, FString> Seen;
	for (int32 i = 0; i < NumActions; ++i)
	{
		const FString Name = Defs()[i].Id.ToString();
		for (int32 d = 0; d < 2; ++d)
		{
			const EEdenInputDevice Dev = d == 0 ? EEdenInputDevice::Gamepad : EEdenInputDevice::KeyboardMouse;
			const FKey& K = Get((EEdenBarAction)i, Dev);
			const FString Where = FString::Printf(TEXT("%s/%s"), *Name, d == 0 ? TEXT("pad") : TEXT("kb"));
			if (!K.IsValid()) { Problems.Add(Where + TEXT(" unbound")); continue; }
			if (!IsKeyAllowedForDevice(K, Dev)) { Problems.Add(Where + TEXT(" wrong device: ") + K.ToString()); }
			FString UsedBy;
			if (IsFixedKey(K, &UsedBy)) { Problems.Add(Where + TEXT(" on fixed key ") + K.ToString() + TEXT(" (") + UsedBy + TEXT(")")); }
			if (const FString* Prev = Seen.Find(K)) { Problems.Add(Where + TEXT(" duplicates ") + *Prev + TEXT(" on ") + K.ToString()); }
			else { Seen.Add(K, Where); }
		}
	}
	return Problems;
}

void FEdenBindingSet::BuildRoutes(TMap<FKey, FKey>& OutRemap, TSet<FKey>& OutSwallow) const
{
	OutRemap.Reset(); OutSwallow.Reset();
	TSet<FKey> AllSlots, Pass;
	for (const FEdenBarActionDef& X : Defs())
	{
		if (X.SlotGamepad.IsValid()) { AllSlots.Add(X.SlotGamepad); }
		if (X.SlotKeyboard.IsValid()) { AllSlots.Add(X.SlotKeyboard); }
	}
	for (int32 i = 0; i < NumActions; ++i)
	{
		for (int32 d = 0; d < 2; ++d)
		{
			const EEdenInputDevice Dev = d == 0 ? EEdenInputDevice::Gamepad : EEdenInputDevice::KeyboardMouse;
			const FKey& P = Get((EEdenBarAction)i, Dev);
			if (!P.IsValid()) { continue; }
			const FKey T = SlotKey((EEdenBarAction)i, Dev);
			if (P == T) { Pass.Add(P); } else { OutRemap.Add(P, T); }
		}
	}
	for (const FKey& S : AllSlots)
	{
		if (!Pass.Contains(S) && !OutRemap.Contains(S)) { OutSwallow.Add(S); }
	}
}

bool FEdenBindingSet::operator==(const FEdenBindingSet& O) const
{
	for (int32 i = 0; i < NumActions; ++i)
	{
		if (Gamepad[i] != O.Gamepad[i] || Keyboard[i] != O.Keyboard[i]) { return false; }
	}
	return true;
}

FString FEdenBindingSet::Describe() const
{
	FString S;
	for (int32 i = 0; i < NumActions; ++i)
	{
		S += FString::Printf(TEXT("%s=%s/%s "), *Defs()[i].Id.ToString(), *Gamepad[i].ToString(), *Keyboard[i].ToString());
	}
	return S;
}

// ---------------------------------------------------------------- save

bool UEdenInputBindingsSave::SaveSet(const FEdenBindingSet& Set, const FString& Slot)
{
	UEdenInputBindingsSave* Save = Cast<UEdenInputBindingsSave>(UGameplayStatics::CreateSaveGameObject(UEdenInputBindingsSave::StaticClass()));
	if (!Save) { return false; }
	for (const FEdenBarActionDef& X : FEdenBindingSet::Defs())
	{
		Save->Gamepad.Add(X.Id, Set.Gamepad[(int32)X.Action]);
		Save->Keyboard.Add(X.Id, Set.Keyboard[(int32)X.Action]);
	}
	return UGameplayStatics::SaveGameToSlot(Save, Slot, 0);
}

bool UEdenInputBindingsSave::LoadSet(FEdenBindingSet& OutSet, const FString& Slot, FString* OutLog)
{
	OutSet = FEdenBindingSet::Defaults();
	if (!UGameplayStatics::DoesSaveGameExist(Slot, 0)) { if (OutLog) { *OutLog = TEXT("no save, defaults"); } return false; }
	UEdenInputBindingsSave* Save = Cast<UEdenInputBindingsSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	if (!Save) { if (OutLog) { *OutLog = TEXT("save unreadable, defaults"); } return false; }
	FEdenBindingSet Loaded = FEdenBindingSet::Defaults();
	for (const FEdenBarActionDef& X : FEdenBindingSet::Defs())
	{
		if (const FKey* K = Save->Gamepad.Find(X.Id)) { if (K->IsValid()) { Loaded.Gamepad[(int32)X.Action] = *K; } }
		if (const FKey* K = Save->Keyboard.Find(X.Id)) { if (K->IsValid()) { Loaded.Keyboard[(int32)X.Action] = *K; } }
	}
	const TArray<FString> Problems = Loaded.Validate();
	if (Problems.Num() > 0)
	{
		if (OutLog) { *OutLog = TEXT("save invalid (") + FString::Join(Problems, TEXT("; ")) + TEXT("), defaults"); }
		return false;
	}
	OutSet = Loaded;
	if (OutLog) { *OutLog = TEXT("loaded ") + Loaded.Describe(); }
	return true;
}

// ---------------------------------------------------------------- subsystem

void UEdenInputBindingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Log;
	UEdenInputBindingsSave::LoadSet(Bindings, SlotName, &Log);
	UE_LOG(LogEdenInput, Log, TEXT("EdenInput: bindings %s"), *Log);
	if (FSlateApplication::IsInitialized() && FSlateApplication::Get().IsGamepadAttached()) { LastDevice = EEdenInputDevice::Gamepad; }
	FString Forced;
	if (FParse::Value(FCommandLine::Get(), TEXT("EdenInputDevice="), Forced))
	{
		ForceDevice(Forced.StartsWith(TEXT("Key"), ESearchCase::IgnoreCase) ? EEdenInputDevice::KeyboardMouse : EEdenInputDevice::Gamepad, true);
	}
	Apply(false);
}

void UEdenInputBindingsSubsystem::Apply(bool bSave)
{
	Bindings.BuildRoutes(Remap, Swallow);
	if (bSave)
	{
		const bool bOk = UEdenInputBindingsSave::SaveSet(Bindings, SlotName);
		UE_LOG(LogEdenInput, Log, TEXT("EdenInput: saved=%d %s"), bOk ? 1 : 0, *Bindings.Describe());
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (APlayerController* PC = GI->GetFirstLocalPlayerController()) { PC->FlushPressedKeys(); }
	}
	OnBindingsChanged.Broadcast();
}

EEdenRebindResult UEdenInputBindingsSubsystem::Rebind(EEdenBarAction A, EEdenInputDevice D, const FKey& NewKey, FString* OutMessage)
{
	FString Msg;
	const EEdenRebindResult R = Bindings.Rebind(A, D, NewKey, nullptr, &Msg);
	UE_LOG(LogEdenInput, Log, TEXT("EdenInput: rebind %s %s -> %s : %d %s"), *FEdenBindingSet::Def(A).Id.ToString(),
		D == EEdenInputDevice::Gamepad ? TEXT("pad") : TEXT("kb"), *NewKey.ToString(), (int32)R, *Msg);
	if (R == EEdenRebindResult::Ok || R == EEdenRebindResult::Swapped) { Apply(true); }
	if (OutMessage) { *OutMessage = Msg; }
	return R;
}

void UEdenInputBindingsSubsystem::ResetToDefaults()
{
	Bindings = FEdenBindingSet::Defaults();
	UE_LOG(LogEdenInput, Log, TEXT("EdenInput: reset to defaults"));
	Apply(true);
}

EEdenKeyRoute UEdenInputBindingsSubsystem::RouteKey(const FKey& Physical, FKey& OutKey) const
{
	OutKey = Physical;
	if (bCaptureActive) { return EEdenKeyRoute::Pass; }
	if (const FKey* T = Remap.Find(Physical)) { OutKey = *T; return EEdenKeyRoute::Remap; }
	if (Swallow.Contains(Physical)) { return EEdenKeyRoute::Swallow; }
	return EEdenKeyRoute::Pass;
}

void UEdenInputBindingsSubsystem::SetDevice(EEdenInputDevice D)
{
	if (bDeviceLocked || D == LastDevice) { return; }
	LastDevice = D;
	OnDeviceChanged.Broadcast(D);
}

void UEdenInputBindingsSubsystem::ForceDevice(EEdenInputDevice D, bool bLock)
{
	bDeviceLocked = false;
	SetDevice(D);
	if (LastDevice != D) { LastDevice = D; OnDeviceChanged.Broadcast(D); }
	bDeviceLocked = bLock;
}

void UEdenInputBindingsSubsystem::NoteKeyInput(const FKey& Key, EInputEvent Event)
{
	if (!Key.IsValid() || Key.IsTouch()) { return; }
	if (Event == IE_Pressed || Event == IE_DoubleClick)
	{
		SetDevice(Key.IsGamepadKey() ? EEdenInputDevice::Gamepad : EEdenInputDevice::KeyboardMouse);
		EEdenBarAction A; EEdenInputDevice D;
		if (!bCaptureActive && Bindings.FindByKey(Key, A, D)) { OnActionPressed.Broadcast(A); }
	}
}

void UEdenInputBindingsSubsystem::NoteAxisInput(const FKey& Key, float Value)
{
	if (Key.IsGamepadKey()) { if (FMath::Abs(Value) > 0.35f) { SetDevice(EEdenInputDevice::Gamepad); } }
	else if (Key.IsMouseButton() || Key == EKeys::MouseX || Key == EKeys::MouseY) { if (FMath::Abs(Value) > 4.f) { SetDevice(EEdenInputDevice::KeyboardMouse); } }
}

void UEdenInputBindingsSubsystem::TapAction(EEdenBarAction A)
{
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (!PC) { return; }
	const FKey Key = Bindings.SlotKey(A, EEdenInputDevice::KeyboardMouse);
	UE_LOG(LogEdenInput, Log, TEXT("EdenInput: tap %s via slot key %s"), *FEdenBindingSet::Def(A).Id.ToString(), *Key.ToString());
	OnActionPressed.Broadcast(A);
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
	TWeakObjectPtr<APlayerController> WeakPC = PC;
	FTimerHandle H;
	PC->GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(PC, [WeakPC, Key]()
	{
		if (WeakPC.IsValid()) { WeakPC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f)); }
	}), 0.1f, false);
}
