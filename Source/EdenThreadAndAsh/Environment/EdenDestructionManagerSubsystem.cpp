#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenDestructionRegionVolume.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenGroundImpactActor.h"
#include "World/EdenRegionSubsystem.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Magic/EnzzoMagicProp.h"
#include "Magic/EnzzoMagicPropSubsystem.h"
#include "Engine/OverlapResult.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"

void UEdenDestructionManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SeedDefaultEdenRegions();
	LoadPermanentDestructionState();
}

void UEdenDestructionManagerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsGameWorld())
	{
		InWorld.GetTimerManager().SetTimer(
			PlayerRegionPollTimer,
			this,
			&UEdenDestructionManagerSubsystem::PollPlayerRegionForReset,
			1.0f,
			true);
	}
}

void UEdenDestructionManagerSubsystem::Deinitialize()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(PlayerRegionPollTimer);
	}
	RegionDefs.Empty();
	Volumes.Empty();
	TrackedDestroyed.Empty();
	TrackedInstances.Empty();
	ActiveGroundImpacts.Empty();
	EncounterSites.Empty();
	SpawnedEncounterSites.Empty();
	bSeededPlayerNearbySites = false;
	PermanentDestroyedKeys.Empty();
	Super::Deinitialize();
}

bool UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(
	FName RegionKey,
	FName LocationId,
	const FString& LocationKind,
	EEdenDestructionPolicy& OutPolicy,
	EEdenDestructionResetPolicy& OutResetPolicy,
	float& OutResetDelaySec)
{
	const FString LocStr = LocationId.ToString().ToLower();
	const FString KindStr = LocationKind.ToLower();
	const FString RegStr = RegionKey.ToString().ToLower();

	// 1. FULL DESTRUCTION: Enemy camps, strongholds, caves, dungeons, monster territories
	if (KindStr == TEXT("cave")
		|| LocStr.Contains(TEXT("warlord"))
		|| LocStr.Contains(TEXT("obsidianstronghold"))
		|| LocStr.Contains(TEXT("emberscape"))
		|| LocStr.Contains(TEXT("bonespires"))
		|| LocStr.Contains(TEXT("cavern"))
		|| LocStr.Contains(TEXT("dungeon")))
	{
		OutPolicy = EEdenDestructionPolicy::FullDestruction;
		OutResetPolicy = EEdenDestructionResetPolicy::ResetOnLeave;
		OutResetDelaySec = 120.0f;
		return true;
	}

	// 2. PARTIAL DESTRUCTION: Ruins, combat arenas, friendly outposts & city outskirts
	if (KindStr == TEXT("ruin")
		|| LocStr.Contains(TEXT("ruin"))
		|| LocStr.Contains(TEXT("arena"))
		|| LocStr.Contains(TEXT("stormaltar"))
		|| LocStr.Contains(TEXT("forestwardens"))
		|| LocStr.Contains(TEXT("northridge"))
		|| LocStr.Contains(TEXT("glacialwatchtower"))
		|| LocStr.Contains(TEXT("ashenforge")))
	{
		OutPolicy = EEdenDestructionPolicy::PartialDestruction;
		OutResetPolicy = LocStr.Contains(TEXT("arena")) || KindStr == TEXT("ruin")
			? EEdenDestructionResetPolicy::ResetOnLeave
			: EEdenDestructionResetPolicy::ResetAfterTimer;
		OutResetDelaySec = 90.0f;
		return true;
	}

	// 3. PROTECTED: Cities, villages, towns, shrines, palaces, safe havens, story hubs
	if (KindStr == TEXT("town")
		|| KindStr == TEXT("village")
		|| KindStr == TEXT("shrine")
		|| LocStr.Contains(TEXT("palace"))
		|| LocStr.Contains(TEXT("market"))
		|| LocStr.Contains(TEXT("boughhaven"))
		|| LocStr.Contains(TEXT("reclaimedhaven"))
		|| LocStr.Contains(TEXT("monastery"))
		|| LocStr.Contains(TEXT("mistfalltown"))
		|| LocStr.Contains(TEXT("skywardfortress"))
		|| RegStr == TEXT("riverheart_capital")
		|| RegStr == TEXT("mistfall_palace")
		|| RegStr == TEXT("mistfall")
		|| RegStr == TEXT("bayhold"))
	{
		OutPolicy = EEdenDestructionPolicy::Protected;
		OutResetPolicy = EEdenDestructionResetPolicy::ResetAfterTimer;
		OutResetDelaySec = 10.0f;
		return true;
	}

	// 4. Wilderness biomes -> FullDestruction
	if (!RegStr.IsEmpty() && RegStr != TEXT("none"))
	{
		OutPolicy = EEdenDestructionPolicy::FullDestruction;
		OutResetPolicy = EEdenDestructionResetPolicy::PersistUntilReload;
		OutResetDelaySec = 120.0f;
		return true;
	}
	return false;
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

	// Query real Eden_World_v1_3 EdenRegions.json + DT_MapPOI data (priority 40: overrides wilderness default,
	// while explicit placed AEdenDestructionRegionVolumes with higher priority still override!)
	if (const UWorld* World = GetWorld())
	{
		if (const UEdenRegionSubsystem* RegionSub = World->GetSubsystem<UEdenRegionSubsystem>(); RegionSub && RegionSub->IsActive())
		{
			const FEdenRegionData& Data = RegionSub->GetData();
			const int32 RegId = Data.SampleRegionId(WorldLocation.X, WorldLocation.Y);
			const FEdenRegionDef* Reg = Data.GetRegion(RegId);
			const FEdenLocationDef* Loc = Data.FindLocation(WorldLocation.X, WorldLocation.Y);
			const FName RegKey = Reg ? Reg->Key : NAME_None;
			const FName LocId = Loc ? Loc->Id : NAME_None;
			const FString LocKind = Loc ? Loc->Kind : FString();

			EEdenDestructionPolicy WorldPolicy;
			EEdenDestructionResetPolicy WorldReset;
			float WorldDelay = 120.0f;
			if (ClassifyEdenWorldLocationPolicy(RegKey, LocId, LocKind, WorldPolicy, WorldReset, WorldDelay))
			{
				const int32 WorldPrio = (WorldPolicy == EEdenDestructionPolicy::Protected) ? 80 : 40;
				if (WorldPrio >= BestPriority)
				{
					BestPriority = WorldPrio;
					OutRegionId = !LocId.IsNone() ? LocId : (!RegKey.IsNone() ? RegKey : TEXT("Eden_Wilderness"));
					OutPolicy = WorldPolicy;
					OutResetPolicy = WorldReset;
					OutResetDelaySec = WorldDelay;
				}
			}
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

	// Skip massive terrain / floor / skybox / landscape-scale meshes so we never delete the ground,
	// while allowing full enemy-camp walls, towers, war tents, and ruin structures (up to 3600cm) in FullDestruction zones
	const FBoxSphereBounds Bounds = SMC->Bounds;
	const FVector Ext = Bounds.BoxExtent;
	const float MaxDim = Ext.GetMax();
	const float MaxAllowedExtent = (Policy == EEdenDestructionPolicy::FullDestruction) ? 3600.0f : 1800.0f;
	if (MaxDim > MaxAllowedExtent || (Ext.X > 1400.0f && Ext.Y > 1400.0f && Ext.Z < 140.0f))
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

	// Scale fracture grid by real asset size (2x2x2 for props/tents, 3x2x3 for fortress walls & towers; MAX_FRAGMENTS=60 enforced globally)
	FIntVector Grid(2, 2, 2);
	if (UStaticMeshComponent* SMC = HitActor->FindComponentByClass<UStaticMeshComponent>())
	{
		if (SMC->Bounds.BoxExtent.GetMax() > 350.0f)
		{
			Grid = FIntVector(3, 2, 3);
		}
	}
	DynamicComp->ConfigureMaterial(AutoMat, AutoHp, Grid, true);
	DynamicComp->bHideInsteadOfDestroy = true; // Safe restoration when leaving region or timer expires
	DynamicComp->RegionId = RegionId;
	DynamicComp->ResetPolicy = ResetPolicy;
	DynamicComp->RegisterComponent();

	return DynamicComp->ApplyEnvironmentalDamage(Event);
}

int32 UEdenDestructionManagerSubsystem::ApplyRadialInstancedDestruction(
	const FVector& Origin,
	float RadiusCm,
	const FEdenEnvDamageEvent& Event)
{
	UWorld* World = GetWorld();
	if (!World || RadiusCm <= 10.0f || Event.RawAmount <= 0.0f) { return 0; }

	FName RegionId;
	EEdenDestructionPolicy Policy;
	EEdenDestructionResetPolicy ResetPolicy;
	float ResetDelay = 90.0f;
	QueryRegionContext(Origin, RegionId, Policy, ResetPolicy, ResetDelay);

	if (Policy == EEdenDestructionPolicy::Protected || Policy == EEdenDestructionPolicy::CosmeticOnly)
	{
		return 0;
	}

	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EdenInstancedDestruction), false);
	World->OverlapMultiByObjectType(Hits, Origin, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(RadiusCm), Query);

	TSet<UInstancedStaticMeshComponent*> SeenISMs;
	int32 DestroyedCount = 0;
	constexpr int32 MaxInstancesPerBlast = 8; // 60 FPS guardrail

	for (const FOverlapResult& H : Hits)
	{
		if (DestroyedCount >= MaxInstancesPerBlast) { break; }
		UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(H.GetComponent());
		if (!ISM || !ISM->GetStaticMesh() || SeenISMs.Contains(ISM)) { continue; }
		SeenISMs.Add(ISM);

		FString Token = ISM->GetStaticMesh()->GetName() + TEXT(" ") + ISM->GetName();
		if (UMaterialInterface* M0 = ISM->GetMaterial(0)) { Token += TEXT(" ") + M0->GetName(); }
		const FString Lower = Token.ToLower();
		// Skip tiny ground-cover grass blades so blasts break real trees, bushes, boulders, rocks, and props
		if (Lower.Contains(TEXT("grass")) || Lower.Contains(TEXT("flower")) || Lower.Contains(TEXT("clover")) || Lower.Contains(TEXT("pebble")))
		{
			continue;
		}

		const EEdenEnvMaterial Mat = FEdenEnvMaterialRules::ClassifyMaterialFromName(Token);
		// In PartialDestruction, only break foliage/wood/ice/glass/fabric instances (keep big stone outcrops intact)
		if (Policy == EEdenDestructionPolicy::PartialDestruction
			&& Mat != EEdenEnvMaterial::Foliage && Mat != EEdenEnvMaterial::Wood && Mat != EEdenEnvMaterial::Ice && Mat != EEdenEnvMaterial::Glass && Mat != EEdenEnvMaterial::Fabric)
		{
			continue;
		}

		const TArray<int32> OverlappingIndices = ISM->GetInstancesOverlappingSphere(Origin, RadiusCm, true);
		for (int32 InstIdx : OverlappingIndices)
		{
			if (DestroyedCount >= MaxInstancesPerBlast) { break; }
			FTransform WorldXf;
			if (!ISM->GetInstanceTransform(InstIdx, WorldXf, true)) { continue; }
			if (WorldXf.GetScale3D().GetMax() < 0.02f) { continue; } // Already destroyed

			// Collapse this single instance to zero scale (zero index shift, 100% restorable!)
			FTransform HiddenXf = WorldXf;
			HiddenXf.SetScale3D(FVector::ZeroVector);
			ISM->UpdateInstanceTransform(InstIdx, HiddenXf, true, true, true);

			FTrackedDestroyedInstance Track;
			Track.ISM = ISM;
			Track.InstanceIndex = InstIdx;
			Track.OriginalWorldTransform = WorldXf;
			Track.RegionId = RegionId;
			Track.ResetPolicy = ResetPolicy;
			TrackedInstances.Add(Track);

			// Spawn 4 flying debris fragments at the exact tree/rock position (capped by MAX_FRAGMENTS = 60)
			if (UEnzzoMagicPropSubsystem* FragSub = World->GetSubsystem<UEnzzoMagicPropSubsystem>())
			{
				const FVector Center = WorldXf.GetLocation() + FVector(0.f, 0.f, 70.f);
				const FVector CellSize(48.f, 48.f, 65.f);
				const FLinearColor Tint = FEdenEnvMaterialRules::DefaultTintForMaterial(Mat) * 0.85f;
				const FVector Offsets[4] = { FVector(24, 24, 20), FVector(-24, 24, 45), FVector(24, -24, 70), FVector(-24, -24, 30) };
				for (int32 f = 0; f < 4; ++f)
				{
					FActorSpawnParameters FragParams;
					FragParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (AEnzzoMagicProp* Frag = World->SpawnActor<AEnzzoMagicProp>(AEnzzoMagicProp::StaticClass(), Center + Offsets[f], WorldXf.GetRotation().Rotator(), FragParams))
					{
						Frag->ConfigureFragment(CellSize, Tint, 10.0f, FVector::ZeroVector, Origin);
						FragSub->RegisterFragment(Frag);
					}
				}
			}
			++DestroyedCount;
		}
	}

	return DestroyedCount;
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

	for (int32 i = TrackedInstances.Num() - 1; i >= 0; --i)
	{
		const FTrackedDestroyedInstance& Inst = TrackedInstances[i];
		if (!Inst.ISM.IsValid()) { TrackedInstances.RemoveAt(i); continue; }
		if (Inst.RegionId == RegionId && Inst.ResetPolicy != EEdenDestructionResetPolicy::PermanentSave && Inst.ResetPolicy != EEdenDestructionResetPolicy::QuestControlled)
		{
			Inst.ISM->UpdateInstanceTransform(Inst.InstanceIndex, Inst.OriginalWorldTransform, true, true, true);
			TrackedInstances.RemoveAt(i);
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
	for (int32 i = TrackedInstances.Num() - 1; i >= 0; --i)
	{
		const FTrackedDestroyedInstance& Inst = TrackedInstances[i];
		if (!Inst.ISM.IsValid()) { TrackedInstances.RemoveAt(i); continue; }
		if (Inst.ResetPolicy != EEdenDestructionResetPolicy::PermanentSave && Inst.ResetPolicy != EEdenDestructionResetPolicy::QuestControlled)
		{
			Inst.ISM->UpdateInstanceTransform(Inst.InstanceIndex, Inst.OriginalWorldTransform, true, true, true);
			TrackedInstances.RemoveAt(i);
			++RestoredCount;
		}
	}
	return RestoredCount;
}

void UEdenDestructionManagerSubsystem::PollPlayerRegionForReset()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (APawn* P = PC->GetPawn())
		{
			const FVector Loc = P->GetActorLocation();
			if (!bSeededPlayerNearbySites)
			{
				bSeededPlayerNearbySites = true;
				SeedWorldEncounterSites(Loc);
			}
			UpdateLazyEncounterSites(Loc);
			NotifyPlayerLocation(Loc);
		}
	}
}

