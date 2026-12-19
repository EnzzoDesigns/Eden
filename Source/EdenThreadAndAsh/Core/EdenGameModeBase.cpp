#include "Core/EdenGameModeBase.h"
#include "Characters/EdenPlayerCharacter.h"

AEdenGameModeBase::AEdenGameModeBase()
{
	DefaultPawnClass = AEdenPlayerCharacter::StaticClass();
}
