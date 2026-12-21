#include "Magic/EnzzoGravityField.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

AEnzzoGravityField::AEnzzoGravityField()
{
	PrimaryActorTick.bCanEverTick = false;

	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Influence"));
	RootComponent = Sphere;
	Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SingularityCore"));
	CoreMesh->SetupAttachment(RootComponent);
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreMesh->SetCastShadow(false);
	CoreMesh->SetRelativeScale3D(FVector(0.95f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		CoreMesh->SetStaticMesh(SphereFinder.Object);
	}

	// Flip Singularity planes Roll+180 so their +Z glowing front-face points DOWN toward the player/camera!
	EnergyRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SingularityRing"));
	EnergyRingMesh->SetupAttachment(RootComponent);
	EnergyRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EnergyRingMesh->SetCastShadow(false);
	EnergyRingMesh->SetRelativeRotation(FRotator(14.0f, 0.0f, 170.0f));
	EnergyRingMesh->SetRelativeScale3D(FVector(7.5f, 7.5f, 1.0f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneFinder.Succeeded())
	{
		EnergyRingMesh->SetStaticMesh(PlaneFinder.Object);
	}

	InnerPhotonRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InnerPhotonRing"));
	InnerPhotonRing->SetupAttachment(RootComponent);
	InnerPhotonRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InnerPhotonRing->SetCastShadow(false);
	InnerPhotonRing->SetRelativeRotation(FRotator(-18.0f, 0.0f, 192.0f));
	InnerPhotonRing->SetRelativeScale3D(FVector(3.4f, 3.4f, 1.0f));
	if (PlaneFinder.Succeeded())
	{
		InnerPhotonRing->SetStaticMesh(PlaneFinder.Object);
	}

	// Small Magic hole.js: level rune circle above the hole and one below (front-face down toward player)
	UpperRuneRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("UpperRuneRing"));
	UpperRuneRing->SetupAttachment(RootComponent);
	UpperRuneRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UpperRuneRing->SetCastShadow(false);
	UpperRuneRing->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	UpperRuneRing->SetRelativeRotation(FRotator(0.f, 0.f, 180.f));
	UpperRuneRing->SetRelativeScale3D(FVector(4.6f, 4.6f, 1.0f));
	if (PlaneFinder.Succeeded()) { UpperRuneRing->SetStaticMesh(PlaneFinder.Object); }

	LowerRuneRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LowerRuneRing"));
	LowerRuneRing->SetupAttachment(RootComponent);
	LowerRuneRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LowerRuneRing->SetCastShadow(false);
	LowerRuneRing->SetRelativeLocation(FVector(0.f, 0.f, -130.f));
	LowerRuneRing->SetRelativeRotation(FRotator(0.f, 0.f, 180.f));
	LowerRuneRing->SetRelativeScale3D(FVector(4.2f, 4.2f, 1.0f));
	if (PlaneFinder.Succeeded()) { LowerRuneRing->SetStaticMesh(PlaneFinder.Object); }

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RockFinder(TEXT("/Game/LowPolyMarket/Meshes/SM_Rock_02.SM_Rock_02"));
	if (RockFinder.Succeeded()) { DebrisRockMesh = RockFinder.Object; }
	else if (SphereFinder.Succeeded()) { DebrisRockMesh = SphereFinder.Object; }

	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Distortion"));
	Effect->SetupAttachment(RootComponent);
}

void AEnzzoGravityField::Configure(float InRadius, float InDuration, float InForce, UNiagaraSystem* Vfx)
{
	Radius = InRadius;
	Duration = InDuration;
	Force = InForce;
	bFlingOnEnd = false;
	DistortionVfx = Vfx;
	if (Vfx && Effect)
	{
		Effect->SetAsset(Vfx);
	}
}

void AEnzzoGravityField::ConfigureSingularity(float InRadiusCm, float InMaxDurationSec, float InPullForce, float InFlingSpeedCm, UNiagaraSystem* Vfx)
{
	Radius = InRadiusCm;
	Duration = InMaxDurationSec;
	Force = InPullForce;
	FlingSpeedCm = InFlingSpeedCm;
	bFlingOnEnd = true;
	DistortionVfx = Vfx;
	if (Vfx && Effect)
	{
		Effect->SetAsset(Vfx);
	}
}

void AEnzzoGravityField::BeginPlay()
{
	Super::BeginPlay();
	Sphere->SetSphereRadius(Radius);

	if (CoreMesh)
	{
		// Pitch-black event horizon core (explicit BasicShapeMaterial so it never shows WorldGrid checkerboard!)
		CoreMesh->SetRelativeScale3D(FVector(1.45f));
		if (UMaterialInterface* BaseShapeMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			if (UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(BaseShapeMat, this))
			{
				Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
				CoreMesh->SetMaterial(0, Mat);
			}
		}
	}
	if (EnergyRingMesh)
	{
		if (UMaterialInstanceDynamic* AccretionMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_SingularityRing.png"), FLinearColor(5.2f, 1.4f, 9.5f, 1.0f)))
		{
			EnergyRingMesh->SetMaterial(0, AccretionMat);
			EnergyRingMesh->SetVisibility(true);
		}
		else
		{
			EnergyRingMesh->SetVisibility(false);
		}
	}
	if (InnerPhotonRing)
	{
		if (UMaterialInstanceDynamic* PhotonMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_RunicCircle.png"), FLinearColor(7.0f, 3.8f, 9.8f, 1.0f)))
		{
			InnerPhotonRing->SetMaterial(0, PhotonMat);
			InnerPhotonRing->SetVisibility(true);
		}
		else
		{
			InnerPhotonRing->SetVisibility(false);
		}
	}
	if (UpperRuneRing)
	{
		if (UMaterialInstanceDynamic* UpMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_RunicCircle.png"), FLinearColor(4.5f, 1.6f, 8.8f, 0.9f)))
		{
			UpperRuneRing->SetMaterial(0, UpMat);
			UpperRuneRing->SetVisibility(true);
		}
	}
	if (LowerRuneRing)
	{
		if (UMaterialInstanceDynamic* LoMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_RunicCircle.png"), FLinearColor(4.5f, 1.6f, 8.8f, 0.9f)))
		{
			LowerRuneRing->SetMaterial(0, LoMat);
			LowerRuneRing->SetVisibility(true);
		}
	}

	// Spawn 8 orbiting debris rock chunks circling the accretion disc (Small Magic hole.js visual silhouette)
	if (DebrisRockMesh)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			const float Angle = (2.0f * PI * i) / 8.0f;
			const float OrbitR = 165.0f + (i % 3) * 55.0f;
			UStaticMeshComponent* Rock = NewObject<UStaticMeshComponent>(this);
			Rock->SetStaticMesh(DebrisRockMesh);
			Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Rock->SetCastShadow(false);
			Rock->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			Rock->SetRelativeLocation(FVector(FMath::Cos(Angle) * OrbitR, FMath::Sin(Angle) * OrbitR, FMath::Sin(Angle * 2.f) * 35.f));
			Rock->SetRelativeScale3D(FVector(FMath::FRandRange(0.28f, 0.55f)));
			Rock->RegisterComponent();
			OrbitingDebris.Add(Rock);
		}
	}

	GetWorldTimerManager().SetTimer(
		PullTimer,
		this,
		&AEnzzoGravityField::ApplyPull,
		FEnzzoMagicLabConfig::SingularityPullIntervalSec,
		true);

	if (bFlingOnEnd)
	{
		GetWorldTimerManager().SetTimer(
			AutoReleaseTimer,
			this,
			&AEnzzoGravityField::HandleAutoRelease,
			FMath::Max(0.25f, Duration),
			false);
	}
	else
	{
		SetLifeSpan(Duration);
	}
}

void AEnzzoGravityField::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(PullTimer);
		GetWorldTimerManager().ClearTimer(AutoReleaseTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void AEnzzoGravityField::ApplyPull()
{
	UWorld* World = GetWorld();
	if (!World || bReleased)
	{
		return;
	}

	if (EnergyRingMesh)
	{
		EnergyRingMesh->AddLocalRotation(FRotator(0.0f, 24.0f, 0.0f));
	}
	if (InnerPhotonRing)
	{
		InnerPhotonRing->AddLocalRotation(FRotator(0.0f, -42.0f, 0.0f));
	}
	if (UpperRuneRing)
	{
		UpperRuneRing->AddLocalRotation(FRotator(0.0f, 18.0f, 0.0f));
	}
	if (LowerRuneRing)
	{
		LowerRuneRing->AddLocalRotation(FRotator(0.0f, -22.0f, 0.0f));
	}
	OrbitPhase += 0.28f;
	for (int32 i = 0; i < OrbitingDebris.Num(); ++i)
	{
		if (UStaticMeshComponent* Rock = OrbitingDebris[i])
		{
			const float Angle = (2.0f * PI * i) / FMath::Max(1, OrbitingDebris.Num()) + OrbitPhase * (1.0f + 0.15f * (i % 3));
			const float OrbitR = 165.0f + (i % 3) * 55.0f;
			Rock->SetRelativeLocation(FVector(FMath::Cos(Angle) * OrbitR, FMath::Sin(Angle) * OrbitR, FMath::Sin(Angle * 2.f) * 38.f));
			Rock->AddLocalRotation(FRotator(15.f, 22.f, 10.f));
		}
	}

	TArray<FOverlapResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoSingularityPull), false, this);
	if (GetOwner())
	{
		Query.AddIgnoredActor(GetOwner());
	}

	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);

	World->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Radius), Query);

	UEdenDestructionManagerSubsystem* SingDestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();

	const FVector Center = GetActorLocation();
	TSet<AActor*> Seen;

	for (const FOverlapResult& H : Hits)
	{
		AActor* A = H.GetActor();
		if (!A || A == GetOwner() || Seen.Contains(A))
		{
			continue;
		}
		Seen.Add(A);

		const FVector Delta = Center - A->GetActorLocation();
		const float Dist = Delta.Size();
		if (Dist < 45.0f || Dist > Radius)
		{
			continue;
		}
		const float Falloff = FEnzzoMagicRules::BlastFalloff(Dist, Radius);
		const FVector Dir = Delta / Dist;

		if (ACharacter* C = Cast<ACharacter>(A))
		{
			if (C->GetCharacterMovement())
			{
				C->LaunchCharacter(Dir * (380.0f * Falloff) + FVector(0.f, 0.f, 75.f * Falloff), false, false);
				UEnzzoMagicStatusComponent* Status = C->FindComponentByClass<UEnzzoMagicStatusComponent>();
				if (!Status)
				{
					Status = NewObject<UEnzzoMagicStatusComponent>(C);
					C->AddInstanceComponent(Status);
					Status->RegisterComponent();
				}
				if (Status)
				{
					Status->ApplySlow(0.65f, 0.25f);
				}
			}
		}
		else if (UPrimitiveComponent* P = H.GetComponent(); P && P->IsSimulatingPhysics())
		{
			P->WakeRigidBody();
			// Pull toward center + slight orbital swirl for vortex feel
			const FVector Tangential = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
			const FVector PullVel = (Dir * 1100.0f + Tangential * 320.0f) * Falloff;
			P->AddImpulse(PullVel * 0.22f, NAME_None, true);
		}

		if (SingDestMgr && !A->IsA<APawn>())
		{
			FEdenEnvDamageEvent GravEv;
			GravEv.Channel = EEdenDamageChannel::Gravity;
			GravEv.RawAmount = 0.08f * Falloff;
			GravEv.Origin = Center;
			GravEv.Direction = Dir;
			SingDestMgr->ApplyMagicOrWeaponImpact(A, GravEv);
		}
	}
}

