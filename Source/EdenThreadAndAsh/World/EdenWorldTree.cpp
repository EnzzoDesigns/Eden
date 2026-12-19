#include "World/EdenWorldTree.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Characters/EdenPlayerCharacter.h"

AEdenWorldTree::AEdenWorldTree()
{
	PrimaryActorTick.bCanEverTick = true;

	TreeRoot = CreateDefaultSubobject<USceneComponent>(TEXT("TreeRoot"));
	RootComponent = TreeRoot;

	TreeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TreeMesh"));
	TreeMesh->SetupAttachment(RootComponent);
	TreeMesh->SetCollisionProfileName(TEXT("BlockAll"));

	HeartCoreLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeartCoreLight"));
	HeartCoreLight->SetupAttachment(RootComponent);
	HeartCoreLight->SetRelativeLocation(FVector(0.f, 0.f, 450.f)); // Trunk hollow center
	HeartCoreLight->SetLightColor(HeartGlowColor);
	HeartCoreLight->SetIntensity(BaseLightIntensity);
	HeartCoreLight->SetAttenuationRadius(1200.0f);
	HeartCoreLight->SetCastShadows(true);

	SanctuaryCollision = CreateDefaultSubobject<USphereComponent>(TEXT("SanctuaryCollision"));
	SanctuaryCollision->SetupAttachment(RootComponent);
	SanctuaryCollision->SetSphereRadius(SanctuaryRadius);
	SanctuaryCollision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	SanctuaryCollision->OnComponentBeginOverlap.AddDynamic(this, &AEdenWorldTree::OnSanctuaryBeginOverlap);
	SanctuaryCollision->OnComponentEndOverlap.AddDynamic(this, &AEdenWorldTree::OnSanctuaryEndOverlap);

	InteractionCollision = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionCollision"));
	InteractionCollision->SetupAttachment(RootComponent);
	InteractionCollision->SetRelativeLocation(FVector(250.f, 0.f, 100.f)); // In front of the roots
	InteractionCollision->SetSphereRadius(250.0f);
	InteractionCollision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
}

void AEdenWorldTree::BeginPlay()
{
	Super::BeginPlay();
	if (HeartCoreLight)
	{
		HeartCoreLight->SetLightColor(HeartGlowColor);
	}
}

void AEdenWorldTree::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	RunningTime += DeltaTime;

	// Breathing light pulse in the hollow core
	if (HeartCoreLight)
	{
		const float SineWave = FMath::Sin(RunningTime * PulseSpeed);
		const float CurrentIntensity = BaseLightIntensity + (SineWave * PulseAmplitude);
		HeartCoreLight->SetIntensity(CurrentIntensity);
	}

	// Sanctuary healing aura for player
	for (int32 i = PlayersInSanctuary.Num() - 1; i >= 0; --i)
	{
		if (PlayersInSanctuary[i].IsValid())
		{
			AEdenPlayerCharacter* Player = PlayersInSanctuary[i].Get();
			Player->CurrentHealth = FMath::Min(Player->MaxHealth, Player->CurrentHealth + (HealingPerSecond * DeltaTime));
			Player->CurrentStamina = FMath::Min(Player->MaxStamina, Player->CurrentStamina + (StaminaRegenPerSecond * DeltaTime));
		}
		else
		{
			PlayersInSanctuary.RemoveAt(i);
		}
	}
}

void AEdenWorldTree::OnSanctuaryBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (AEdenPlayerCharacter* Player = Cast<AEdenPlayerCharacter>(OtherActor))
	{
		PlayersInSanctuary.AddUnique(Player);
	}
}

void AEdenWorldTree::OnSanctuaryEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (AEdenPlayerCharacter* Player = Cast<AEdenPlayerCharacter>(OtherActor))
	{
		PlayersInSanctuary.Remove(Player);
	}
}

void AEdenWorldTree::InteractWithTree(AActor* Interactor)
{
	// Resonance / Checkpoint / Level up interaction logic
}
