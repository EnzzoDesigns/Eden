#include "Magic/EdenMagicVfxActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AEdenMagicVfxActor::AEdenMagicVfxActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto MakePart = [this](const TCHAR* Name, UStaticMesh* Mesh) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetReceivesDecals(false);
		if (Mesh) { C->SetStaticMesh(Mesh); }
		return C;
	};

	CoreMesh  = MakePart(TEXT("VfxCore"),  SphereFinder.Succeeded() ? SphereFinder.Object : nullptr);
	RingMeshA = MakePart(TEXT("VfxRingA"), CylFinder.Succeeded() ? CylFinder.Object : nullptr);
	RingMeshB = MakePart(TEXT("VfxRingB"), CylFinder.Succeeded() ? CylFinder.Object : nullptr);
}

AEdenMagicVfxActor* AEdenMagicVfxActor::SpawnEffect(
	UWorld* World,
	EEdenVfxPreset Preset,
	const FVector& Location,
	const FVector& Direction,
	float RadiusCm,
	const FLinearColor& AccentColor)
{
	if (!World) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector CleanDir = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	AEdenMagicVfxActor* Fx = World->SpawnActor<AEdenMagicVfxActor>(AEdenMagicVfxActor::StaticClass(), Location, CleanDir.Rotation(), Params);
	if (Fx)
	{
		Fx->InitPreset(Preset, CleanDir, RadiusCm, AccentColor);
	}
	return Fx;
}

void AEdenMagicVfxActor::InitPreset(EEdenVfxPreset InPreset, const FVector& InDir, float InRadiusCm, const FLinearColor& InColor)
{
	Preset = InPreset;
	Dir = InDir;
	TargetRadiusCm = FMath::Max(60.0f, InRadiusCm);

	auto Tint = [](UStaticMeshComponent* Comp, const FLinearColor& Col, float Emissive)
	{
		if (!Comp) { return; }
		if (UMaterialInstanceDynamic* M = Comp->CreateAndSetMaterialInstanceDynamic(0))
		{
			M->SetVectorParameterValue(TEXT("BaseColor"), Col);
			M->SetVectorParameterValue(TEXT("Color"), Col);
			M->SetVectorParameterValue(TEXT("EmissiveColor"), Col * Emissive);
		}
	};

	switch (Preset)
	{
	case EEdenVfxPreset::ExplosionBurst:
		Duration = 0.65f;
		Tint(CoreMesh,  FLinearColor(1.0f, 0.55f, 0.12f, 0.85f), 8.0f);
		Tint(RingMeshA, FLinearColor(1.0f, 0.28f, 0.05f, 0.85f), 6.0f);
		Tint(RingMeshB, FLinearColor(1.0f, 0.85f, 0.35f, 0.85f), 9.0f);
		break;

	case EEdenVfxPreset::FireboltBurst:
		Duration = 0.38f;
		Tint(CoreMesh,  FLinearColor(1.0f, 0.52f, 0.10f, 0.85f), 7.0f);
		Tint(RingMeshA, FLinearColor(1.0f, 0.82f, 0.30f, 0.80f), 6.0f);
		RingMeshB->SetVisibility(false);
		break;

	case EEdenVfxPreset::WindGustRings:
		Duration = 0.55f;
		CoreMesh->SetVisibility(false);
		Tint(RingMeshA, FLinearColor(0.82f, 1.0f, 0.96f, 0.7f), 4.0f);
		Tint(RingMeshB, FLinearColor(0.65f, 0.95f, 0.92f, 0.7f), 3.5f);
		RingMeshA->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		RingMeshB->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		break;

	case EEdenVfxPreset::FrostBurst:
		Duration = 0.5f;
		Tint(CoreMesh,  FLinearColor(0.62f, 0.92f, 1.0f, 0.8f), 5.5f);
		Tint(RingMeshA, FLinearColor(0.40f, 0.85f, 1.0f, 0.8f), 6.0f);
		RingMeshB->SetVisibility(false);
		break;

	case EEdenVfxPreset::SingularityRelease:
		Duration = 0.55f;
		Tint(CoreMesh,  FLinearColor(0.55f, 0.25f, 1.0f, 0.85f), 7.5f);
		Tint(RingMeshA, FLinearColor(0.80f, 0.55f, 1.0f, 0.85f), 8.0f);
		Tint(RingMeshB, FLinearColor(0.25f, 0.10f, 0.65f, 0.85f), 5.0f);
		break;

	case EEdenVfxPreset::MeleeSlashArc:
		Duration = 0.22f;
		CoreMesh->SetVisibility(false);
		RingMeshB->SetVisibility(false);
		Tint(RingMeshA, InColor, 7.0f);
		RingMeshA->SetRelativeScale3D(FVector(TargetRadiusCm / 50.f, TargetRadiusCm / 50.f, 0.08f));
		break;
	}

	SetLifeSpan(Duration + 0.05f);
}

void AEdenMagicVfxActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;
	const float T = FMath::Clamp(Age / FMath::Max(0.05f, Duration), 0.0f, 1.0f);
	const float Ease = 1.0f - (1.0f - T) * (1.0f - T);

	if (Preset == EEdenVfxPreset::WindGustRings)
	{
		const float TravelA = Ease * TargetRadiusCm;
		const float TravelB = FMath::Max(0.f, Ease - 0.18f) * TargetRadiusCm;
		const float RadA = (0.6f + 2.4f * Ease);
		const float RadB = (0.4f + 2.0f * Ease);
		RingMeshA->SetRelativeLocation(FVector(TravelA, 0.f, 0.f));
		RingMeshA->SetRelativeScale3D(FVector(RadA, RadA, 0.06f));
		RingMeshB->SetRelativeLocation(FVector(TravelB, 0.f, 0.f));
		RingMeshB->SetRelativeScale3D(FVector(RadB, RadB, 0.06f));
		return;
	}

	if (Preset == EEdenVfxPreset::MeleeSlashArc)
	{
		RingMeshA->AddLocalRotation(FRotator(0.f, 720.f * DeltaTime, 0.f));
		const float S = (TargetRadiusCm / 50.f) * (0.85f + 0.35f * Ease);
		RingMeshA->SetRelativeScale3D(FVector(S, S, 0.07f * (1.f - T * 0.7f)));
		return;
	}

	const float CoreScale = (TargetRadiusCm / 50.f) * (0.25f + 0.85f * Ease) * (1.0f - 0.35f * T);
	if (CoreMesh->IsVisible())
	{
		CoreMesh->SetRelativeScale3D(FVector(FMath::Max(0.05f, CoreScale * 0.65f)));
	}
	if (RingMeshA->IsVisible())
	{
		const float RingScale = (TargetRadiusCm / 50.f) * (0.3f + 1.15f * Ease);
		RingMeshA->SetRelativeScale3D(FVector(RingScale, RingScale, 0.09f * (1.f - T * 0.6f)));
		RingMeshA->AddLocalRotation(FRotator(0.f, 220.f * DeltaTime, 0.f));
	}
	if (RingMeshB->IsVisible())
	{
		const float RingBScale = (TargetRadiusCm / 50.f) * (0.15f + 0.85f * Ease);
		RingMeshB->SetRelativeScale3D(FVector(RingBScale, RingBScale, 0.14f * (1.f - T * 0.5f)));
		RingMeshB->AddLocalRotation(FRotator(0.f, -310.f * DeltaTime, 0.f));
	}
}
