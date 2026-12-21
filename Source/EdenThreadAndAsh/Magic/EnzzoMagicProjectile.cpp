#include "Magic/EnzzoMagicProjectile.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenDestructibleStructure.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

AEnzzoMagicProjectile::AEnzzoMagicProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	RootComponent = Collision;
	Collision->InitSphereRadius(22.0f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetNotifyRigidBodyCollision(true);

	OrbMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OrbMesh"));
	OrbMesh->SetupAttachment(RootComponent);
	OrbMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbMesh->SetCastShadow(false);

	ShockwaveMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShockwaveMesh"));
	ShockwaveMesh->SetupAttachment(RootComponent);
	ShockwaveMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShockwaveMesh->SetCastShadow(false);
	ShockwaveMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		OrbMesh->SetStaticMesh(SphereFinder.Object);
		ShockwaveMesh->SetStaticMesh(SphereFinder.Object);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->InitialSpeed = 4000.0f;
	Movement->MaxSpeed = 4000.0f;
	Movement->ProjectileGravityScale = 0.0f;
	Movement->bInitialVelocityInLocalSpace = false;
	Movement->bRotationFollowsVelocity = false;
	Movement->bShouldBounce = false;

	TrailComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Trail"));
	TrailComponent->SetupAttachment(RootComponent);

	SetLifeSpan(FEnzzoMagicLabConfig::FireboltLifeSec);
}

void AEnzzoMagicProjectile::Configure(EEnzzoElement InElement, float InDamage, float InCharge, UNiagaraSystem* InTrail, UNiagaraSystem* InImpact)
{
	bUseLabRules = false;
	Element = InElement;
	LegacyDamage = InDamage;
	Charge = FMath::Clamp(InCharge, 0.0f, 1.0f);
	ImpactSystem = InImpact;
	if (InTrail)
	{
		TrailComponent->SetAsset(InTrail);
	}
	Movement->InitialSpeed = 1800.0f;
	Movement->MaxSpeed = 1800.0f;
	Movement->ProjectileGravityScale = 0.05f;
	SetLifeSpan(6.0f);
}

void AEnzzoMagicProjectile::ConfigureLabProjectile(
	EEnzzoMagicLabSpell InKind,
	const FEnzzoBlastParams& InParams,
	const FVector& InLaunchDirection,
	float InLifeSeconds,
	UNiagaraSystem* InTrail,
	UNiagaraSystem* InImpact,
	float InPawnDamageScale)
{
	bUseLabRules = true;
	LabKind = InKind;
	LabParams = InParams;
	Element = (InKind == EEnzzoMagicLabSpell::Firebolt) ? EEnzzoElement::Fire : EEnzzoElement::Gravity;
	PawnDamageScale = InPawnDamageScale;
	ImpactSystem = InImpact;

	const float RadiusCm = FMath::Max(10.0f, InParams.SizeCm());
	Collision->SetSphereRadius(RadiusCm);

	// BasicShapes/Sphere has radius 50cm (diameter 100cm).
	const float MeshScale = RadiusCm / 50.0f;
	OrbMesh->SetRelativeScale3D(FVector(MeshScale));

	if (UMaterialInstanceDynamic* DynMat = OrbMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		const FLinearColor OrbColor = (InKind == EEnzzoMagicLabSpell::Firebolt)
			? FLinearColor(1.0f, 0.42f, 0.08f, 1.0f)   // COLORS.fire 0xff8a2a
			: FLinearColor(0.55f, 0.30f, 1.0f, 1.0f);  // COLORS.blast 0xb58cff
		DynMat->SetVectorParameterValue(TEXT("BaseColor"), OrbColor);
		DynMat->SetVectorParameterValue(TEXT("Color"), OrbColor);
		DynMat->SetVectorParameterValue(TEXT("EmissiveColor"), OrbColor * 4.0f);
	}

	const float SpeedCm = InParams.SpeedCmPerSec();
	const FVector LaunchDir = InLaunchDirection.GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
	Movement->bInitialVelocityInLocalSpace = false;
	Movement->InitialSpeed = SpeedCm;
	Movement->MaxSpeed = SpeedCm;
	Movement->ProjectileGravityScale = 0.0f;
	Movement->Velocity = LaunchDir * SpeedCm;

	if (InTrail)
	{
		TrailComponent->SetAsset(InTrail);
	}

	SetLifeSpan(FMath::Max(0.1f, InLifeSeconds));
}

