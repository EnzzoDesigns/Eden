#include "Weapons/EdenArrowProjectile.h"
#include "Weapons/EdenDeerCombatComponent.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Bosses/EdenBossCharacter.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenDestructibleStructure.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AEdenArrowProjectile::AEdenArrowProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	CollisionComp = CreateDefaultSubobject<USphereComponent>(TEXT("SphereComp"));
	CollisionComp->InitSphereRadius(10.0f);
	CollisionComp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	// Start with NoCollision during FinishSpawningActor so neither SpawnCollisionHandling nor Blueprint
	// OnComponentHit/OnActorBeginOverlap can EVER destroy the actor before BP_EdenHUD sets EffectId & ChargedDamage!
	CollisionComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CollisionComp->SetGenerateOverlapEvents(false);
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

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FI(TEXT("/Game/Magic/VFX/NS_Enzzo_FireImpact.NS_Enzzo_FireImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CI(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostImpact.NS_Enzzo_FrostImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GA(TEXT("/Game/Magic/VFX/NS_Enzzo_MagicGather.NS_Enzzo_MagicGather"));
	if (FI.Succeeded()) { FireVfx = FI.Object; }
	if (CI.Succeeded()) { FrostVfx = CI.Object; }
	if (GA.Succeeded()) { SparkVfx = GA.Object; }

	InitialLifeSpan = 5.0f;
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
}

void AEdenArrowProjectile::ConfigureElementalArrow(EEdenWeaponElement InElement)
{
	ArrowElement = InElement;
	RemainingPierces = (InElement == EEdenWeaponElement::Light) ? 1 : 0;

	if (InElement == EEdenWeaponElement::Earth)
	{
		StaggerDamage *= 1.75f;
	}
	if (ArrowMesh)
	{
		if (UMaterialInstanceDynamic* Mat = ArrowMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			const FLinearColor Col = FEdenDeerCombatRules::ColorForElement(InElement);
			Mat->SetVectorParameterValue(TEXT("BaseColor"), Col);
			Mat->SetVectorParameterValue(TEXT("EmissiveColor"), Col * 2.5f);
		}
	}
}

void AEdenArrowProjectile::PreRegisterAllComponents()
{
	Super::PreRegisterAllComponents();
	// Runs AFTER BP_EdenArrowProjectile CDO deserialization and BEFORE FinishSpawningActor tests collision/overlaps,
	// overriding any Blueprint-saved QueryAndPhysics / GenerateOverlapEvents so FinishSpawningActor can NEVER destroy the arrow!
	TArray<UPrimitiveComponent*> Prims;
	GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* P : Prims)
	{
		if (P)
		{
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P->SetGenerateOverlapEvents(false);
		}
	}
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
}

void AEdenArrowProjectile::BeginPlay()
{
	// Intercept BEFORE Super::BeginPlay() so BP_EdenArrowProjectile's ReceiveBeginPlay / overlap never destroys the actor
	// synchronously during FinishSpawningActor before BP_EdenHUD sets EffectId & ChargedDamage!
	AEdenPlayerCharacter* Hero = Cast<AEdenPlayerCharacter>(GetOwner());
	if (!Hero) { Hero = Cast<AEdenPlayerCharacter>(GetInstigator()); }
	if (!Hero) { Hero = Cast<AEdenPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)); }
	if (Hero)
	{
		const bool bBlockArrow = Hero->bCanUseMagic
			|| (Hero->DeerCombatComponent && Hero->DeerCombatComponent->GetActiveClass() != EEdenDeerClass::Archer);
		if (bBlockArrow)
		{
			if (!Hero->bCanUseMagic && Hero->DeerCombatComponent)
			{
				Hero->DeerCombatComponent->PerformMeleeStrike();
			}
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
			if (CollisionComp)
			{
				CollisionComp->SetGenerateOverlapEvents(false);
				CollisionComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			if (ProjectileMovement)
			{
				ProjectileMovement->StopMovementImmediately();
				ProjectileMovement->Deactivate();
			}
			Super::BeginPlay();
			SetLifeSpan(0.5f);
			return;
		}
	}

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
		// Re-enable Blueprint overlap/hit events on the next tick (after BP_EdenHUD finishes Set EffectId & Set ChargedDamage)
		if (UWorld* World = GetWorld())
		{
			TWeakObjectPtr<AEdenArrowProjectile> WeakSelf(this);
			World->GetTimerManager().SetTimerForNextTick([WeakSelf]()
			{
				if (AEdenArrowProjectile* Self = WeakSelf.Get())
				{
					Self->bSpawnSettled = true;
					if (Self->CollisionComp)
					{
						Self->CollisionComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
						Self->CollisionComp->SetGenerateOverlapEvents(true);
					}
				}
			});
		}
	}

	Super::BeginPlay();
}