void AEnzzoGravityField::HandleAutoRelease()
{
	ReleaseAndFling();
}

void AEnzzoGravityField::ReleaseAndFling(float PowerMultiplier)
{
	if (bReleased)
	{
		return;
	}
	bReleased = true;
	const float Mult = FMath::Clamp(PowerMultiplier, 0.5f, 2.5f);

	UWorld* World = GetWorld();
	if (World)
	{
		GetWorldTimerManager().ClearTimer(PullTimer);
		GetWorldTimerManager().ClearTimer(AutoReleaseTimer);

		TArray<FOverlapResult> Hits;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoSingularityFling), false, this);
		if (GetOwner())
		{
			Query.AddIgnoredActor(GetOwner());
		}
		FCollisionObjectQueryParams ObjParams;
		ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
		ObjParams.AddObjectTypesToQuery(ECC_Pawn);

		const float EffectiveRadius = Radius * FMath::Lerp(1.15f, 1.38f, FMath::Clamp((Mult - 1.0f) / 0.85f, 0.0f, 1.0f));
		World->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(EffectiveRadius), Query);

		const FVector Center = GetActorLocation();
		TSet<AActor*> Seen;

		for (const FOverlapResult& H : Hits)
		{
			AActor* A = H.GetActor();
			if (!A || A == GetOwner() || Seen.Contains(A))
			{
				continue;
			}
			Seen.Add(A);

			FVector Out = A->GetActorLocation() - Center;
			const float Dist = Out.Size();
			const float Strength = FMath::Max(0.35f, FEnzzoMagicRules::BlastFalloff(Dist, EffectiveRadius));
			if (Dist < 10.0f)
			{
				Out = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.5f);
			}
			Out.Normalize();
			Out.Z += 0.45f;
			Out.Normalize();

			if (ACharacter* C = Cast<ACharacter>(A))
			{
				C->LaunchCharacter(Out * (FlingSpeedCm * 0.65f * Strength * Mult) + FVector(0.f, 0.f, 220.f * Mult), true, true);
			}
			else if (UPrimitiveComponent* P = H.GetComponent(); P && P->IsSimulatingPhysics())
			{
				P->WakeRigidBody();
				P->SetPhysicsLinearVelocity(Out * (FlingSpeedCm * Strength * Mult), false);
			}
		}

		if (DistortionVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, DistortionVfx, Center, FRotator::ZeroRotator, FVector(2.5f * FMath::Sqrt(Mult)));
		}
		AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::SingularityRelease, Center, FVector::UpVector, EffectiveRadius);
	}

	Destroy();
}
