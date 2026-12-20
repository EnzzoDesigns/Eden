#include "Environment/EdenDestructionRegionVolume.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

AEdenDestructionRegionVolume::AEdenDestructionRegionVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("RegionBounds"));
	RootComponent = Bounds;
	Bounds->SetBoxExtent(FVector(1500.0f, 1500.0f, 800.0f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bounds->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Bounds->SetGenerateOverlapEvents(true);
}

bool AEdenDestructionRegionVolume::ContainsWorldPoint(const FVector& WorldPoint) const
{
	if (!Bounds) { return false; }
	const FVector Local = Bounds->GetComponentTransform().InverseTransformPosition(WorldPoint);
	const FVector Ext = Bounds->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Ext.X && FMath::Abs(Local.Y) <= Ext.Y && FMath::Abs(Local.Z) <= Ext.Z;
}

void AEdenDestructionRegionVolume::BeginPlay()
{
	Super::BeginPlay();

	if (Bounds)
	{
		Bounds->OnComponentEndOverlap.AddDynamic(this, &AEdenDestructionRegionVolume::HandleEndOverlap);
	}

	if (UWorld* World = GetWorld())
	{
		if (UEdenDestructionManagerSubsystem* Mgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
		{
			Mgr->RegisterVolume(this);
		}
	}
}

void AEdenDestructionRegionVolume::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UWorld* World = GetWorld())
	{
		if (UEdenDestructionManagerSubsystem* Mgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
		{
			Mgr->UnregisterVolume(this);
		}
	}
	Super::EndPlay(Reason);
}

void AEdenDestructionRegionVolume::HandleEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (ResetPolicy != EEdenDestructionResetPolicy::ResetOnLeave) { return; }
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		if (Pawn->IsPlayerControlled())
		{
			if (UWorld* World = GetWorld())
			{
				if (UEdenDestructionManagerSubsystem* Mgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
				{
					Mgr->ResetRegion(RegionId);
				}
			}
		}
	}
}
