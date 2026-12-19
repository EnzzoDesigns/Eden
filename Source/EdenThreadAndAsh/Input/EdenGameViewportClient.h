// Game viewport client that applies the player's ability-button bindings (see Input/EdenInputBindings.h) before the
// PlayerController sees a key: a bound key is rewritten to its action's slot key, a slot key whose action moved is swallowed.
// Also tracks the last input device for the HUD badges. Hook-up: [/Script/Engine.Engine] GameViewportClientClassName in DefaultEngine.ini.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "EdenGameViewportClient.generated.h"

class UEdenInputBindingsSubsystem;

UCLASS()
class EDENTHREADANDASH_API UEdenGameViewportClient : public UGameViewportClient
{
	GENERATED_BODY()
public:
	virtual bool InputKey(const FInputKeyEventArgs& EventArgs) override;
	virtual bool InputAxis(const FInputKeyEventArgs& EventArgs) override;

private:
	UEdenInputBindingsSubsystem* GetBindings() const;
};
