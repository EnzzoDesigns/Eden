#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Magic/EnzzoMagicProp.h"
#include "Magic/EnzzoMagicPropSubsystem.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

UEdenDestructibleComponent::UEdenDestructibleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FI(TEXT("/Game/Magic/VFX/NS_Enzzo_FireImpact.NS_Enzzo_FireImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CI(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostImpact.NS_Enzzo_FrostImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GA(TEXT("/Game/Magic/VFX/NS_Enzzo_MagicGather.NS_Enzzo_MagicGather"));
	if (FI.Succeeded()) { FireImpactVfx = FI.Object; }
	if (CI.Succeeded()) { FrostImpactVfx = CI.Object; }
	if (GA.Succeeded()) { GatherVfx = GA.Object; }
}

void UEdenDestructibleComponent::BeginPlay()
{
	Super::BeginPlay();
	CurrentHp = MaxHp;
	if (UMeshComponent* Mesh = GetOwner() ? GetOwner()->FindComponentByClass<UMeshComponent>() : nullptr)
	{
		CachedDynMat = Mesh->CreateAndSetMaterialInstanceDynamic(0);
	}
	UpdateSurfaceVisuals();
}

void UEdenDestructibleComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(BurnTimer);
		GetWorld()->GetTimerManager().ClearTimer(ThawTimer);
	}
	Super::EndPlay(Reason);
}

void UEdenDestructibleComponent::ConfigureMaterial(EEdenEnvMaterial InMaterial, float InMaxHp, FIntVector InFragmentGrid, bool bInCanBeSliced)
{
	MaterialType = InMaterial;
	MaxHp = FMath::Max(0.1f, InMaxHp);
	CurrentHp = MaxHp;
	FragmentGrid = InFragmentGrid;
	bCanBeSliced = bInCanBeSliced;
	bDestroyed = false;
	bIsBurning = false;
	bIsFrozen = false;
	FrostBuildup = 0.0f;
	UpdateSurfaceVisuals();
}

void UEdenDestructibleComponent::Restore()
{
	bDestroyed = false;
	bIsBurning = false;
	bIsFrozen = false;
	FrostBuildup = 0.0f;
	CurrentHp = MaxHp;

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(BurnTimer);
		GetWorld()->GetTimerManager().ClearTimer(ThawTimer);
	}
	if (UPrimitiveComponent* TargetPrim = TargetPrimitive.Get())
	{
		TargetPrim->SetVisibility(true, true);
		TargetPrim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else if (AActor* Owner = GetOwner())
	{
		Owner->SetActorHiddenInGame(false);
		Owner->SetActorEnableCollision(true);
	}
	UpdateSurfaceVisuals();
}

void UEdenDestructibleComponent::AddStructuralSupport(UEdenDestructibleComponent* SupportComp)
{
	if (!SupportComp || SupportComp == this) { return; }
	SupportingComponents.AddUnique(SupportComp);
	SupportComp->DependentComponents.AddUnique(this);
}

void UEdenDestructibleComponent::NotifySupportDestroyed(const FEdenEnvDamageEvent& CauseEvent)
{
	if (bDestroyed) { return; }
	int32 AliveSupports = 0;
	for (const TWeakObjectPtr<UEdenDestructibleComponent>& S : SupportingComponents)
	{
		if (S.IsValid() && !S->IsDestroyed())
		{
			++AliveSupports;
		}
	}
	// Collapse when fewer than 50% (or zero) structural supports remain
	const int32 Threshold = FMath::Max(1, SupportingComponents.Num() / 2);
	if (AliveSupports < Threshold)
	{
		FEdenEnvDamageEvent CollapseEvent = CauseEvent;
		CollapseEvent.Channel = EEdenDamageChannel::Gravity;
		CollapseEvent.RawAmount = FMath::Max(MaxHp * 5.0f, 50.0f);
		CollapseEvent.ImpulseCm = FMath::Max(CauseEvent.ImpulseCm, 450.0f);
		ApplyEnvironmentalDamage(CollapseEvent);
	}
}

UPrimitiveComponent* UEdenDestructibleComponent::ResolvePrimitive() const
{
	if (UPrimitiveComponent* Explicit = TargetPrimitive.Get())
	{
		return Explicit;
	}
	return GetOwner() ? Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent()) : nullptr;
}

