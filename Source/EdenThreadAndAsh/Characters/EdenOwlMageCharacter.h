// Placeholder Owl Mage hero character: owns Enzzo Magic Lab gameplay (Magic Stance active by default, no bow).
// Subclasses AEdenPlayerCharacter so it inherits World Partition streaming, camera, movement, stamina, and input assets.
// Replace the placeholder meshes / SkeletalMesh when final Owl Mage art & AnimBP are ready.
#pragma once

#include "CoreMinimal.h"
#include "Characters/EdenPlayerCharacter.h"
#include "EdenOwlMageCharacter.generated.h"

class UStaticMeshComponent;

UCLASS()
class EDENTHREADANDASH_API AEdenOwlMageCharacter : public AEdenPlayerCharacter
{
	GENERATED_BODY()

public:
	AEdenOwlMageCharacter();

	/** Copies Enhanced Input assets from the Deer Archer BP so the Owl Mage works immediately without extra .uasset wiring. */
	void CopyInputAssetsFrom(const AEdenPlayerCharacter* SourceHero);

protected:
	virtual void BeginPlay() override;

	/** Removable low-poly placeholder visual until the real Owl Mage SkeletalMesh is assigned. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderHead;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderStaff;
};
