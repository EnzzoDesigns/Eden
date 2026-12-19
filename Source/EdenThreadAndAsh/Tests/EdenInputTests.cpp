// Automation tests for the remappable ability buttons. Run (editor closed, headless):
//   UnrealEditor-Cmd <uproject> -ExecCmds="Automation RunTests Eden.Input" -TestExit="Automation Test Queue Empty" -nullrhi -unattended -nosplash -nopause -stdout
// Pure data tests (no world): defaults, conflict rules, routing, save + reload, badge text.
#include "Misc/AutomationTest.h"
#include "Input/EdenInputBindings.h"
#include "Kismet/GameplayStatics.h"
#include "UI/EdenAbilityBarWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

// 1. defaults: complete, unique, valid, protected controls untouched, routes are identity except View->5 (Ward)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenInputDefaultsTest, "Eden.Input.DefaultsConflictFree", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenInputDefaultsTest::RunTest(const FString& Parameters)
{
	const FEdenBindingSet D = FEdenBindingSet::Defaults();
	TestEqual(TEXT("7 actions"), FEdenBindingSet::Defs().Num(), 7);
	const TArray<FString> Problems = D.Validate();
	TestEqual(TEXT("defaults validate: ") + FString::Join(Problems, TEXT("; ")), Problems.Num(), 0);
	for (int32 i = 0; i < FEdenBindingSet::NumActions; ++i)
	{
		TestTrue(FString::Printf(TEXT("action %d pad key is a pad key"), i), D.Gamepad[i].IsGamepadKey());
		TestFalse(FString::Printf(TEXT("action %d kb key is not a pad key"), i), D.Keyboard[i].IsGamepadKey());
	}
	// Game Director: LT aim, RT shoot, L3/Shift sprint, Start/M menu, D-pad weapons keep their current defaults.
	TestTrue(TEXT("Bow (= shoot) on RT"), (D.Get(EEdenBarAction::Bow, EEdenInputDevice::Gamepad)) == EKeys::Gamepad_RightTrigger);
	TestTrue(TEXT("Menu on Start"), (D.Get(EEdenBarAction::Menu, EEdenInputDevice::Gamepad)) == EKeys::Gamepad_Special_Right);
	TestTrue(TEXT("Menu on M"), (D.Get(EEdenBarAction::Menu, EEdenInputDevice::KeyboardMouse)) == EKeys::M);
	TestTrue(TEXT("Vessel keeps D-Pad Up"), (D.Get(EEdenBarAction::Vessel, EEdenInputDevice::Gamepad)) == EKeys::Gamepad_DPad_Up);
	EEdenBarAction A; EEdenInputDevice Dev;
	for (const FKey& K : { EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_LeftThumbstick, EKeys::LeftShift, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_FaceButton_Bottom, EKeys::W, EKeys::SpaceBar })
	{
		TestFalse(TEXT("protected key not used by an ability: ") + K.ToString(), D.FindByKey(K, A, Dev));
		TestTrue(TEXT("protected key refused: ") + K.ToString(), FEdenBindingSet::IsFixedKey(K));
	}
	TMap<FKey, FKey> Remap; TSet<FKey> Swallow;
	D.BuildRoutes(Remap, Swallow);
	TestEqual(TEXT("defaults: one route"), Remap.Num(), 1);
	TestTrue(TEXT("defaults: View -> Five (Ward)"), (Remap.FindRef(EKeys::Gamepad_Special_Left)) == EKeys::Five);
	TestEqual(TEXT("defaults: nothing swallowed"), Swallow.Num(), 0);
	return true;
}