FEdenEnvDamageResult UEdenDestructibleComponent::ApplyEnvironmentalDamage(const FEdenEnvDamageEvent& Event)
{
	FEdenEnvDamageResult Res;
	Res.RemainingHp = CurrentHp;
	if (bDestroyed || Event.RawAmount <= 0.0f)
	{
		return Res;
	}

	// Enforce central regional destruction permissions + asset-level override
	EEdenDestructionPolicy EffectivePolicy = EEdenDestructionPolicy::FullDestruction;
	FName ResolvedRegionId = RegionId;
	EEdenDestructionResetPolicy ResolvedReset = ResetPolicy;
	float ResolvedResetDelay = 90.0f;
	if (UWorld* World = GetWorld())
	{
		if (UEdenDestructionManagerSubsystem* Mgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
		{
			const FVector QueryLoc = ResolvePrimitive() ? ResolvePrimitive()->GetComponentLocation()
				: (GetOwner() ? GetOwner()->GetActorLocation() : Event.Origin);
			EEdenDestructionPolicy RegionPolicy;
			Mgr->QueryRegionContext(QueryLoc, ResolvedRegionId, RegionPolicy, ResolvedReset, ResolvedResetDelay);
			if (RegionId != NAME_None) { ResolvedRegionId = RegionId; }
			EffectivePolicy = FEdenEnvMaterialRules::ResolveEffectivePolicy(RegionPolicy, PolicyOverride);
		}
	}

	if (EffectivePolicy == EEdenDestructionPolicy::Protected || EffectivePolicy == EEdenDestructionPolicy::CosmeticOnly)
	{
		// Cosmetic-only reaction in protected cities/villages: VFX plays, structure stays intact
		if (UWorld* World = GetWorld())
		{
			const FVector HitLoc = ResolvePrimitive() ? ResolvePrimitive()->GetComponentLocation() : Event.Origin;
			if (Event.Channel == EEdenDamageChannel::Fire && FireImpactVfx)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireImpactVfx, HitLoc, FRotator::ZeroRotator, FVector(0.85f));
			}
			else if (Event.Channel == EEdenDamageChannel::Frost && FrostImpactVfx)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostImpactVfx, HitLoc, FRotator::ZeroRotator, FVector(0.85f));
			}
		}
		return Res;
	}

	// Material-specific elemental reactions
	if (Event.Channel == EEdenDamageChannel::Fire)
	{
		if (bIsFrozen)
		{
			ThawSurface();
			Res.bMelted = true;
		}
		if (MaterialType == EEdenEnvMaterial::Ice)
		{
			Res.bMelted = true;
		}
		else if (FEdenEnvMaterialRules::CanIgnite(MaterialType))
		{
			Ignite(Event);
			Res.bIgnited = true;
		}
	}
	else if (Event.Channel == EEdenDamageChannel::Frost)
	{
		if (bIsBurning)
		{
			bIsBurning = false;
			if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(BurnTimer); }
		}
		if (MaterialType != EEdenEnvMaterial::Ice)
		{
			if (FEnzzoMagicRules::AdvanceFrostChill(FrostBuildup, 0.35f))
			{
				FreezeSurface(5.0f);
				Res.bFrozen = true;
			}
		}
	}
	else if (Event.Channel == EEdenDamageChannel::Lightning && FEdenEnvMaterialRules::ConductsElectricity(MaterialType))
	{
		ConductElectricity(Event);
		Res.bConductedElectricity = true;
	}
	else if (Event.Channel == EEdenDamageChannel::Wind && FEdenEnvMaterialRules::ReactsToWind(MaterialType))
	{
		Res.bWindDisplaced = true;
	}

	// Compute resistance-adjusted damage
	float Mult = FEdenEnvMaterialRules::ResistanceMultiplier(MaterialType, Event.Channel, bIsFrozen);
	if (Event.bCanSlice && bCanBeSliced && Event.CutTier >= FEdenEnvMaterialRules::RequiredCutTier(MaterialType))
	{
		Mult *= 1.5f;
	}

	const float Effective = Event.RawAmount * Mult;
	Res.EffectiveDamage = Effective;

	// Apply physical impulse if simulating
	if (UPrimitiveComponent* Prim = ResolvePrimitive(); Prim && Prim->IsSimulatingPhysics() && Event.ImpulseCm > 0.0f)
	{
		Prim->WakeRigidBody();
		FVector Push = Event.Direction.GetSafeNormal();
		if (Push.IsNearlyZero() && GetOwner())
		{
			Push = (GetOwner()->GetActorLocation() - Event.Origin).GetSafeNormal();
		}
		Prim->AddImpulse(Push * Event.ImpulseCm, NAME_None, false);
	}

	const FEnzzoDamageResult DmgRes = FEnzzoMagicRules::ApplyPropDamage(CurrentHp, Effective);
	CurrentHp = DmgRes.RemainingHp;

	// In PartialDestruction regions, load-bearing frames take visible damage down to 35% HP without collapsing
	if (EffectivePolicy == EEdenDestructionPolicy::PartialDestruction && bIsLoadBearing && PolicyOverride == EEdenDestructionPolicyOverride::InheritFromRegion)
	{
		CurrentHp = FMath::Max(CurrentHp, MaxHp * 0.35f);
		Res.RemainingHp = CurrentHp;
		UpdateSurfaceVisuals();
		return Res;
	}

	Res.RemainingHp = CurrentHp;

	if (DmgRes.bBroken)
	{
		Res.bDestroyed = true;
		SpawnFragmentsAndDestroy(Event);
		if (UWorld* World = GetWorld())
		{
			if (UEdenDestructionManagerSubsystem* Mgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
			{
				Mgr->TrackDestroyedComponent(this, ResolvedRegionId, ResolvedReset, ResolvedResetDelay);
			}
			// Cascade structural collapse to dependent upper components on short staggered timers
			int32 Idx = 0;
			for (const TWeakObjectPtr<UEdenDestructibleComponent>& Dep : DependentComponents)
			{
				if (Dep.IsValid() && !Dep->IsDestroyed())
				{
					TWeakObjectPtr<UEdenDestructibleComponent> WeakDep = Dep;
					FEdenEnvDamageEvent CauseCopy = Event;
					FTimerHandle CascadeHandle;
					World->GetTimerManager().SetTimer(CascadeHandle, [WeakDep, CauseCopy]()
					{
						if (UEdenDestructibleComponent* D = WeakDep.Get())
						{
							D->NotifySupportDestroyed(CauseCopy);
						}
					}, 0.08f + 0.06f * (++Idx), false);
				}
			}
		}
		return Res;
	}

	UpdateSurfaceVisuals();
	return Res;
}