void UEdenDestructionManagerSubsystem::SeedWorldEncounterSites(const FVector& PlayerSpawnAnchor)
{
	auto AddSite = [this](FName Id, const TCHAR* Name, EEdenEncounterSiteKind Kind, const FVector& Loc)
	{
		FEdenEncounterSiteDef Def;
		Def.SiteId = Id;
		Def.DisplayName = Name;
		Def.Kind = Kind;
		Def.WorldLocation = Loc;
		Def.RegionRadiusCm = 2400.0f;
		Def.bSpawned = false;
		EncounterSites.Add(Def);
	};

	// 3 immediately explorable sites near the player's starting region (NE Enemy Camp, NW Crystal Cave, SE Ruined Dungeon)
	AddSite(TEXT("Camp_BorderRaiders"),    TEXT("Border Raider Camp"),       EEdenEncounterSiteKind::EnemyCamp, PlayerSpawnAnchor + FVector(3200.f, 2400.f, 0.f));
	AddSite(TEXT("Cave_GlowrootGrotto"),   TEXT("Glowroot Crystal Cave"),    EEdenEncounterSiteKind::Cave,      PlayerSpawnAnchor + FVector(-3600.f, 2800.f, 0.f));
	AddSite(TEXT("Dungeon_AshSanctum"),    TEXT("Ashblade Ruined Sanctum"),  EEdenEncounterSiteKind::Dungeon,   PlayerSpawnAnchor + FVector(3800.f, -3400.f, 0.f));

	// 6 additional wilderness sites across Eden_World_v1_3 (lazy-spawned when player explores within 85m)
	AddSite(TEXT("Camp_WarlordVanguard"),  TEXT("Warlord Vanguard Camp"),    EEdenEncounterSiteKind::EnemyCamp, PlayerSpawnAnchor + FVector(9500.f, 6500.f, 0.f));
	AddSite(TEXT("Camp_AshMarauders"),     TEXT("Ash Marauder Outpost"),     EEdenEncounterSiteKind::EnemyCamp, PlayerSpawnAnchor + FVector(-9200.f, -6800.f, 0.f));
	AddSite(TEXT("Cave_FrostfangHollow"),  TEXT("Frostfang Ice Cave"),       EEdenEncounterSiteKind::Cave,      PlayerSpawnAnchor + FVector(-8400.f, 7600.f, 0.f));
	AddSite(TEXT("Cave_ObsidianVault"),    TEXT("Obsidian Hollow Cavern"),   EEdenEncounterSiteKind::Cave,      PlayerSpawnAnchor + FVector(8800.f, -8200.f, 0.f));
	AddSite(TEXT("Dungeon_SunkenCrypt"),   TEXT("Sunken Obsidian Dungeon"),  EEdenEncounterSiteKind::Dungeon,   PlayerSpawnAnchor + FVector(-11000.f, 2200.f, 0.f));
	AddSite(TEXT("Dungeon_CrimsonCitadel"),TEXT("Crimson Citadel Ruins"),    EEdenEncounterSiteKind::Dungeon,   PlayerSpawnAnchor + FVector(11500.f, -1800.f, 0.f));
}

