// Remappable bindings for the 7 round ability buttons (Bow, Volley, Pierce, Dash, Ward, Vessel, Menu).
// How remapping works: every action owns a "slot key" per device = the key the existing game logic (BP_EdenHUD key polls,
// IMC_Default, BP_EdenPlayerCharacter) already reacts to. UEdenGameViewportClient rewrites a pressed key that is bound to an action
// into that action's slot key before the PlayerController sees it, and swallows a slot key whose action was moved elsewhere.
// So nothing in the Blueprints or the input assets changes, and a slot key keeps every role it had (e.g. E = Pierce + Interact).
// Bindings are saved with a USaveGame (slot "EdenInputBindings"). No .uasset is touched.
#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EdenInputBindings.generated.h"

UENUM(BlueprintType)
enum class EEdenBarAction : uint8
{
	Bow, Volley, Pierce, Dash, Ward, Vessel, Menu,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EEdenInputDevice : uint8
{
	Gamepad,
	KeyboardMouse
};

enum class EEdenRebindResult : uint8
{
	Ok,             // assigned
	Swapped,        // the key belonged to another action; that action got this action's old key
	Unchanged,      // already bound to that key
	RefusedFixed,   // the key belongs to a control that is not remappable (move, aim, jump, weapons...)
	RefusedDevice   // a keyboard key on the gamepad column or the other way round, or an analog axis
};

enum class EEdenKeyRoute : uint8 { Pass, Remap, Swallow };

struct EDENTHREADANDASH_API FEdenBarActionDef
{
	EEdenBarAction Action = EEdenBarAction::Bow;
	FName Id;
	FText DisplayName;
	FKey SlotGamepad;    // what the game already listens to on the pad (falls back to SlotKeyboard when invalid)
	FKey SlotKeyboard;   // what the game already listens to on the keyboard
	FKey DefaultGamepad;
	FKey DefaultKeyboard;
};

/** Plain data + rules, no world needed (used by the subsystem, the widgets and the Eden.Input tests). */
struct EDENTHREADANDASH_API FEdenBindingSet
{
	static constexpr int32 NumActions = (int32)EEdenBarAction::Count;
	FKey Gamepad[NumActions];
	FKey Keyboard[NumActions];

	static const TArray<FEdenBarActionDef>& Defs();
	static const FEdenBarActionDef& Def(EEdenBarAction A) { return Defs()[(int32)A]; }
	static FEdenBindingSet Defaults();
	static bool FindAction(FName Id, EEdenBarAction& Out);

	/** Keys owned by controls that stay fixed (move, look, jump, aim, sprint, crouch, climb, weapons, minimap zoom...). */
	static bool IsFixedKey(const FKey& Key, FString* OutUsedBy = nullptr);
	static bool IsKeyAllowedForDevice(const FKey& Key, EEdenInputDevice Device);
	/** Short badge text: X, Y, B, RT, D-UP, START, 1, Q, SHIFT, MMB... */
	static FString BadgeText(const FKey& Key);

	const FKey& Get(EEdenBarAction A, EEdenInputDevice D) const { return D == EEdenInputDevice::Gamepad ? Gamepad[(int32)A] : Keyboard[(int32)A]; }
	FKey& GetMutable(EEdenBarAction A, EEdenInputDevice D) { return D == EEdenInputDevice::Gamepad ? Gamepad[(int32)A] : Keyboard[(int32)A]; }
	FKey SlotKey(EEdenBarAction A, EEdenInputDevice D) const;
	/** Which action (if any) is bound to Key. */
	bool FindByKey(const FKey& Key, EEdenBarAction& OutAction, EEdenInputDevice& OutDevice) const;

	EEdenRebindResult Rebind(EEdenBarAction A, EEdenInputDevice D, const FKey& NewKey, EEdenBarAction* OutSwappedWith = nullptr, FString* OutMessage = nullptr);

	/** Problems (duplicate key, wrong device, fixed key, empty). Empty array = valid. */
	TArray<FString> Validate() const;

	/** Remap: physical key -> slot key. Swallow: slot keys whose action moved and nothing else claims them. */
	void BuildRoutes(TMap<FKey, FKey>& OutRemap, TSet<FKey>& OutSwallow) const;

	bool operator==(const FEdenBindingSet& O) const;
	bool operator!=(const FEdenBindingSet& O) const { return !(*this == O); }
	FString Describe() const;
};

UCLASS()
class EDENTHREADANDASH_API UEdenInputBindingsSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Version = 1;
	UPROPERTY() TMap<FName, FKey> Gamepad;
	UPROPERTY() TMap<FName, FKey> Keyboard;

	static const TCHAR* DefaultSlot() { return TEXT("EdenInputBindings"); }
	static bool SaveSet(const FEdenBindingSet& Set, const FString& Slot);
	/** Loads over defaults; entries that are invalid are dropped. Returns false (and leaves defaults) when there is no save or it fails validation. */
	static bool LoadSet(FEdenBindingSet& OutSet, const FString& Slot, FString* OutLog = nullptr);
};

DECLARE_MULTICAST_DELEGATE(FEdenBindingsChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FEdenInputDeviceChanged, EEdenInputDevice);
DECLARE_MULTICAST_DELEGATE_OneParam(FEdenBarActionPressed, EEdenBarAction);

UCLASS()
class EDENTHREADANDASH_API UEdenInputBindingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const FEdenBindingSet& GetBindings() const { return Bindings; }
	EEdenRebindResult Rebind(EEdenBarAction A, EEdenInputDevice D, const FKey& NewKey, FString* OutMessage = nullptr);
	void ResetToDefaults();

	/** Called by the viewport client for every key event. */
	EEdenKeyRoute RouteKey(const FKey& Physical, FKey& OutKey) const;
	bool IsSwallowed(const FKey& Key) const { return Swallow.Contains(Key); }

	/** Last device used (badges switch between pad glyphs and keyboard keys). */
	EEdenInputDevice GetLastDevice() const { return LastDevice; }
	void NoteKeyInput(const FKey& Key, EInputEvent Event);
	void NoteAxisInput(const FKey& Key, float Value);
	void ForceDevice(EEdenInputDevice D, bool bLock);

	/** While the Controls page waits for a key, the viewport passes everything through untouched. */
	void SetCaptureActive(bool b) { bCaptureActive = b; }
	bool IsCaptureActive() const { return bCaptureActive; }

	/** Mouse click on a round button: tap the action's slot key through the local player controller. */
	void TapAction(EEdenBarAction A);

	FEdenBindingsChanged OnBindingsChanged;
	FEdenInputDeviceChanged OnDeviceChanged;
	FEdenBarActionPressed OnActionPressed;

	FString SlotName = UEdenInputBindingsSave::DefaultSlot();

private:
	void Apply(bool bSave);
	void SetDevice(EEdenInputDevice D);
	FEdenBindingSet Bindings;
	TMap<FKey, FKey> Remap;
	TSet<FKey> Swallow;
	EEdenInputDevice LastDevice = EEdenInputDevice::KeyboardMouse;
	bool bDeviceLocked = false;
	bool bCaptureActive = false;
};