void UEdenDestructibleComponent::Ignite(const FEdenEnvDamageEvent& SourceEvent)
{
	UWorld* World = GetWorld();
	if (!World || bDestroyed)
	{
		return;
	}
	bIsBurning = true;
	BurnTicksLeft = FMath::Max(BurnTicksLeft, 4);
	UpdateSurfaceVisuals();

	if (!World->GetTimerManager().IsTimerActive(BurnTimer))
	{
		World->GetTimerManager().SetTimer(BurnTimer, this, &UEdenDestructibleComponent::BurnTick, 0.85f, true);
	}
}

void UEdenDestructibleComponent::BurnTick()
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || bDestroyed || !bIsBurning || BurnTicksLeft <= 0)
	{
		bIsBurning = false;
		if (World) { World->GetTimerManager().ClearTimer(BurnTimer); }
		return;
	}
	--BurnTicksLeft;

	if (FireImpactVfx)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireImpactVfx, Owner->GetActorLocation(), FRotator::ZeroRotator, FVector(0.55f));
	}

	// Spread fire to adjacent Wood/Foliage world actors & destructibles within 300cm
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoFireSpread), false, Owner);
	World->OverlapMultiByObjectType(Hits, Owner->GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(300.0f), Query);

	UEdenDestructionManagerSubsystem* SpreadDestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();
	TSet<AActor*> SpreadSeen;
	for (const FOverlapResult& H : Hits)
	{
		if (AActor* Other = H.GetActor(); Other && Other != Owner && !SpreadSeen.Contains(Other))
		{
			SpreadSeen.Add(Other);
			if (UEdenDestructibleComponent* OtherDest = Other->FindComponentByClass<UEdenDestructibleComponent>())
			{
				if (!OtherDest->IsBurning() && FEdenEnvMaterialRules::CanIgnite(OtherDest->MaterialType))
				{
					FEdenEnvDamageEvent SpreadEv;
					SpreadEv.Channel = EEdenDamageChannel::Fire;
					SpreadEv.RawAmount = 0.25f;
					SpreadEv.Origin = Owner->GetActorLocation();
					OtherDest->ApplyEnvironmentalDamage(SpreadEv);
				}
			}
			else if (SpreadDestMgr)
			{
				FEdenEnvDamageEvent SpreadEv;
				SpreadEv.Channel = EEdenDamageChannel::Fire;
				SpreadEv.RawAmount = 0.20f;
				SpreadEv.Origin = Owner->GetActorLocation();
				SpreadDestMgr->ApplyMagicOrWeaponImpact(Other, SpreadEv);
			}
		}
	}

	// Self-burn damage
	FEdenEnvDamageEvent SelfBurn;
	SelfBurn.Channel = EEdenDamageChannel::Fire;
	SelfBurn.RawAmount = 0.45f;
	SelfBurn.Origin = Owner->GetActorLocation();
	const FEnzzoDamageResult DmgRes = FEnzzoMagicRules::ApplyPropDamage(CurrentHp, SelfBurn.RawAmount);
	CurrentHp = DmgRes.RemainingHp;
	if (DmgRes.bBroken)
	{
		SpawnFragmentsAndDestroy(SelfBurn);
		return;
	}
	UpdateSurfaceVisuals();
}