// 2. rebind, swap, refuse, route, save, reload, reset
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenInputRebindTest, "Eden.Input.RebindSaveReload", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenInputRebindTest::RunTest(const FString& Parameters)
{
	FEdenBindingSet S = FEdenBindingSet::Defaults();
	EEdenBarAction Swapped = EEdenBarAction::Count;
	FString Msg;

	TestEqual(TEXT("Volley kb -> G ok"), (int32)S.Rebind(EEdenBarAction::Volley, EEdenInputDevice::KeyboardMouse, EKeys::G, nullptr, &Msg), (int32)EEdenRebindResult::Ok);
	TestTrue(TEXT("Volley kb is G"), (S.Get(EEdenBarAction::Volley, EEdenInputDevice::KeyboardMouse)) == EKeys::G);

	TestEqual(TEXT("Pierce pad -> X swaps"), (int32)S.Rebind(EEdenBarAction::Pierce, EEdenInputDevice::Gamepad, EKeys::Gamepad_FaceButton_Left, &Swapped, &Msg), (int32)EEdenRebindResult::Swapped);
	TestEqual(TEXT("swapped with Volley"), (int32)Swapped, (int32)EEdenBarAction::Volley);
	TestTrue(TEXT("Volley pad now Y"), (S.Get(EEdenBarAction::Volley, EEdenInputDevice::Gamepad)) == EKeys::Gamepad_FaceButton_Top);
	TestTrue(TEXT("swap message names both: ") + Msg, Msg.Contains(TEXT("Pierce")) && Msg.Contains(TEXT("Volley")));

	TestEqual(TEXT("W refused (Move)"), (int32)S.Rebind(EEdenBarAction::Ward, EEdenInputDevice::KeyboardMouse, EKeys::W, nullptr, &Msg), (int32)EEdenRebindResult::RefusedFixed);
	TestEqual(TEXT("LT refused (Aim)"), (int32)S.Rebind(EEdenBarAction::Ward, EEdenInputDevice::Gamepad, EKeys::Gamepad_LeftTrigger), (int32)EEdenRebindResult::RefusedFixed);
	TestEqual(TEXT("keyboard key on pad column refused"), (int32)S.Rebind(EEdenBarAction::Ward, EEdenInputDevice::Gamepad, EKeys::G), (int32)EEdenRebindResult::RefusedDevice);
	TestEqual(TEXT("axis refused"), (int32)S.Rebind(EEdenBarAction::Ward, EEdenInputDevice::Gamepad, EKeys::Gamepad_LeftX), (int32)EEdenRebindResult::RefusedDevice);
	TestEqual(TEXT("same key unchanged"), (int32)S.Rebind(EEdenBarAction::Dash, EEdenInputDevice::Gamepad, EKeys::Gamepad_FaceButton_Right), (int32)EEdenRebindResult::Unchanged);
	TestEqual(TEXT("after rebinds still valid"), S.Validate().Num(), 0);

	// routing: G acts as Q (Volley slot), the old Q is swallowed; X acts as Y (Pierce slot) and Y as X (Volley slot)
	TMap<FKey, FKey> Remap; TSet<FKey> Swallow;
	S.BuildRoutes(Remap, Swallow);
	TestTrue(TEXT("G -> Q"), (Remap.FindRef(EKeys::G)) == EKeys::Q);
	TestTrue(TEXT("Q swallowed"), Swallow.Contains(EKeys::Q));
	TestTrue(TEXT("X -> Y"), (Remap.FindRef(EKeys::Gamepad_FaceButton_Left)) == EKeys::Gamepad_FaceButton_Top);
	TestTrue(TEXT("Y -> X"), (Remap.FindRef(EKeys::Gamepad_FaceButton_Top)) == EKeys::Gamepad_FaceButton_Left);
	TestFalse(TEXT("X not swallowed"), Swallow.Contains(EKeys::Gamepad_FaceButton_Left));

	// save + reload
	const FString Slot = TEXT("EdenInputBindings_AutomationTest");
	TestTrue(TEXT("save"), UEdenInputBindingsSave::SaveSet(S, Slot));
	FEdenBindingSet L; FString Log;
	TestTrue(TEXT("load: ") + Log, UEdenInputBindingsSave::LoadSet(L, Slot, &Log));
	TestTrue(TEXT("reloaded == saved: ") + L.Describe(), L == S);

	// a broken save (duplicate key) falls back to defaults
	FEdenBindingSet Bad = S;
	Bad.Keyboard[(int32)EEdenBarAction::Ward] = EKeys::G;   // same as Volley
	TestTrue(TEXT("save bad"), UEdenInputBindingsSave::SaveSet(Bad, Slot));
	FEdenBindingSet L2;
	TestFalse(TEXT("bad save rejected"), UEdenInputBindingsSave::LoadSet(L2, Slot, &Log));
	TestTrue(TEXT("bad save -> defaults"), L2 == FEdenBindingSet::Defaults());
	UGameplayStatics::DeleteGameInSlot(Slot, 0);   // test-only slot

	S = FEdenBindingSet::Defaults();
	TestTrue(TEXT("reset == defaults"), S == FEdenBindingSet::Defaults());
	return true;
}

// 3. badge text follows bindings and device
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenInputBadgeTest, "Eden.Input.BadgeText", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenInputBadgeTest::RunTest(const FString& Parameters)
{
	const FEdenBindingSet D = FEdenBindingSet::Defaults();
	const TCHAR* Pad[] = { TEXT("RT"), TEXT("X"), TEXT("Y"), TEXT("B"), TEXT("VIEW"), TEXT("D-UP"), TEXT("START") };
	const TCHAR* Kb[]  = { TEXT("1"), TEXT("Q"), TEXT("E"), TEXT("C"), TEXT("5"), TEXT("F"), TEXT("M") };
	for (int32 i = 0; i < FEdenBindingSet::NumActions; ++i)
	{
		const EEdenBarAction A = (EEdenBarAction)i;
		TestEqual(FString::Printf(TEXT("pad badge %d"), i), UEdenAbilityBarWidget::BadgeFor(D, A, EEdenInputDevice::Gamepad), FString(Pad[i]));
		TestEqual(FString::Printf(TEXT("kb badge %d"), i), UEdenAbilityBarWidget::BadgeFor(D, A, EEdenInputDevice::KeyboardMouse), FString(Kb[i]));
	}
	FEdenBindingSet S = D;
	S.Rebind(EEdenBarAction::Vessel, EEdenInputDevice::KeyboardMouse, EKeys::MiddleMouseButton);
	TestEqual(TEXT("badge after rebind (MMB)"), UEdenAbilityBarWidget::BadgeFor(S, EEdenBarAction::Vessel, EEdenInputDevice::KeyboardMouse), FString(TEXT("MMB")));
	S.Rebind(EEdenBarAction::Bow, EEdenInputDevice::Gamepad, EKeys::Gamepad_FaceButton_Right);
	TestEqual(TEXT("Bow badge after swap"), UEdenAbilityBarWidget::BadgeFor(S, EEdenBarAction::Bow, EEdenInputDevice::Gamepad), FString(TEXT("B")));
	TestEqual(TEXT("Dash badge after swap"), UEdenAbilityBarWidget::BadgeFor(S, EEdenBarAction::Dash, EEdenInputDevice::Gamepad), FString(TEXT("RT")));
	TestEqual(TEXT("letter key"), FEdenBindingSet::BadgeText(EKeys::G), FString(TEXT("G")));
	return true;
}

#endif
