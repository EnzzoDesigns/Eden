#include "Magic/EnzzoGravityField.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Environment/EdenDestructibleComponent.h"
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

	EnergyRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SingularityRing"));
	EnergyRingMesh->SetupAttachment(RootComponent);
	EnergyRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EnergyRingMesh->SetCastShadow(false);
	EnergyRingMesh->SetRelativeScale3D(FVector(2.2f, 2.2f, 0.08f));
	if (SphereFinder.Succeeded())
	{
		EnergyRingMesh->SetStaticMesh(SphereFinder.Object);
	}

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
		if (UMaterialInstanceDynamic* Mat = CoreMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mat->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.04f, 0.01f, 0.12f, 1.0f));
			Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.04f, 0.01f, 0.12f, 1.0f));
			Mat->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(0.45f, 0.22f, 0.95f, 1.0f));
		}
	}
	if (EnergyRingMesh)
	{
		if (UMaterialInstanceDynamic* RingMat = EnergyRingMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			RingMat->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.55f, 0.28f, 1.0f, 0.55f));
			RingMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.28f, 1.0f, 0.55f));
			RingMat->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(1.4f, 0.65f, 3.0f, 1.0f));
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
		EnergyRingMesh->AddLocalRotation(FRotator(18.0f, 38.0f, 12.0f));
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

	World->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Radius), Query);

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

			if (UEdenDestructibleComponent* EnvDest = A->FindComponentByClass<UEdenDestructibleComponent>())
			{
				FEdenEnvDamageEvent GravEv;
				GravEv.Channel = EEdenDamageChannel::Gravity;
				GravEv.RawAmount = 0.08f * Falloff;
				GravEv.Origin = Center;
				GravEv.Direction = Dir;
				EnvDest->ApplyEnvironmentalDamage(GravEv);
			}
		}
	}
}

void AEnzzoGravityField::HandleAutoRelease()
{
	ReleaseAndFling();
}

void AEnzzoGravityField::ReleaseAndFling()
{
	if (bReleased)
	{
		return;
	}
	bReleased = true;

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

		World->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Radius * 1.15f), Query);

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
			const float Strength = FMath::Max(0.35f, FEnzzoMagicRules::BlastFalloff(Dist, Radius * 1.15f));
			if (Dist < 10.0f)
			{
				Out = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.5f);
			}
			Out.Normalize();
			Out.Z += 0.45f;
			Out.Normalize();

			if (ACharacter* C = Cast<ACharacter>(A))
			{
				C->LaunchCharacter(Out * (FlingSpeedCm * 0.65f * Strength) + FVector(0.f, 0.f, 220.f), true, true);
			}
			else if (UPrimitiveComponent* P = H.GetComponent(); P && P->IsSimulatingPhysics())
			{
				P->WakeRigidBody();
				P->SetPhysicsLinearVelocity(Out * (FlingSpeedCm * Strength), false);
			}
		}

		if (DistortionVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, DistortionVfx, Center, FRotator::ZeroRotator, FVector(2.5f));
		}
		AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::SingularityRelease, Center, FVector::UpVector, Radius * 1.1f);
	}

	Destroy();
}