void UEdenDestructionManagerSubsystem::UpdateLazyEncounterSites(const FVector& PlayerLocation)
{
	constexpr float SpawnDistSq = 8500.0f * 8500.0f; // 85m streaming radius so terrain is already loaded
	for (FEdenEncounterSiteDef& Def : EncounterSites)
	{
		if (Def.bSpawned) { continue; }
		if (FVector::DistSquared2D(PlayerLocation, Def.WorldLocation) <= SpawnDistSq)
		{
			// Never spawn a FullDestruction site inside a Protected city/settlement
			if (QueryPolicyAtLocation(Def.WorldLocation) == EEdenDestructionPolicy::Protected)
			{
				Def.bSpawned = true;
				continue;
			}
			Def.bSpawned = true;
			SpawnEncounterSiteAt(Def.SiteId, Def.Kind, Def.WorldLocation);
		}
	}
}

AEdenWorldEncounterSite* UEdenDestructionManagerSubsystem::SpawnEncounterSiteAt(FName SiteId, EEdenEncounterSiteKind Kind, const FVector& WorldLocation)
{
	UWorld* World = GetWorld();
	if (!World) { return nullptr; }

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEdenWorldEncounterSite* Site = World->SpawnActor<AEdenWorldEncounterSite>(AEdenWorldEncounterSite::StaticClass(), WorldLocation, FRotator::ZeroRotator, Params);
	if (Site)
	{
		Site->BuildSite(SiteId, Kind);
		SpawnedEncounterSites.Add(Site);
	}
	return Site;
}

