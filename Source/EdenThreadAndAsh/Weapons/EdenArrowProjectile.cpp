#include "Weapons/EdenArrowProjectile.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Bosses/EdenBossCharacter.h"

AEdenArrowProjectile::AEdenArrowProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	CollisionComp = CreateDefaultSubobject<USphereComponent>(TEXT("SphereComp"));
	CollisionComp->InitSphereRadius(10.0f);
	CollisionComp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CollisionComp->OnComponentHit.AddDynamic(this, &AEdenArrowProjectile::OnHit);
	RootComponent = CollisionComp;

	ArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowMesh"));
	ArrowMesh->SetupAttachment(RootComponent);
	ArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionComp;
	ProjectileMovement->InitialSpeed = 4500.f;
	ProjectileMovement->MaxSpeed = 4500.f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->ProjectileGravityScale = 0.25f;

	InitialLifeSpan = 5.0f;
}

void AEdenArrowProjectile::BeginPlay()
{
	Super::BeginPlay();

	if (CollisionComp)
	{
		if (AActor* OwnerActor = GetOwner())
		{
			CollisionComp->IgnoreActorWhenMoving(OwnerActor, true);
			if (ACharacter* OwnerChar = Cast<ACharacter>(OwnerActor))
			{
				if (UCapsuleComponent* Cap = OwnerChar->GetCapsuleComponent())
				{
					Cap->IgnoreActorWhenMoving(this, true);
				}
			}
		}
		if (APawn* Inst = GetInstigator())
		{
			CollisionComp->IgnoreActorWhenMoving(Inst, true);
		}
	}
}

void AEdenArrowProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!OtherActor || OtherActor == this || OtherActor == GetInstigator() || OtherActor == GetOwner())
	{
		return;
	}

	UGameplayStatics::ApplyPointDamage(OtherActor, BaseDamage, Hit.ImpactNormal, Hit, GetInstigatorController(), this, nullptr);

	if (AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(OtherActor))
	{
		Boss->ApplyStaggerDamage(StaggerDamage);
	}

	Destroy();
}