void AEdenArrowProjectile::K2_DestroyActor()
{
	if (!bSpawnSettled)
	{
		// Blueprint EventGraph called DestroyActor synchronously during FinishSpawningActor!
		// Defer cleanly so BP_EdenHUD can finish Set EffectId & Set ChargedDamage without pending-kill runtime errors.
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		if (ProjectileMovement)
		{
			ProjectileMovement->StopMovementImmediately();
			ProjectileMovement->Deactivate();
		}
		SetLifeSpan(0.25f);
		return;
	}
	Super::K2_DestroyActor();
}

void AEdenArrowProjectile::NotifyActorBeginOverlap(AActor* OtherActor)
{
	if (!bSpawnSettled)
	{
		return;
	}
	Super::NotifyActorBeginOverlap(OtherActor);
}

void AEdenArrowProjectile::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!bSpawnSettled)
	{
		return;
	}
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
}

void AEdenArrowProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!bSpawnSettled || !OtherActor || OtherActor == this || OtherActor == GetInstigator() || OtherActor == GetOwner())
	{
		return;
	}

	UGameplayStatics::ApplyPointDamage(OtherActor, BaseDamage, Hit.ImpactNormal, Hit, GetInstigatorController(), this, nullptr);

	if (AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(OtherActor))
	{
		Boss->ApplyStaggerDamage(StaggerDamage);
	}

	ApplyElementalImpact(OtherActor, OtherComp, Hit);

	// Light arrows pierce 1 target before destroying
	if (RemainingPierces > 0 && OtherActor->IsA(APawn::StaticClass()))
	{
		--RemainingPierces;
		CollisionComp->IgnoreActorWhenMoving(OtherActor, true);
		return;
	}

	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	if (CollisionComp)
	{
		CollisionComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (ProjectileMovement)
	{
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->Deactivate();
	}
	SetLifeSpan(0.05f);
}