void AEnzzoMagicProjectile::BeginPlay()
{
	Super::BeginPlay();
	if (AActor* OwnerActor = GetOwner())
	{
		Collision->IgnoreActorWhenMoving(OwnerActor, true);
	}
	Collision->OnComponentHit.AddDynamic(this, &AEnzzoMagicProjectile::OnHit);
}

void AEnzzoMagicProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bExploded)
	{
		// Spin orb matching spells.ts (rotation.x += dt * 9; rotation.y += dt * 7)
		OrbMesh->AddLocalRotation(FRotator(
			FMath::RadiansToDegrees(7.0f * DeltaTime),
			FMath::RadiansToDegrees(9.0f * DeltaTime),
			0.0f));
		return;
	}

	// Animate expanding shockwave over SHOCKWAVE_TIME (0.35s) then destroy.
	ShockwaveAge += DeltaTime;
	const float T = FMath::Clamp(ShockwaveAge / FEnzzoMagicLabConfig::ShockwaveDurationSec, 0.0f, 1.0f);
	const float EaseOut = 1.0f - (1.0f - T) * (1.0f - T);
	const float RadiusCm = LabParams.RadiusCm();
	const float CurrentRadiusCm = RadiusCm * (0.25f + 0.6f * EaseOut);
	ShockwaveMesh->SetRelativeScale3D(FVector(CurrentRadiusCm / 50.0f));

	if (T >= 1.0f)
	{
		Destroy();
	}
}

void AEnzzoMagicProjectile::LifeSpanExpired()
{
	if (!bExploded && bUseLabRules)
	{
		// Magic Lab explodes projectiles at end of life (spells.ts line 312).
		Explode(GetActorLocation(), FVector::UpVector, nullptr, nullptr);
		return;
	}
	Super::LifeSpanExpired();
}

void AEnzzoMagicProjectile::OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	if (bExploded)
	{
		return;
	}
	if (OtherActor == GetOwner())
	{
		return;
	}

	if (!bUseLabRules)
	{
		if (OtherActor)
		{
			UGameplayStatics::ApplyPointDamage(
				OtherActor,
				LegacyDamage * (1.0f + 0.35f * Charge),
				GetVelocity().GetSafeNormal(),
				Hit,
				GetInstigatorController(),
				this,
				nullptr);

			UEnzzoMagicStatusComponent* Status = OtherActor->FindComponentByClass<UEnzzoMagicStatusComponent>();
			if (!Status)
			{
				Status = NewObject<UEnzzoMagicStatusComponent>(OtherActor);
				OtherActor->AddInstanceComponent(Status);
				Status->RegisterComponent();
			}
			if (Status)
			{
				if (Element == EEnzzoElement::Fire)
				{
					Status->ApplyBurn(GetInstigatorController(), LegacyDamage * 0.08f, 3, 1.0f);
				}
				else if (Element == EEnzzoElement::Frost)
				{
					Status->ApplySlow(0.55f, 3.0f);
				}
			}
		}
		if (ImpactSystem)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactSystem, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
		}
		Destroy();
		return;
	}

	Explode(Hit.ImpactPoint, Hit.ImpactNormal, OtherActor, OtherComponent);
}