void UEdenDestructibleComponent::FreezeSurface(float DurationSec)
{
	UWorld* World = GetWorld();
	if (!World || bDestroyed)
	{
		return;
	}
	bIsFrozen = true;
	UpdateSurfaceVisuals();
	if (FrostImpactVfx && GetOwner())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostImpactVfx, GetOwner()->GetActorLocation());
	}
	World->GetTimerManager().ClearTimer(ThawTimer);
	World->GetTimerManager().SetTimer(ThawTimer, this, &UEdenDestructibleComponent::ThawSurface, FMath::Max(1.0f, DurationSec), false);
}

void UEdenDestructibleComponent::ThawSurface()
{
	bIsFrozen = false;
	FrostBuildup = 0.0f;
	UpdateSurfaceVisuals();
}

void UEdenDestructibleComponent::ConductElectricity(const FEdenEnvDamageEvent& SourceEvent)
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return;
	}
	if (GatherVfx)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GatherVfx, Owner->GetActorLocation(), FRotator::ZeroRotator, FVector(0.9f));
	}

	// Chain electricity to nearby pawns within 600cm
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoMetalConduct), false, Owner);
	World->OverlapMultiByObjectType(Hits, Owner->GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(600.0f), Query);

	TSet<AActor*> Seen;
	for (const FOverlapResult& H : Hits)
	{
		AActor* HitActor = H.GetActor();
		if (!HitActor || Seen.Contains(HitActor))
		{
			continue;
		}
		if (SourceEvent.DamageCauser.IsValid() && HitActor == SourceEvent.DamageCauser->GetOwner())
		{
			continue;
		}
		Seen.Add(HitActor);
		UGameplayStatics::ApplyDamage(HitActor, 18.0f, SourceEvent.InstigatorController.Get(), Owner, nullptr);
	}
}

