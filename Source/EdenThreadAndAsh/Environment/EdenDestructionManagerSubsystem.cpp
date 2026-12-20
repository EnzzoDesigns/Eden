#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenDestructionRegionVolume.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenGroundImpactActor.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

void UEdenDestructionManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SeedDefaultEdenRegions();
}

void UEdenDestructionManagerSubsystem::Deinitialize()
{
	RegionDefs.Empty();
	Volumes.Empty();
	TrackedDestroyed.Empty();
	ActiveGroundImpacts.Empty();
	Super::Deinitialize();
}

void UEdenDestructionManagerSubsystem::SeedDefaultEdenRegions()
{
	RegionDefs.Empty();

	// Protected Settlements & Story Hubs in Eden_World_v1_2 (preserves hand-placed cities/villages)
	{
		FEdenDestructionRegionDef Riverheart;
		Riverheart.RegionId = TEXT("Riverheart_Village");
		Riverheart.Center = FVector(4200.0f, -1800.0f, 0.0f);
		Riverheart.RadiusCm = 2400.0f;
		Riverheart.Policy = EEdenDestructionPolicy::Protected;
		Riverheart.ResetPolicy = EEdenDestructionResetPolicy::ResetAfterTimer;
		Riverheart.Priority = 100;
		RegionDefs.Add(Riverheart);
	}
	{
		FEdenDestructionRegionDef Bayhold;
		Bayhold.RegionId = TEXT("Bayhold_Harbor");
		Bayhold.Center = FVector(-3800.0f, 3600.0f, 0.0f);
		Bayhold.RadiusCm = 2600.0f;
		Bayhold.Policy = EEdenDestructionPolicy::Protected;
		Bayhold.ResetPolicy = EEdenDestructionResetPolicy::ResetAfterTimer;
		Bayhold.Priority = 100;
		RegionDefs.Add(Bayhold);
	}
	{
		FEdenDestructionRegionDef Sanctuary;
		Sanctuary.RegionId = TEXT("LivingCanopy_Sanctuary");
		Sanctuary.Center = FVector(0.0f, 0.0f, 0.0f);
		Sanctuary.RadiusCm = 1200.0f;
		// PartialDestruction around spawn hub: props, foliage, crates, windows, and test buildings break & auto-reset,
		// while Riverheart and Bayhold remain strictly Protected settlements.
		Sanctuary.Policy = EEdenDestructionPolicy::PartialDestruction;
		Sanctuary.ResetPolicy = EEdenDestructionResetPolicy::ResetAfterTimer;
		Sanctuary.ResetDelaySec = 60.0f;
		Sanctuary.Priority = 90;
		RegionDefs.Add(Sanctuary);
	}
	{
		// Outer ring around Living Canopy: Partial Destruction (props, fences, crates, windows break; major monuments stay safe)
		FEdenDestructionRegionDef Outskirts;
		Outskirts.RegionId = TEXT("LivingCanopy_Outskirts");
		Outskirts.Center = FVector(0.0f, 0.0f, 0.0f);
		Outskirts.RadiusCm = 3600.0f;
		Outskirts.Policy = EEdenDestructionPolicy::PartialDestruction;
		Outskirts.ResetPolicy = EEdenDestructionResetPolicy::ResetAfterTimer;
		Outskirts.ResetDelaySec = 90.0f;
		Outskirts.Priority = 20;
		RegionDefs.Add(Outskirts);
	}
}

void UEdenDestructionManagerSubsystem::RegisterRegionDef(const FEdenDestructionRegionDef& Def)
{
	UnregisterRegionDef(Def.RegionId);
	RegionDefs.Add(Def);
}

void UEdenDestructionManagerSubsystem::UnregisterRegionDef(FName RegionId)
{
	RegionDefs.RemoveAll([RegionId](const FEdenDestructionRegionDef& D) { return D.RegionId == RegionId; });
}

