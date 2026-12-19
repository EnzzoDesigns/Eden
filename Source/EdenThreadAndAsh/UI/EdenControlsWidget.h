// Controls page (opened from the pause menu's CONTROLS tab, which AEdenHUD adds at runtime, or the console command EdenControls).
// Lists the 7 ability actions with their controller and keyboard bindings. Click / press A on a slot, then press the new button or key.
// A key that already belongs to another action swaps with it; keys of fixed controls (move, aim, jump, weapons...) are refused
// with a message; Esc cancels (or wait 8 s). "Reset to defaults" restores the shipped table. Changes save immediately.
// Widget tree built in C++ (no WBP), like EdenLocationWidget.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Input/EdenInputBindings.h"
#include "EdenControlsWidget.generated.h"

class UButton;
class UTextBlock;
class UEdenControlsWidget;

UCLASS()
class EDENTHREADANDASH_API UEdenControlsCell : public UObject
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<UEdenControlsWidget> Owner;
	EEdenBarAction Action = EEdenBarAction::Bow;
	EEdenInputDevice Device = EEdenInputDevice::Gamepad;
	UPROPERTY() TObjectPtr<UButton> Button;
	UPROPERTY() TObjectPtr<UTextBlock> Label;
	UFUNCTION() void HandleClicked();
};

DECLARE_MULTICAST_DELEGATE(FEdenControlsClosed);

UCLASS()
class EDENTHREADANDASH_API UEdenControlsWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UEdenControlsWidget(const FObjectInitializer& ObjectInitializer);

	void BeginCapture(EEdenBarAction Action, EEdenInputDevice Device);
	void CancelCapture(const FString& Why);
	bool IsCapturing() const { return bCapturing; }
	/** Applies a key as if pressed during capture (also used by EdenRebind tests from the console). */
	void ApplyCapturedKey(const FKey& Key);
	void Refresh();
	void Close();
	UButton* GetFirstFocusTarget() const;

	FEdenControlsClosed OnClosed;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void BuildTree();
	UButton* MakeButton(const FString& Text, int32 FontSize, UTextBlock*& OutLabel);
	void SetStatus(const FString& S, bool bWarn);
	UFUNCTION() void HandleReset();
	UFUNCTION() void HandleBack();

	UPROPERTY(Transient) TArray<TObjectPtr<UEdenControlsCell>> Cells;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient) TObjectPtr<UButton> ResetButton;
	UPROPERTY(Transient) TObjectPtr<UButton> BackButton;
	TWeakObjectPtr<UEdenInputBindingsSubsystem> Bindings;
	bool bCapturing = false;
	EEdenBarAction CaptureAction = EEdenBarAction::Bow;
	EEdenInputDevice CaptureDevice = EEdenInputDevice::Gamepad;
	float CaptureTimeLeft = 0.f;
	float IgnoreInputFor = 0.f;
};
