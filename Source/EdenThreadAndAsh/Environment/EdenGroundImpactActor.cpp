#include "Environment/EdenGroundImpactActor.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AEdenGroundImpactActor::AEdenGroundImpactActor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneF(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneF.Succeeded()) { PlaneMesh = PlaneF.Object; }

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RockF(TEXT("/Game/LowPolyMarket/Meshes/SM_Rock_02.SM_Rock_02"));
	if (RockF.Succeeded()) { RockMesh = RockF.Object; }
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeF(TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (CubeF.Succeeded()) { RockMesh = CubeF.Object; }
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RockM(TEXT("/Game/Stylized_LowPoly_Rocks_JayantChakradhariAssets/Materials/M_Rock_MasterMaterial.M_Rock_MasterMaterial"));
	if (RockM.Succeeded()) { RockMat = RockM.Object; }

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FrostM(TEXT("/Game/LowPolyMarket/Materials/M_Frost_SnowPeak.M_Frost_SnowPeak"));
	if (FrostM.Succeeded()) { FrostMat = FrostM.Object; }

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FireM(TEXT("/Game/Fantastic_Village_Pack/materials/MI_FX_fire.MI_FX_fire"));
	if (FireM.Succeeded()) { FireSpriteMat = FireM.Object; }

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FI(TEXT("/Game/Magic/VFX/NS_Enzzo_FireImpact.NS_Enzzo_FireImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CI(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostImpact.NS_Enzzo_FrostImpact"));
	if (FI.Succeeded()) { FireImpactVfx = FI.Object; }
	if (CI.Succeeded()) { FrostImpactVfx = CI.Object; }
}

void AEdenGroundImpactActor::ConfigureImpact(
	EEdenGroundImpactKind InKind,
	float InRadiusCm,
	bool bInDeformGeometry,
	FName InRegionId,
	EEdenDestructionResetPolicy InResetPolicy,
	float InLifetimeSec)
{
	Kind = InKind;
	RegionId = InRegionId;
	ResetPolicy = InResetPolicy;
	const float Radius = FMath::Clamp(InRadiusCm, 60.0f, 900.0f);

	// 1. Surface mark (scorch / frost / arcane impact) aligned to ground normal
	if (PlaneMesh)
	{
		FLinearColor Tint(0.06f, 0.04f, 0.03f, 0.85f);
		if (Kind == EEdenGroundImpactKind::FrostPatch)
		{
			Tint = FLinearColor(1.4f, 3.8f, 6.2f, 0.88f);
		}
		else if (Kind == EEdenGroundImpactKind::LightningBurn)
		{
			Tint = FLinearColor(0.25f, 0.35f, 0.75f, 0.85f);
		}
		else if (Kind == EEdenGroundImpactKind::ExplosionCrater || Kind == EEdenGroundImpactKind::FireScorch)
		{
			Tint = FLinearColor(0.18f, 0.06f, 0.02f, 0.90f);
		}

		if (UMaterialInstanceDynamic* MarkMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_RunicCircle.png"), Tint))
		{
			UStaticMeshComponent* Mark = NewObject<UStaticMeshComponent>(this);
			Mark->SetStaticMesh(PlaneMesh);
			Mark->SetMaterial(0, MarkMat);
			Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mark->SetCastShadow(false);
			Mark->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			Mark->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));
			const float PlaneScale = Radius / 55.0f;
			Mark->SetRelativeScale3D(FVector(PlaneScale, PlaneScale, 1.0f));
			Mark->RegisterComponent();
		}
	}

	// 2. Full-destruction 3D crater rim / fractured earth / crystalline frost mounds
	if (bInDeformGeometry && RockMesh && (Kind == EEdenGroundImpactKind::ExplosionCrater || Kind == EEdenGroundImpactKind::EarthFracture || Kind == EEdenGroundImpactKind::FrostPatch))
	{
		bHasDisplacedGeometry = true;
		const int32 RimSegments = (Kind == EEdenGroundImpactKind::ExplosionCrater) ? 10 : 6;
		UMaterialInterface* RimMat = (Kind == EEdenGroundImpactKind::FrostPatch && FrostMat) ? FrostMat.Get() : RockMat.Get();

		for (int32 i = 0; i < RimSegments; ++i)
		{
			const float Angle = (2.0f * PI * i) / RimSegments + FMath::FRandRange(-0.18f, 0.18f);
			const float RimR = Radius * FMath::FRandRange(0.72f, 0.96f);
			const FVector Pos(FMath::Cos(Angle) * RimR, FMath::Sin(Angle) * RimR, FMath::FRandRange(-12.0f, 8.0f));

			UStaticMeshComponent* Chunk = NewObject<UStaticMeshComponent>(this);
			Chunk->SetStaticMesh(RockMesh);
			if (RimMat) { Chunk->SetMaterial(0, RimMat); }
			Chunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Chunk->SetCastShadow(false);
			Chunk->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			Chunk->SetRelativeLocation(Pos);
			// Tilt rim rocks outward like an upturned impact crater
			const float YawDeg = FMath::RadiansToDegrees(Angle);
			Chunk->SetRelativeRotation(FRotator(FMath::FRandRange(18.0f, 38.0f), YawDeg, FMath::FRandRange(-15.0f, 15.0f)));
			const float BaseScale = FMath::Clamp(Radius / 260.0f, 0.35f, 1.45f);
			Chunk->SetRelativeScale3D(FVector(BaseScale * FMath::FRandRange(0.75f, 1.25f), BaseScale * FMath::FRandRange(0.75f, 1.25f), BaseScale * FMath::FRandRange(0.35f, 0.65f)));
			Chunk->RegisterComponent();
		}
	}

	// 3. Lingering elemental reaction (burning crater rim or frost burst)
	if (UWorld* World = GetWorld())
	{
		if ((Kind == EEdenGroundImpactKind::ExplosionCrater || Kind == EEdenGroundImpactKind::FireScorch) && FireImpactVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireImpactVfx, GetActorLocation() + FVector(0, 0, 12.0f), FRotator::ZeroRotator, FVector(FMath::Clamp(Radius / 220.0f, 0.8f, 2.5f)));
		}
		else if (Kind == EEdenGroundImpactKind::FrostPatch && FrostImpactVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostImpactVfx, GetActorLocation() + FVector(0, 0, 10.0f), FRotator::ZeroRotator, FVector(FMath::Clamp(Radius / 200.0f, 0.8f, 2.2f)));
		}
	}

	// 4. Lifetime governed by reset policy
	if (ResetPolicy == EEdenDestructionResetPolicy::ResetAfterTimer && InLifetimeSec > 0.0f)
	{
		SetLifeSpan(InLifetimeSec);
	}
}