void UEdenDestructionManagerSubsystem::RegisterVolume(AEdenDestructionRegionVolume* Volume)
{
	if (Volume)
	{
		Volumes.AddUnique(Volume);
	}
}

void UEdenDestructionManagerSubsystem::UnregisterVolume(AEdenDestructionRegionVolume* Volume)
{
	Volumes.RemoveAll([Volume](const TWeakObjectPtr<AEdenDestructionRegionVolume>& V) { return !V.IsValid() || V.Get() == Volume; });
}

void UEdenDestructionManagerSubsystem::QueryRegionContext(
	const FVector& WorldLocation,
	FName& OutRegionId,
	EEdenDestructionPolicy& OutPolicy,
	EEdenDestructionResetPolicy& OutResetPolicy,
	float& OutResetDelaySec) const
{
	OutRegionId = TEXT("Eden_Wilderness");
	OutPolicy = DefaultWildernessPolicy;
	OutResetPolicy = EEdenDestructionResetPolicy::PersistUntilReload;
	OutResetDelaySec = 120.0f;
	int32 BestPriority = MIN_int32;

	for (const FEdenDestructionRegionDef& Def : RegionDefs)
	{
		if (Def.Priority >= BestPriority && Def.ContainsPoint(WorldLocation))
		{
			BestPriority = Def.Priority;
			OutRegionId = Def.RegionId;
			OutPolicy = Def.Policy;
			OutResetPolicy = Def.ResetPolicy;
			OutResetDelaySec = Def.ResetDelaySec;
		}
	}

	for (const TWeakObjectPtr<AEdenDestructionRegionVolume>& VolPtr : Volumes)
	{
		if (const AEdenDestructionRegionVolume* Vol = VolPtr.Get())
		{
			if (Vol->Priority >= BestPriority && Vol->ContainsWorldPoint(WorldLocation))
			{
				BestPriority = Vol->Priority;
				OutRegionId = Vol->RegionId;
				OutPolicy = Vol->Policy;
				OutResetPolicy = Vol->ResetPolicy;
				OutResetDelaySec = Vol->ResetDelaySec;
			}
		}
	}
}

EEdenDestructionPolicy UEdenDestructionManagerSubsystem::QueryPolicyAtLocation(
	const FVector& WorldLocation,
	EEdenDestructionPolicyOverride AssetOverride) const
{
	FName RegionId;
	EEdenDestructionPolicy RegionPolicy;
	EEdenDestructionResetPolicy ResetPolicy;
	float ResetDelay = 0.0f;
	QueryRegionContext(WorldLocation, RegionId, RegionPolicy, ResetPolicy, ResetDelay);
	return FEdenEnvMaterialRules::ResolveEffectivePolicy(RegionPolicy, AssetOverride);
}