void UEdenDestructionManagerSubsystem::NotifyPlayerLocation(const FVector& PlayerLocation)
{
	FName NewRegionId;
	EEdenDestructionPolicy NewPolicy;
	EEdenDestructionResetPolicy NewReset;
	float NewDelay = 0.0f;
	QueryRegionContext(PlayerLocation, NewRegionId, NewPolicy, NewReset, NewDelay);

	if (!ActivePlayerRegionId.IsNone() && ActivePlayerRegionId != NewRegionId)
	{
		if (ActivePlayerResetPolicy == EEdenDestructionResetPolicy::ResetOnLeave)
		{
			ResetRegion(ActivePlayerRegionId);
		}
	}
	ActivePlayerRegionId = NewRegionId;
	ActivePlayerResetPolicy = NewReset;
}

FString UEdenDestructionManagerSubsystem::ResolvePersistenceFilePath(const FString& OverrideFilePath) const
{
	if (!OverrideFilePath.IsEmpty())
	{
		return OverrideFilePath;
	}
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames/EdenDestructionState.json"));
}

void UEdenDestructionManagerSubsystem::MarkActorPermanentlyDestroyed(FName PersistentKey)
{
	if (!PersistentKey.IsNone())
	{
		PermanentDestroyedKeys.Add(PersistentKey);
	}
}

bool UEdenDestructionManagerSubsystem::SavePermanentDestructionState(const FString& OverrideFilePath) const
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FName& Key : PermanentDestroyedKeys)
	{
		Arr.Add(MakeShared<FJsonValueString>(Key.ToString()));
	}
	Root->SetArrayField(TEXT("permanent_destroyed"), Arr);

	FString OutJson;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
	if (!FJsonSerializer::Serialize(Root, Writer))
	{
		return false;
	}
	const FString Path = ResolvePersistenceFilePath(OverrideFilePath);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	return FFileHelper::SaveStringToFile(OutJson, *Path);
}

bool UEdenDestructionManagerSubsystem::LoadPermanentDestructionState(const FString& OverrideFilePath)
{
	const FString Path = ResolvePersistenceFilePath(OverrideFilePath);
	FString Raw;
	if (!FFileHelper::LoadFileToString(Raw, *Path))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}
	PermanentDestroyedKeys.Empty();
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (Root->TryGetArrayField(TEXT("permanent_destroyed"), Arr) && Arr)
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			if (V.IsValid() && V->Type == EJson::String)
			{
				PermanentDestroyedKeys.Add(FName(*V->AsString()));
			}
		}
	}
	return true;
}