void AEdenArrowProjectile::ApplyElementalImpact(AActor* HitActor, UPrimitiveComponent* HitComp, const FHitResult& Hit)
{
	UWorld* World = GetWorld();
	if (!World || !HitActor)
	{
		return;
	}

	const FVector VelDir = GetVelocity().GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());

	// 1. Shared environmental damage (focused, lighter than Owl spells) via World Destruction Manager
	FEdenEnvDamageEvent EnvEv;
	EnvEv.Channel = FEdenDeerCombatRules::DamageChannelForElement(ArrowElement);
	EnvEv.RawAmount = (ArrowElement == EEdenWeaponElement::Earth) ? 1.6f : 0.85f;
	EnvEv.Origin = Hit.ImpactPoint;
	EnvEv.Direction = VelDir;
	EnvEv.ImpulseCm = (ArrowElement == EEdenWeaponElement::Earth) ? 1600.0f : 450.0f;
	EnvEv.InstigatorController = GetInstigatorController();
	EnvEv.DamageCauser = this;

	if (AEdenDestructibleStructure* ModStruct = Cast<AEdenDestructibleStructure>(HitActor))
	{
		ModStruct->DamageNearestSection(EnvEv);
	}
	else if (UEdenDestructionManagerSubsystem* DestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
	{
		DestMgr->ApplyMagicOrWeaponImpact(HitActor, EnvEv);
		if (ArrowElement == EEdenWeaponElement::Fire)
		{
			DestMgr->ApplyGroundImpact(Hit.ImpactPoint, EEdenGroundImpactKind::FireScorch, 95.0f);
		}
		else if (ArrowElement == EEdenWeaponElement::Ice)
		{
			DestMgr->ApplyGroundImpact(Hit.ImpactPoint, EEdenGroundImpactKind::FrostPatch, 110.0f);
		}
	}

	// 2. Focused elemental arrow reactions
	auto GetOrAddStatus = [](AActor* Target) -> UEnzzoMagicStatusComponent*
	{
		UEnzzoMagicStatusComponent* S = Target->FindComponentByClass<UEnzzoMagicStatusComponent>();
		if (!S)
		{
			S = NewObject<UEnzzoMagicStatusComponent>(Target);
			Target->AddInstanceComponent(S);
			S->RegisterComponent();
		}
		return S;
	};

	switch (ArrowElement)
	{
	case EEdenWeaponElement::Fire:
		if (FireVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireVfx, Hit.ImpactPoint, Hit.ImpactNormal.Rotation(), FVector(0.65f));
		}
		if (HitActor->IsA(APawn::StaticClass()))
		{
			if (UEnzzoMagicStatusComponent* S = GetOrAddStatus(HitActor))
			{
				S->ApplyBurn(GetInstigatorController(), 4.0f, 3, 0.9f);
			}
		}
		break;

	case EEdenWeaponElement::Ice:
		if (FrostVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostVfx, Hit.ImpactPoint, Hit.ImpactNormal.Rotation(), FVector(0.7f));
		}
		if (UEnzzoMagicStatusComponent* S = GetOrAddStatus(HitActor))
		{
			S->ApplyFrostChill(0.45f, 0.55f, 2.2f, HitComp);
		}
		break;

	case EEdenWeaponElement::Lightning:
	{
		if (SparkVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, SparkVfx, Hit.ImpactPoint, FRotator::ZeroRotator, FVector(0.8f));
		}
		// Chain to up to 2 nearby enemies/conductive metal objects within 500cm
		TArray<FOverlapResult> Overlaps;
		FCollisionObjectQueryParams ObjParams;
		ObjParams.AddObjectTypesToQuery(ECC_Pawn);
		ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoLightningArrowChain), false, this);
		if (GetOwner()) { Query.AddIgnoredActor(GetOwner()); }
		Query.AddIgnoredActor(HitActor);
		World->OverlapMultiByObjectType(Overlaps, Hit.ImpactPoint, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(500.0f), Query);

		int32 Chained = 0;
		TSet<AActor*> Seen;
		for (const FOverlapResult& O : Overlaps)
		{
			AActor* Near = O.GetActor();
			if (!Near || Seen.Contains(Near)) { continue; }
			Seen.Add(Near);
			if (Near->IsA(APawn::StaticClass()))
			{
				UGameplayStatics::ApplyDamage(Near, BaseDamage * 0.5f, GetInstigatorController(), this, nullptr);
				if (++Chained >= 2) { break; }
			}
			else if (UEdenDestructibleComponent* NearDest = Near->FindComponentByClass<UEdenDestructibleComponent>())
			{
				if (FEdenEnvMaterialRules::ConductsElectricity(NearDest->MaterialType))
				{
					FEdenEnvDamageEvent ChainEv;
					ChainEv.Channel = EEdenDamageChannel::Lightning;
					ChainEv.RawAmount = 0.7f;
					ChainEv.Origin = Hit.ImpactPoint;
					ChainEv.InstigatorController = GetInstigatorController();
					ChainEv.DamageCauser = this;
					NearDest->ApplyEnvironmentalDamage(ChainEv);
					if (++Chained >= 2) { break; }
				}
			}
		}
		break;
	}

	case EEdenWeaponElement::Light:
		if (SparkVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, SparkVfx, Hit.ImpactPoint, FRotator::ZeroRotator, FVector(0.85f));
		}
		if (HitActor->IsA(APawn::StaticClass()))
		{
			// Brief disorient/blind slow (1.5s)
			if (UEnzzoMagicStatusComponent* S = GetOrAddStatus(HitActor))
			{
				S->ApplySlow(0.35f, 1.5f);
			}
		}
		break;

	case EEdenWeaponElement::Earth:
		if (ACharacter* Enemy = Cast<ACharacter>(HitActor))
		{
			Enemy->LaunchCharacter(VelDir * 650.0f + FVector(0.f, 0.f, 180.f), true, false);
		}
		break;

	default:
		break;
	}
}
