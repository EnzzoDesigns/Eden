#include "Environment/EdenWorldEncounterSite.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructibleStructure.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Magic/EnzzoMagicProp.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

AEdenWorldEncounterSite::AEdenWorldEncounterSite()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AEdenWorldEncounterSite::EndPlay(const EEndPlayReason::Type Reason)
{
	for (const TWeakObjectPtr<AActor>& Ptr : SpawnedActors)
	{
		if (AActor* A = Ptr.Get())
		{
			A->Destroy();
		}
	}
	SpawnedActors.Empty();
	Super::EndPlay(Reason);
}

FVector AEdenWorldEncounterSite::SnapToTerrain(const FVector& WorldPos, float ZOffset) const
{
	UWorld* World = GetWorld();
	if (!World) { return WorldPos + FVector(0.f, 0.f, ZOffset); }

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EdenSiteGroundSnap), false, this);
	const FVector Start(WorldPos.X, WorldPos.Y, WorldPos.Z + 2400.0f);
	const FVector End(WorldPos.X, WorldPos.Y, WorldPos.Z - 3200.0f);
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
	{
		return Hit.ImpactPoint + FVector(0.f, 0.f, ZOffset);
	}
	return WorldPos + FVector(0.f, 0.f, ZOffset);
}

AActor* AEdenWorldEncounterSite::SpawnDestructiblePiece(
	const TCHAR* MeshPath,
	const FVector& LocalOffset,
	const FRotator& LocalRot,
	const FVector& Scale,
	EEdenEnvMaterial Material,
	float MaxHp,
	FIntVector FragGrid,
	bool bSnapGround,
	float GroundZOffset)
{
	UWorld* World = GetWorld();
	if (!World) { return nullptr; }

	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
	if (!Mesh)
	{
		Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}
	if (!Mesh) { return nullptr; }

	const FVector BaseWorld = GetActorTransform().TransformPosition(LocalOffset);
	const FVector SpawnLoc = bSnapGround ? SnapToTerrain(BaseWorld, GroundZOffset) : BaseWorld;
	const FRotator SpawnRot = GetActorRotation() + LocalRot;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* Piece = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), SpawnLoc, SpawnRot, Params);
	if (!Piece) { return nullptr; }

	Piece->SetMobility(EComponentMobility::Movable);
	if (UStaticMeshComponent* SMC = Piece->GetStaticMeshComponent())
	{
		SMC->SetStaticMesh(Mesh);
		SMC->SetWorldScale3D(Scale);
		SMC->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		SMC->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (UEdenDestructibleComponent* Dest = NewObject<UEdenDestructibleComponent>(Piece, TEXT("SiteDestructible")))
	{
		Dest->ConfigureMaterial(Material, MaxHp, FragGrid, true);
		Dest->bHideInsteadOfDestroy = true;
		Dest->RegionId = SiteId;
		Dest->ResetPolicy = EEdenDestructionResetPolicy::ResetOnLeave;
		Dest->PolicyOverride = EEdenDestructionPolicyOverride::ForceFullDestruction;
		Dest->RegisterComponent();
	}

	SpawnedActors.Add(Piece);
	return Piece;
}

void AEdenWorldEncounterSite::BuildSite(FName InSiteId, EEdenEncounterSiteKind InKind)
{
	SiteId = InSiteId.IsNone() ? FName(*GetName()) : InSiteId;
	SiteKind = InKind;

	// Register this site as a FullDestruction + ResetOnLeave zone so explosions, craters & debris reset when player departs
	if (UWorld* World = GetWorld())
	{
		if (UEdenDestructionManagerSubsystem* Mgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>())
		{
			FEdenDestructionRegionDef Reg;
			Reg.RegionId = SiteId;
			Reg.Center = GetActorLocation();
			Reg.RadiusCm = 2400.0f;
			Reg.Policy = EEdenDestructionPolicy::FullDestruction;
			Reg.ResetPolicy = EEdenDestructionResetPolicy::ResetOnLeave;
			Reg.ResetDelaySec = 90.0f;
			Reg.Priority = 65; // Overrides surrounding wilderness/partial defaults without touching Protected cities (prio 80-100)
			Mgr->RegisterRegionDef(Reg);
		}
	}

	switch (SiteKind)
	{
	case EEdenEncounterSiteKind::EnemyCamp: BuildEnemyCamp(); break;
	case EEdenEncounterSiteKind::Cave:      BuildCave(); break;
	case EEdenEncounterSiteKind::Dungeon:   BuildDungeon(); break;
	default: break;
	}
}