void UEdenDestructibleComponent::SpawnFragmentsAndDestroy(const FEdenEnvDamageEvent& KillingEvent)
{
	if (bDestroyed)
	{
		return;
	}
	bDestroyed = true;

	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (World)
	{
		World->GetTimerManager().ClearTimer(BurnTimer);
		World->GetTimerManager().ClearTimer(ThawTimer);
	}

	if (World && Owner)
	{
		UPrimitiveComponent* Prim = ResolvePrimitive();
		const FVector Center = Prim ? Prim->Bounds.Origin : Owner->GetActorLocation();
		const FVector HalfExtents = Prim ? Prim->Bounds.BoxExtent : FVector(55.0f);
		const FQuat Rot = Prim ? Prim->GetComponentQuat() : Owner->GetActorQuat();
		const FVector ParentVel = (Prim && Prim->IsSimulatingPhysics()) ? Prim->GetPhysicsLinearVelocity() : FVector::ZeroVector;
		const float ParentMass = (Prim && Prim->IsSimulatingPhysics()) ? Prim->GetMass() : 40.0f;

		const FIntVector Grid(FMath::Max(1, FragmentGrid.X), FMath::Max(1, FragmentGrid.Y), FMath::Max(1, FragmentGrid.Z));
		const FVector FullSize = HalfExtents * 2.0f;
		const FVector CellSize(FullSize.X / Grid.X, FullSize.Y / Grid.Y, FullSize.Z / Grid.Z);
		const float FragMass = ParentMass / static_cast<float>(Grid.X * Grid.Y * Grid.Z);
		const FLinearColor FragColor = bIsFrozen
			? FLinearColor(0.62f, 0.90f, 1.0f, 1.0f)
			: FEdenEnvMaterialRules::DefaultTintForMaterial(MaterialType) * 0.8f;

		UEnzzoMagicPropSubsystem* PropSub = World->GetSubsystem<UEnzzoMagicPropSubsystem>();

		for (int32 ix = 0; ix < Grid.X; ++ix)
		{
			for (int32 iy = 0; iy < Grid.Y; ++iy)
			{
				for (int32 iz = 0; iz < Grid.Z; ++iz)
				{
					const FVector LocalOffset(
						(ix + 0.5f) * CellSize.X - HalfExtents.X,
						(iy + 0.5f) * CellSize.Y - HalfExtents.Y,
						(iz + 0.5f) * CellSize.Z - HalfExtents.Z);
					const FVector WorldPos = Center + Rot.RotateVector(LocalOffset);

					FActorSpawnParameters SpawnParams;
					SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (AEnzzoMagicProp* Frag = World->SpawnActor<AEnzzoMagicProp>(AEnzzoMagicProp::StaticClass(), WorldPos, Rot.Rotator(), SpawnParams))
					{
						Frag->ConfigureFragment(CellSize, FragColor, FragMass, ParentVel, KillingEvent.Origin);
						if (PropSub)
						{
							PropSub->RegisterFragment(Frag);
						}
					}
				}
			}
		}

		// Material destruction VFX (reusing existing Niagara systems)
		UNiagaraSystem* BurstVfx = (MaterialType == EEdenEnvMaterial::Ice || bIsFrozen)
			? FrostImpactVfx.Get()
			: (bIsBurning || KillingEvent.Channel == EEdenDamageChannel::Fire ? FireImpactVfx.Get() : GatherVfx.Get());
		if (BurstVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, BurstVfx, Center);
		}

		if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
		{
			if (UEnzzoMagicComponent* Magic = PlayerPawn->FindComponentByClass<UEnzzoMagicComponent>())
			{
				Magic->NotifyPropBroken();
			}
		}
	}

	OnDestroyed.Broadcast(Owner, KillingEvent);

	if (UPrimitiveComponent* TargetPrim = TargetPrimitive.Get())
	{
		TargetPrim->SetVisibility(false, true);
		TargetPrim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else if (Owner)
	{
		if (bHideInsteadOfDestroy)
		{
			Owner->SetActorHiddenInGame(true);
			Owner->SetActorEnableCollision(false);
		}
		else
		{
			Owner->Destroy();
		}
	}
}

void UEdenDestructibleComponent::UpdateSurfaceVisuals()
{
	if (!CachedDynMat)
	{
		UMeshComponent* Mesh = Cast<UMeshComponent>(TargetPrimitive.Get());
		if (!Mesh && GetOwner())
		{
			Mesh = GetOwner()->FindComponentByClass<UMeshComponent>();
		}
		if (Mesh)
		{
			CachedDynMat = Mesh->CreateAndSetMaterialInstanceDynamic(0);
		}
	}
	if (!CachedDynMat)
	{
		return;
	}

	FLinearColor Base = FEdenEnvMaterialRules::DefaultTintForMaterial(MaterialType);
	const float Wear = MaxHp > 0.0f ? FMath::Clamp(1.0f - (CurrentHp / MaxHp), 0.0f, 1.0f) * 0.55f : 0.0f;
	Base = FMath::Lerp(Base, FLinearColor(0.28f, 0.14f, 0.09f, 1.0f), Wear);

	if (bIsFrozen)
	{
		Base = FMath::Lerp(Base, FLinearColor(0.62f, 0.90f, 1.0f, 1.0f), 0.72f);
	}
	else if (bIsBurning)
	{
		Base = FMath::Lerp(Base, FLinearColor(1.0f, 0.35f, 0.05f, 1.0f), 0.55f);
	}

	CachedDynMat->SetVectorParameterValue(TEXT("BaseColor"), Base);
	CachedDynMat->SetVectorParameterValue(TEXT("Color"), Base);
	CachedDynMat->SetVectorParameterValue(
		TEXT("EmissiveColor"),
		bIsBurning ? FLinearColor(2.2f, 0.65f, 0.12f, 1.0f)
			: (bIsFrozen ? FLinearColor(0.25f, 0.65f, 1.0f, 1.0f) : FLinearColor::Black));
}
