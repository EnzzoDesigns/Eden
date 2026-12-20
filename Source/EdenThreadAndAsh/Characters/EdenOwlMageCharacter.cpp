#include "Characters/EdenOwlMageCharacter.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AEdenOwlMageCharacter::AEdenOwlMageCharacter()
{
	// Magic is reserved for the Owl Mage hero; face the crosshair for crisp third-person spell aiming.
	bCanUseMagic = true;
	bUseControllerRotationYaw = true;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = false;
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OwlPlaceholderBody"));
	PlaceholderBody->SetupAttachment(RootComponent);
	PlaceholderBody->SetRelativeLocation(FVector(0.f, 0.f, -15.f));
	PlaceholderBody->SetRelativeScale3D(FVector(0.65f, 0.65f, 1.35f));
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetReceivesDecals(false);
	if (ConeFinder.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(ConeFinder.Object);
	}

	PlaceholderHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OwlPlaceholderHead"));
	PlaceholderHead->SetupAttachment(RootComponent);
	PlaceholderHead->SetRelativeLocation(FVector(0.f, 0.f, 62.f));
	PlaceholderHead->SetRelativeScale3D(FVector(0.45f, 0.45f, 0.45f));
	PlaceholderHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderHead->SetReceivesDecals(false);
	if (SphereFinder.Succeeded())
	{
		PlaceholderHead->SetStaticMesh(SphereFinder.Object);
	}

	PlaceholderStaff = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OwlPlaceholderStaff"));
	PlaceholderStaff->SetupAttachment(RootComponent);
	PlaceholderStaff->SetRelativeLocation(FVector(28.f, 32.f, 10.f));
	PlaceholderStaff->SetRelativeScale3D(FVector(0.06f, 0.06f, 1.85f));
	PlaceholderStaff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderStaff->SetReceivesDecals(false);
	if (CylinderFinder.Succeeded())
	{
		PlaceholderStaff->SetStaticMesh(CylinderFinder.Object);
	}
}

void AEdenOwlMageCharacter::CopyInputAssetsFrom(const AEdenPlayerCharacter* SourceHero)
{
	if (!SourceHero)
	{
		return;
	}
	DefaultMappingContext = SourceHero->DefaultMappingContext;
	MoveAction            = SourceHero->MoveAction;
	LookAction            = SourceHero->LookAction;
	FireBowAction         = SourceHero->FireBowAction;
	DodgeAction           = SourceHero->DodgeAction;
	AbilityXAction        = SourceHero->AbilityXAction;
	AbilityYAction        = SourceHero->AbilityYAction;
	FinisherAction        = SourceHero->FinisherAction;
}

void AEdenOwlMageCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (bUseMannequinPlaceholder)
	{
		if (PlaceholderBody)  { PlaceholderBody->SetVisibility(false); }
		if (PlaceholderHead)  { PlaceholderHead->SetVisibility(false); }
		if (PlaceholderStaff) { PlaceholderStaff->SetVisibility(false); }
	}
	else
	{
		// Apply Enzzo Magic Lab mage palette to placeholder meshes (indigo robe, warm ivory head, gold/wood staff).
		auto Tint = [](UStaticMeshComponent* Comp, const FLinearColor& Color)
		{
			if (!Comp) { return; }
			if (UMaterialInstanceDynamic* Mat = Comp->CreateAndSetMaterialInstanceDynamic(0))
			{
				Mat->SetVectorParameterValue(TEXT("BaseColor"), Color);
				Mat->SetVectorParameterValue(TEXT("Color"), Color);
			}
		};
		Tint(PlaceholderBody, FLinearColor(0.24f, 0.16f, 0.47f, 1.0f));
		Tint(PlaceholderHead, FLinearColor(0.91f, 0.84f, 0.72f, 1.0f));
		Tint(PlaceholderStaff, FLinearColor(0.55f, 0.36f, 0.18f, 1.0f));
	}

	// Owl Mage enters Magic Stance automatically.
	if (MagicComponent)
	{
		MagicComponent->SetMagicStanceActive(true);
	}
}