void AEdenWorldEncounterSite::BuildEnemyCamp()
{
	// 3 Burnable Warlord Tents arranged around central raid clearing
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_WarTent.SM_Crimson_WarTent"),
		FVector(-420, -340, 0), FRotator(0, 35, 0), FVector(0.9f), EEdenEnvMaterial::Fabric, 1.4f, FIntVector(2, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_WarTent.SM_Crimson_WarTent"),
		FVector(440, -280, 0), FRotator(0, -140, 0), FVector(0.95f), EEdenEnvMaterial::Fabric, 1.4f, FIntVector(2, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_WarTent.SM_Crimson_WarTent"),
		FVector(40, 480, 0), FRotator(0, 180, 0), FVector(1.05f), EEdenEnvMaterial::Fabric, 1.6f, FIntVector(2, 2, 2));

	// Collapsible Fortress Watchtower & Palisade Walls
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_FortressTower.SM_Crimson_FortressTower"),
		FVector(-480, 420, 0), FRotator(0, 20, 0), FVector(0.55f), EEdenEnvMaterial::Stone, 4.5f, FIntVector(3, 2, 3));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_FortressWall.SM_Crimson_FortressWall"),
		FVector(-620, 40, 0), FRotator(0, 90, 0), FVector(0.65f), EEdenEnvMaterial::Stone, 3.6f, FIntVector(3, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_FortressWall.SM_Crimson_FortressWall"),
		FVector(620, 110, 0), FRotator(0, -85, 0), FVector(0.65f), EEdenEnvMaterial::Stone, 3.6f, FIntVector(3, 2, 2));

	// Wooden Fence Barricades & Banner Poles
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/LivingCanopy/Prototypes/SM_LivingCanopy_FenceSeg.SM_LivingCanopy_FenceSeg"),
		FVector(-180, -540, 0), FRotator(0, 10, 0), FVector(1.2f), EEdenEnvMaterial::Wood, 1.8f, FIntVector(2, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/LivingCanopy/Prototypes/SM_LivingCanopy_FenceSeg.SM_LivingCanopy_FenceSeg"),
		FVector(210, -520, 0), FRotator(0, -12, 0), FVector(1.2f), EEdenEnvMaterial::Wood, 1.8f, FIntVector(2, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/LivingCanopy/Prototypes/SM_LivingCanopy_BannerPole.SM_LivingCanopy_BannerPole"),
		FVector(-260, -480, 0), FRotator::ZeroRotator, FVector(1.1f), EEdenEnvMaterial::Wood, 1.2f, FIntVector(2, 1, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/LivingCanopy/Prototypes/SM_LivingCanopy_BannerPole.SM_LivingCanopy_BannerPole"),
		FVector(290, -460, 0), FRotator::ZeroRotator, FVector(1.1f), EEdenEnvMaterial::Wood, 1.2f, FIntVector(2, 1, 2));

	// Supply Crates & Combat Dummies in camp center
	if (UWorld* World = GetWorld())
	{
		const FVector CrateOffsets[4] = { FVector(-140, 80, 55), FVector(160, 120, 55), FVector(-80, 220, 55), FVector(120, -130, 55) };
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector Loc = SnapToTerrain(GetActorTransform().TransformPosition(CrateOffsets[i]), 55.f);
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AEnzzoMagicProp* Crate = World->SpawnActor<AEnzzoMagicProp>(AEnzzoMagicProp::StaticClass(), Loc, FRotator::ZeroRotator, P))
			{
				Crate->ConfigurePreset(i == 3 ? EEnzzoMagicPropKind::TargetDummy : EEnzzoMagicPropKind::Crate);
				SpawnedActors.Add(Crate);
			}
		}
	}
}

