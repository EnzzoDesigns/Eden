#include "Input/EdenGameViewportClient.h"

#include "Engine/GameInstance.h"
#include "Input/EdenInputBindings.h"
#include "InputKeyEventArgs.h"

UEdenInputBindingsSubsystem* UEdenGameViewportClient::GetBindings() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UEdenInputBindingsSubsystem>() : nullptr;
}

bool UEdenGameViewportClient::InputKey(const FInputKeyEventArgs& EventArgs)
{
	UEdenInputBindingsSubsystem* B = GetBindings();
	if (!B || EventArgs.bIsTouchEvent || EventArgs.IsSimulatedInput()) { return Super::InputKey(EventArgs); }
	B->NoteKeyInput(EventArgs.Key, EventArgs.Event);
	FKey Out;
	switch (B->RouteKey(EventArgs.Key, Out))
	{
	case EEdenKeyRoute::Swallow:
		return true;
	case EEdenKeyRoute::Remap:
	{
		FInputKeyEventArgs Copy = EventArgs;
		Copy.Key = Out;
		return Super::InputKey(Copy);
	}
	default:
		return Super::InputKey(EventArgs);
	}
}

bool UEdenGameViewportClient::InputAxis(const FInputKeyEventArgs& EventArgs)
{
	if (UEdenInputBindingsSubsystem* B = GetBindings())
	{
		B->NoteAxisInput(EventArgs.Key, EventArgs.AmountDepressed);
		// A trigger whose digital slot was moved away must not keep driving the analog shot/aim checks either.
		if (!B->IsCaptureActive())
		{
			if (EventArgs.Key == EKeys::Gamepad_RightTriggerAxis && B->IsSwallowed(EKeys::Gamepad_RightTrigger)) { return true; }
			if (EventArgs.Key == EKeys::Gamepad_LeftTriggerAxis && B->IsSwallowed(EKeys::Gamepad_LeftTrigger)) { return true; }
		}
	}
	return Super::InputAxis(EventArgs);
}