void AEnzzoMagicProjectile::Explode(const FVector& Point, const FVector& Normal, AActor* DirectActor, UPrimitiveComponent* DirectComponent)
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;

	const FVector ShotDir = Movement->Velocity.GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());

	// Stop flight and disable collision while the 0.35s shockwave plays out.
	SetActorLocation(Point);
	Movement->StopMovementImmediately();
	Movement->SetComponentTickEnabled(false);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbMesh->SetVisibility(false);
	if (TrailComponent)
	{
		TrailComponent->Deactivate();
	}

	if (ImpactSystem && GetWorld())
	{
		const float VfxScale = (LabKind == EEnzzoMagicLabSpell::ChargedBlast) ? 2.6f : 1.6f;
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactSystem, Point, Normal.Rotation(), FVector(VfxScale));
		AEdenMagicVfxActor::SpawnEffect(
			GetWorld(),
			LabKind == EEnzzoMagicLabSpell::ChargedBlast ? EEdenVfxPreset::ExplosionBurst : EEdenVfxPreset::FireboltBurst,
			Point,
			Normal,
			LabParams.RadiusCm());
	}

	// Shockwave handled by AEdenMagicVfxActor (Niagara + translucent fire/smoke plumes; no opaque blockout sphere)
	if (ShockwaveMesh)
	{
		ShockwaveMesh->SetVisibility(false);
	}

	// Radial impulse + damage matching spells.ts explode() 1:1 + World Destruction Manager
	UWorld* World = GetWorld();
	if (World)
	{
		UEdenDestructionManagerSubsystem* DestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();
		if (DestMgr)
		{
			DestMgr->ApplyGroundImpact(
				Point,
				(LabKind == EEnzzoMagicLabSpell::ChargedBlast) ? EEdenGroundImpactKind::ExplosionCrater : EEdenGroundImpactKind::FireScorch,
				LabParams.RadiusCm() * 0.45f);

			FEdenEnvDamageEvent InstEv;
			InstEv.Channel = (LabKind == EEnzzoMagicLabSpell::Firebolt) ? EEdenDamageChannel::Fire : EEdenDamageChannel::Explosion;
			InstEv.RawAmount = LabParams.Damage;
			InstEv.Origin = Point;
			InstEv.Direction = ShotDir;
			DestMgr->ApplyRadialInstancedDestruction(Point, LabParams.RadiusCm() * 0.85f, InstEv);
		}

		const float RadiusCm = LabParams.RadiusCm();
		TArray<FOverlapResult> Overlaps;
		FCollisionObjectQueryParams ObjParams;
		ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
		ObjParams.AddObjectTypesToQuery(ECC_Pawn);
		ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
		ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);

		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(EnzzoMagicExplode), false, this);
		if (AActor* OwnerActor = GetOwner())
		{
			QueryParams.AddIgnoredActor(OwnerActor);
		}

		World->OverlapMultiByObjectType(
			Overlaps,
			Point,
			FQuat::Identity,
			ObjParams,
			FCollisionShape::MakeSphere(RadiusCm),
			QueryParams);

		TSet<AActor*> ProcessedActors;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* HitActor = Overlap.GetActor();
			UPrimitiveComponent* HitComp = Overlap.GetComponent();
			if (!HitActor || HitActor == GetOwner() || ProcessedActors.Contains(HitActor))
			{
				continue;
			}
			ProcessedActors.Add(HitActor);

			IEnzzoMagicPropInterface* MagicProp = Cast<IEnzzoMagicPropInterface>(HitActor);
			const FVector Center = MagicProp
				? MagicProp->GetMagicPropCenterWorld()
				: (HitComp ? HitComp->Bounds.Origin : HitActor->GetActorLocation());
			const FVector HalfExtents = MagicProp
				? MagicProp->GetMagicPropHalfExtentsCm()
				: (HitComp ? HitComp->Bounds.BoxExtent : FVector(50.0f));

			const bool bIsDirect = (HitActor == DirectActor) || (DirectComponent && HitComp == DirectComponent);
			const float ReachCm = FMath::Min3(HalfExtents.X, HalfExtents.Y, HalfExtents.Z);
			const float EffectiveDistCm = bIsDirect ? 0.0f : FMath::Max(0.0f, FVector::Dist(Center, Point) - ReachCm);
			const float Strength = FEnzzoMagicRules::BlastFalloff(EffectiveDistCm, RadiusCm);
			if (Strength <= 0.0f)
			{
				continue;
			}

			FVector PushDir = Center - Point;
			if (PushDir.SizeSquared() < 100.0f) // < 10cm^2 (~0.01 m^2)
			{
				PushDir = ShotDir;
			}
			PushDir.Normalize();
			PushDir.Z += 0.35f;
			PushDir.Normalize();

			UPrimitiveComponent* PhysPrim = MagicProp ? MagicProp->GetMagicPropPhysicsPrimitive() : HitComp;
			if (PhysPrim && PhysPrim->IsSimulatingPhysics())
			{
				// Scale Magic Lab impulse (kg*m/s) into UE5 Chaos units (kg*cm/s, tuned for UE5 mass scale).
				const float ImpulseCm = LabParams.Impulse * Strength * 100.0f * 20.0f;
				PhysPrim->AddImpulse(PushDir * ImpulseCm, NAME_None, false);

				const float Twist = LabParams.Impulse * Strength * 0.06f * 100.0f;
				const FVector Torque(
					FMath::FRandRange(-0.5f, 0.5f) * Twist,
					FMath::FRandRange(-0.5f, 0.5f) * Twist,
					FMath::FRandRange(-0.5f, 0.5f) * Twist);
				PhysPrim->AddAngularImpulseInRadians(Torque, NAME_None, true);
			}

			// Splash damage is half of a direct hit (spells.ts line 438).
			const float PropDamage = LabParams.Damage * Strength * (bIsDirect ? 1.0f : 0.5f);
			if (AEdenDestructibleStructure* ModStruct = Cast<AEdenDestructibleStructure>(HitActor))
			{
				FEdenEnvDamageEvent EnvEv;
				EnvEv.Channel = (LabKind == EEnzzoMagicLabSpell::Firebolt) ? EEdenDamageChannel::Fire : EEdenDamageChannel::Explosion;
				EnvEv.RawAmount = PropDamage;
				EnvEv.Origin = Point;
				EnvEv.Direction = PushDir;
				EnvEv.InstigatorController = GetInstigatorController();
				EnvEv.DamageCauser = this;
				ModStruct->DamageNearestSection(EnvEv);
			}
			else if (UEdenDestructibleComponent* EnvDest = HitActor->FindComponentByClass<UEdenDestructibleComponent>())
			{
				FEdenEnvDamageEvent EnvEv;
				EnvEv.Channel = (LabKind == EEnzzoMagicLabSpell::Firebolt) ? EEdenDamageChannel::Fire : EEdenDamageChannel::Explosion;
				EnvEv.RawAmount = PropDamage;
				EnvEv.Origin = Point;
				EnvEv.Direction = PushDir;
				EnvEv.InstigatorController = GetInstigatorController();
				EnvEv.DamageCauser = this;
				EnvDest->ApplyEnvironmentalDamage(EnvEv);
			}
			else if (MagicProp)
			{
				MagicProp->ApplyMagicPropDamage(PropDamage, Point);
			}
			else if (HitActor->IsA(APawn::StaticClass()))
			{
				UGameplayStatics::ApplyDamage(
					HitActor,
					PropDamage * PawnDamageScale,
					GetInstigatorController(),
					this,
					nullptr);

				if (LabKind == EEnzzoMagicLabSpell::Firebolt)
				{
					UEnzzoMagicStatusComponent* Status = HitActor->FindComponentByClass<UEnzzoMagicStatusComponent>();
					if (!Status)
					{
						Status = NewObject<UEnzzoMagicStatusComponent>(HitActor);
						HitActor->AddInstanceComponent(Status);
						Status->RegisterComponent();
					}
					if (Status)
					{
						Status->ApplyBurn(GetInstigatorController(), 3.0f, 3, 1.0f);
					}
				}
			}
			else if (DestMgr)
			{
				FEdenEnvDamageEvent EnvEv;
				EnvEv.Channel = (LabKind == EEnzzoMagicLabSpell::Firebolt) ? EEdenDamageChannel::Fire : EEdenDamageChannel::Explosion;
				EnvEv.RawAmount = PropDamage;
				EnvEv.Origin = Point;
				EnvEv.Direction = PushDir;
				EnvEv.InstigatorController = GetInstigatorController();
				EnvEv.DamageCauser = this;
				DestMgr->ApplyMagicOrWeaponImpact(HitActor, EnvEv);
			}
		}
	}

	// Keep actor alive just long enough for the 0.35s shockwave.
	SetLifeSpan(FEnzzoMagicLabConfig::ShockwaveDurationSec + 0.05f);
}