void AEdenWorldEncounterSite::BuildCave()
{
	// Rock-framed Cave Tunnel Entrance + Surrounding Cliff Outcrops
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_CaveTunnel.SM_Ruins_CaveTunnel"),
		FVector(0, 280, 0), FRotator(0, 0, 0), FVector(0.85f), EEdenEnvMaterial::Stone, 9.0f, FIntVector(3, 2, 3));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/FrostPeaks/SM_Frost_CliffOutcrop.SM_Frost_CliffOutcrop"),
		FVector(-520, 180, 0), FRotator(0, 40, 0), FVector(0.55f), EEdenEnvMaterial::Stone, 5.5f, FIntVector(3, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/FrostPeaks/SM_Frost_CliffOutcrop.SM_Frost_CliffOutcrop"),
		FVector(520, 220, 0), FRotator(0, -130, 0), FVector(0.55f), EEdenEnvMaterial::Stone, 5.5f, FIntVector(3, 2, 2));

	// Shatterable Crystal Spires, Stalactites & Glowing Cavern Mushrooms
	const FVector CrystalOffsets[4] = { FVector(-240, -120, 0), FVector(260, -80, 0), FVector(-140, 360, 0), FVector(180, 410, 0) };
	for (int32 i = 0; i < 4; ++i)
	{
		SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_CrystalSpire.SM_Ruins_CrystalSpire"),
			CrystalOffsets[i], FRotator(0, i * 70.f, 0), FVector(0.65f + 0.1f * (i % 2)), EEdenEnvMaterial::Ice, 1.8f, FIntVector(2, 2, 2));
	}
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_Stalactite.SM_Ruins_Stalactite"),
		FVector(-120, 120, 0), FRotator(0, 25, 0), FVector(0.75f), EEdenEnvMaterial::Stone, 2.6f, FIntVector(2, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_Stalactite.SM_Ruins_Stalactite"),
		FVector(150, 150, 0), FRotator(0, -35, 0), FVector(0.75f), EEdenEnvMaterial::Stone, 2.6f, FIntVector(2, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_GiantMushroom.SM_Ruins_GiantMushroom"),
		FVector(-320, -240, 0), FRotator::ZeroRotator, FVector(0.7f), EEdenEnvMaterial::Foliage, 1.4f, FIntVector(2, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_GiantMushroom.SM_Ruins_GiantMushroom"),
		FVector(310, -220, 0), FRotator(0, 90, 0), FVector(0.8f), EEdenEnvMaterial::Foliage, 1.4f, FIntVector(2, 2, 2));
}

void AEdenWorldEncounterSite::BuildDungeon()
{
	// Grand Portal Gate Entrance & Flanking Ruin Towers + Castle Walls
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_PortalGate.SM_Crimson_PortalGate"),
		FVector(0, -560, 0), FRotator::ZeroRotator, FVector(0.75f), EEdenEnvMaterial::Stone, 5.5f, FIntVector(3, 2, 3));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_DomeTower.SM_Ruins_DomeTower"),
		FVector(-640, -180, 0), FRotator::ZeroRotator, FVector(0.6f), EEdenEnvMaterial::Stone, 5.2f, FIntVector(3, 2, 3));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_DomeTower.SM_Ruins_DomeTower"),
		FVector(640, -180, 0), FRotator(0, 180, 0), FVector(0.6f), EEdenEnvMaterial::Stone, 5.2f, FIntVector(3, 2, 3));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/FrostPeaks/SM_Frost_CastleWall.SM_Frost_CastleWall"),
		FVector(-580, 340, 0), FRotator(0, 45, 0), FVector(0.65f), EEdenEnvMaterial::Stone, 4.2f, FIntVector(3, 2, 2));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/FrostPeaks/SM_Frost_CastleWall.SM_Frost_CastleWall"),
		FVector(580, 340, 0), FRotator(0, -45, 0), FVector(0.65f), EEdenEnvMaterial::Stone, 4.2f, FIntVector(3, 2, 2));

	// Arcane Obsidian & Crystal Pylons
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_ObsidianSpire.SM_Crimson_ObsidianSpire"),
		FVector(-280, -320, 0), FRotator::ZeroRotator, FVector(0.65f), EEdenEnvMaterial::Stone, 3.0f, FIntVector(2, 2, 3));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_World_v1_3_Assets/CrimsonBadlands/SM_Crimson_ObsidianSpire.SM_Crimson_ObsidianSpire"),
		FVector(280, -320, 0), FRotator::ZeroRotator, FVector(0.65f), EEdenEnvMaterial::Stone, 3.0f, FIntVector(2, 2, 3));
	SpawnDestructiblePiece(TEXT("/Game/Maps/Eden_UndergroundRuins_Assets/SM_Ruins_CrystalSpire.SM_Ruins_CrystalSpire"),
		FVector(0, 560, 0), FRotator::ZeroRotator, FVector(0.85f), EEdenEnvMaterial::Ice, 2.2f, FIntVector(2, 2, 2));

	// Central Modular Collapsible Dungeon Sanctum (walls, pillars, windows, roof — breaking pillars collapses roof!)
	if (UWorld* World = GetWorld())
	{
		const FVector SanctumLoc = SnapToTerrain(GetActorTransform().TransformPosition(FVector(0, 120, 0)), 0.f);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AEdenDestructibleStructure* Sanctum = World->SpawnActor<AEdenDestructibleStructure>(AEdenDestructibleStructure::StaticClass(), SanctumLoc, GetActorRotation(), P))
		{
			SpawnedActors.Add(Sanctum);
		}
	}
}