bool UEdenDestructionManagerSubsystem::IsEligibleForAutoDestruction(
	AActor* Actor,
	EEdenDestructionPolicy Policy,
	EEdenEnvMaterial& OutMaterial,
	float& OutMaxHp) const
{
	if (!Actor || Actor->IsA<APawn>() || Actor->IsA<ACharacter>()) { return false; }
	if (Policy == EEdenDestructionPolicy::Protected || Policy == EEdenDestructionPolicy::CosmeticOnly) { return false; }

	UStaticMeshComponent* SMC = Actor->FindComponentByClass<UStaticMeshComponent>();
	if (!SMC || !SMC->GetStaticMesh()) { return false; }

	// Skip massive terrain / floor / skybox / landscape-scale meshes so we never delete the ground
	const FBoxSphereBounds Bounds = SMC->Bounds;
	const FVector Ext = Bounds.BoxExtent;
	const float MaxDim = Ext.GetMax();
	if (MaxDim > 1800.0f || (Ext.X > 1200.0f && Ext.Y > 1200.0f && Ext.Z < 120.0f))
	{
		return false;
	}

	// Build classification string from actor name, mesh name, and first material name
	FString Token = Actor->GetName() + TEXT(" ") + SMC->GetStaticMesh()->GetName();
	if (UMaterialInterface* M0 = SMC->GetMaterial(0))
	{
		Token += TEXT(" ") + M0->GetName();
	}
	const FString Lower = Token.ToLower();
	if (Lower.Contains(TEXT("landscape")) || Lower.Contains(TEXT("terrain")) || Lower.Contains(TEXT("ground")) || Lower.Contains(TEXT("floor")) || Lower.Contains(TEXT("road")) || Lower.Contains(TEXT("sky")) || Lower.Contains(TEXT("water")) || Lower.Contains(TEXT("ocean")) || Lower.Contains(TEXT("portal")) || Lower.Contains(TEXT("shrine")) || Lower.Contains(TEXT("altar")))
	{
		return false;
	}

	OutMaterial = FEdenEnvMaterialRules::ClassifyMaterialFromName(Token);

	// In PartialDestruction regions, protect large structural masonry/monuments (> 450cm extent) while letting props/foliage/glass/wood break
	if (Policy == EEdenDestructionPolicy::PartialDestruction)
	{
		const bool bSmallProp = (MaxDim <= 420.0f);
		const bool bFragileOrOrganic = (OutMaterial == EEdenEnvMaterial::Wood || OutMaterial == EEdenEnvMaterial::Foliage || OutMaterial == EEdenEnvMaterial::Glass || OutMaterial == EEdenEnvMaterial::Fabric || OutMaterial == EEdenEnvMaterial::Ice);
		if (!bSmallProp && !bFragileOrOrganic)
		{
			return false;
		}
	}

	// Material-scaled durability
	switch (OutMaterial)
	{
	case EEdenEnvMaterial::Glass:   OutMaxHp = 0.6f; break;
	case EEdenEnvMaterial::Fabric:  OutMaxHp = 0.8f; break;
	case EEdenEnvMaterial::Foliage: OutMaxHp = 1.2f; break;
	case EEdenEnvMaterial::Ice:     OutMaxHp = 1.6f; break;
	case EEdenEnvMaterial::Wood:    OutMaxHp = 2.2f; break;
	case EEdenEnvMaterial::Earth:   OutMaxHp = 3.0f; break;
	case EEdenEnvMaterial::Stone:   OutMaxHp = 4.2f; break;
	case EEdenEnvMaterial::Metal:   OutMaxHp = 5.5f; break;
	default:                        OutMaxHp = 2.5f; break;
	}
	return true;
}

FEdenEnvDamageResult UEdenDestructionManagerSubsystem::ApplyMagicOrWeaponImpact(AActor* HitActor, const FEdenEnvDamageEvent& Event)
{
	FEdenEnvDamageResult Result;
	if (!HitActor) { return Result; }

	// 1. Existing explicit destructible component
	if (UEdenDestructibleComponent* Existing = HitActor->FindComponentByClass<UEdenDestructibleComponent>())
	{
		return Existing->ApplyEnvironmentalDamage(Event);
	}

	// 2. Regular world actor — check regional destruction policy
	FName RegionId;
	EEdenDestructionPolicy Policy;
	EEdenDestructionResetPolicy ResetPolicy;
	float ResetDelay = 90.0f;
	QueryRegionContext(HitActor->GetActorLocation(), RegionId, Policy, ResetPolicy, ResetDelay);

	if (Policy == EEdenDestructionPolicy::Protected || Policy == EEdenDestructionPolicy::CosmeticOnly)
	{
		// Magic still produces cosmetic sparks/scorch without harming protected settlements
		if (UWorld* World = GetWorld())
		{
			if (Event.Channel == EEdenDamageChannel::Fire || Event.Channel == EEdenDamageChannel::Explosion)
			{
				AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::FireboltBurst, Event.Origin, Event.Direction, 110.0f);
			}
			else if (Event.Channel == EEdenDamageChannel::Frost)
			{
				AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::FrostBurst, Event.Origin, Event.Direction, 110.0f);
			}
		}
		return Result;
	}

	// 3. Auto-wire eligible world props/structures in Partial or Full destruction regions
	EEdenEnvMaterial AutoMat = EEdenEnvMaterial::Stone;
	float AutoHp = 2.5f;
	if (!IsEligibleForAutoDestruction(HitActor, Policy, AutoMat, AutoHp))
	{
		return Result;
	}

	UEdenDestructibleComponent* DynamicComp = NewObject<UEdenDestructibleComponent>(HitActor, TEXT("RuntimeAutoDestructible"));
	if (!DynamicComp) { return Result; }

	DynamicComp->ConfigureMaterial(AutoMat, AutoHp, FIntVector(2, 2, 2), true);
	DynamicComp->bHideInsteadOfDestroy = true; // Safe restoration when leaving region or timer expires
	DynamicComp->RegionId = RegionId;
	DynamicComp->ResetPolicy = ResetPolicy;
	DynamicComp->RegisterComponent();

	return DynamicComp->ApplyEnvironmentalDamage(Event);
}

AEdenGroundImpactActor* UEdenDestructionManagerSubsystem::ApplyGroundImpact(
	const FVector& WorldLocation,
	EEdenGroundImpactKind Kind,
	float RadiusCm)
{
	UWorld* World = GetWorld();
	if (!World) { return nullptr; }

	FName RegionId;
	EEdenDestructionPolicy Policy;
	EEdenDestructionResetPolicy ResetPolicy;
	float ResetDelay = 90.0f;
	QueryRegionContext(WorldLocation, RegionId, Policy, ResetPolicy, ResetDelay);

	// Downward ground trace to align crater/scorch/frost patch accurately with terrain/floor normal
	FHitResult GroundHit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EdenGroundImpactTrace), false);
	const FVector Start = WorldLocation + FVector(0.0f, 0.0f, 180.0f);
	const FVector End = WorldLocation - FVector(0.0f, 0.0f, 450.0f);
	FVector SpawnLoc = WorldLocation;
	FRotator SpawnRot = FRotator::ZeroRotator;
	if (World->LineTraceSingleByChannel(GroundHit, Start, End, ECC_WorldStatic, Params))
	{
		SpawnLoc = GroundHit.ImpactPoint;
		SpawnRot = FRotationMatrix::MakeFromZ(GroundHit.ImpactNormal).Rotator();
	}

	// Enforce FIFO cap for 60 FPS performance
	ActiveGroundImpacts.RemoveAll([](const TWeakObjectPtr<AEdenGroundImpactActor>& A) { return !A.IsValid(); });
	while (ActiveGroundImpacts.Num() >= MAX_GROUND_IMPACTS)
	{
		if (AEdenGroundImpactActor* Oldest = ActiveGroundImpacts[0].Get())
		{
			Oldest->Destroy();
		}
		ActiveGroundImpacts.RemoveAt(0);
	}

	const bool bDeformGeometry = (Policy == EEdenDestructionPolicy::FullDestruction);
	const EEdenDestructionResetPolicy EffectiveReset = (Policy == EEdenDestructionPolicy::Protected || Policy == EEdenDestructionPolicy::CosmeticOnly)
		? EEdenDestructionResetPolicy::ResetAfterTimer
		: ResetPolicy;
	const float LifetimeSec = (Policy == EEdenDestructionPolicy::Protected || Policy == EEdenDestructionPolicy::CosmeticOnly)
		? 8.0f
		: FMath::Max(15.0f, ResetDelay);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEdenGroundImpactActor* Impact = World->SpawnActor<AEdenGroundImpactActor>(AEdenGroundImpactActor::StaticClass(), SpawnLoc, SpawnRot, SpawnParams);
	if (Impact)
	{
		Impact->ConfigureImpact(Kind, RadiusCm, bDeformGeometry, RegionId, EffectiveReset, LifetimeSec);
		ActiveGroundImpacts.Add(Impact);
	}
	return Impact;
}

void UEdenDestructionManagerSubsystem::TrackDestroyedComponent(
	UEdenDestructibleComponent* Comp,
	FName RegionId,
	EEdenDestructionResetPolicy ResetPolicy,
	float ResetDelaySec)
{
	if (!Comp) { return; }

	FTrackedDestroyedEntry Entry;
	Entry.Comp = Comp;
	Entry.RegionId = RegionId;
	Entry.ResetPolicy = ResetPolicy;
	TrackedDestroyed.Add(Entry);

	if (ResetPolicy == EEdenDestructionResetPolicy::ResetAfterTimer && ResetDelaySec > 0.0f)
	{
		if (UWorld* World = GetWorld())
		{
			FTimerHandle Handle;
			TWeakObjectPtr<UEdenDestructibleComponent> WeakComp(Comp);
			World->GetTimerManager().SetTimer(Handle, [WeakComp]()
			{
				if (UEdenDestructibleComponent* C = WeakComp.Get())
				{
					C->Restore();
				}
			}, ResetDelaySec, false);
		}
	}
}

int32 UEdenDestructionManagerSubsystem::ResetRegion(FName RegionId)
{
	int32 RestoredCount = 0;
	for (int32 i = TrackedDestroyed.Num() - 1; i >= 0; --i)
	{
		const FTrackedDestroyedEntry& E = TrackedDestroyed[i];
		if (!E.Comp.IsValid())
		{
			TrackedDestroyed.RemoveAt(i);
			continue;
		}
		if (E.RegionId == RegionId && E.ResetPolicy != EEdenDestructionResetPolicy::PermanentSave && E.ResetPolicy != EEdenDestructionResetPolicy::QuestControlled)
		{
			E.Comp->Restore();
			TrackedDestroyed.RemoveAt(i);
			++RestoredCount;
		}
	}

	for (int32 i = ActiveGroundImpacts.Num() - 1; i >= 0; --i)
	{
		AEdenGroundImpactActor* Impact = ActiveGroundImpacts[i].Get();
		if (!Impact)
		{
			ActiveGroundImpacts.RemoveAt(i);
			continue;
		}
		if (Impact->GetRegionId() == RegionId && Impact->GetResetPolicy() != EEdenDestructionResetPolicy::PermanentSave && Impact->GetResetPolicy() != EEdenDestructionResetPolicy::QuestControlled)
		{
			Impact->Destroy();
			ActiveGroundImpacts.RemoveAt(i);
			++RestoredCount;
		}
	}

	return RestoredCount;
}

int32 UEdenDestructionManagerSubsystem::ResetAllTemporary()
{
	int32 RestoredCount = 0;
	for (int32 i = TrackedDestroyed.Num() - 1; i >= 0; --i)
	{
		const FTrackedDestroyedEntry& E = TrackedDestroyed[i];
		if (!E.Comp.IsValid())
		{
			TrackedDestroyed.RemoveAt(i);
			continue;
		}
		if (E.ResetPolicy != EEdenDestructionResetPolicy::PermanentSave && E.ResetPolicy != EEdenDestructionResetPolicy::QuestControlled)
		{
			E.Comp->Restore();
			TrackedDestroyed.RemoveAt(i);
			++RestoredCount;
		}
	}

	for (int32 i = ActiveGroundImpacts.Num() - 1; i >= 0; --i)
	{
		AEdenGroundImpactActor* Impact = ActiveGroundImpacts[i].Get();
		if (!Impact)
		{
			ActiveGroundImpacts.RemoveAt(i);
			continue;
		}
		if (Impact->GetResetPolicy() != EEdenDestructionResetPolicy::PermanentSave && Impact->GetResetPolicy() != EEdenDestructionResetPolicy::QuestControlled)
		{
			Impact->Destroy();
			ActiveGroundImpacts.RemoveAt(i);
			++RestoredCount;
		}
	}
	return RestoredCount;
}
