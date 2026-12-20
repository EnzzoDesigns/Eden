#include "Magic/EnzzoMagicProp.h"
#include "Magic/EnzzoMagicPropSubsystem.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AEnzzoMagicProp::AEnzzoMagicProp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PropMesh"));
	RootComponent = MeshComponent;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		MeshComponent->SetStaticMesh(CubeFinder.Object);
	}

	MeshComponent->SetSimulatePhysics(true);
	MeshComponent->SetCollisionObjectType(ECC_PhysicsBody);
	MeshComponent->SetCollisionProfileName(TEXT("PhysicsActor"));
	MeshComponent->SetLinearDamping(0.08f);
	MeshComponent->SetAngularDamping(0.35f);
	MeshComponent->BodyInstance.bUseCCD = true;

	DestructibleComponent = CreateDefaultSubobject<UEdenDestructibleComponent>(TEXT("EnvDestructible"));
}

void AEnzzoMagicProp::BeginPlay()
{
	Super::BeginPlay();
	if (!DynamicMaterial && MeshComponent)
	{
		DynamicMaterial = MeshComponent->CreateAndSetMaterialInstanceDynamic(0);
		UpdateDamageMaterial();
	}
}

FIntVector AEnzzoMagicProp::FragmentGridForKind(EEnzzoMagicPropKind Kind)
{
	// Matches props.ts line 286: pillar -> [1, 4, 1] (4 vertical segments), crate -> [2, 3, 1] (6 fragments).
	// In UE5 Z-up, vertical axis is Z.
	if (Kind == EEnzzoMagicPropKind::Pillar)
	{
		return FIntVector(1, 1, 4);
	}
	return FIntVector(2, 1, 3);
}

void AEnzzoMagicProp::ConfigurePreset(EEnzzoMagicPropKind InKind)
{
	PropKind = InKind;
	bIsBroken = false;

	UStaticMesh* CubeMesh   = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* CrateMesh  = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LowPolyMarket/Meshes/SM_Box_01.SM_Box_01"));
	UStaticMesh* RockMesh   = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LowPolyMarket/Meshes/SM_Rock_02.SM_Rock_02"));

	UMaterialInterface* StoneMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LowPolyMarket/Materials/M_Rock_Master.M_Rock_Master"));
	UMaterialInterface* LeafMat  = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LowPolyMarket/Materials/M_Leaf_Master.M_Leaf_Master"));
	UMaterialInterface* IceMat   = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maps/Eden_World_v1_3_Assets/FrostPeaks/M_Frost_SnowPeak.M_Frost_SnowPeak"));
	UMaterialInterface* BarkMat  = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LowPolyMarket/Materials/M_Bark_Master.M_Bark_Master"));

	FVector SizeCm(110.0f, 110.0f, 110.0f);
	float MassKg = 40.0f;
	bool bCustomMeshScale = false;

	switch (InKind)
	{
	case EEnzzoMagicPropKind::Crate:
		PropLabel = TEXT("Crate");
		SizeCm = FVector(110.0f, 110.0f, 110.0f);
		MaxHp = FEnzzoMagicLabConfig::CrateHp;
		CurrentHp = MaxHp;
		bFragile = true;
		BaseColor = FLinearColor(0.71f, 0.50f, 0.25f, 1.0f);
		MassKg = 35.0f;
		if (CrateMesh) { MeshComponent->SetStaticMesh(CrateMesh); MeshComponent->SetWorldScale3D(FVector(1.35f)); bCustomMeshScale = true; }
		else if (CubeMesh) { MeshComponent->SetStaticMesh(CubeMesh); if (BarkMat) { MeshComponent->SetMaterial(0, BarkMat); } }
		break;

	case EEnzzoMagicPropKind::Pillar:
		PropLabel = TEXT("Stone pillar");
		SizeCm = FVector(90.0f, 90.0f, 340.0f);
		MaxHp = FEnzzoMagicLabConfig::PillarHp;
		CurrentHp = MaxHp;
		bFragile = true;
		BaseColor = FLinearColor(0.73f, 0.71f, 0.66f, 1.0f);
		MassKg = 110.0f;
		if (CubeMesh) { MeshComponent->SetStaticMesh(CubeMesh); if (StoneMat) { MeshComponent->SetMaterial(0, StoneMat); } }
		break;

	case EEnzzoMagicPropKind::Rock:
		PropLabel = TEXT("Rock");
		SizeCm = FVector(96.0f, 96.0f, 96.0f);
		MaxHp = 1.0f;
		CurrentHp = 1.0f;
		bFragile = false;
		BaseColor = FLinearColor(0.54f, 0.56f, 0.59f, 1.0f);
		MassKg = 60.0f;
		if (RockMesh) { MeshComponent->SetStaticMesh(RockMesh); MeshComponent->SetWorldScale3D(FVector(1.1f)); bCustomMeshScale = true; }
		else if (SphereMesh) { MeshComponent->SetStaticMesh(SphereMesh); if (StoneMat) { MeshComponent->SetMaterial(0, StoneMat); } }
		break;

	case EEnzzoMagicPropKind::TargetDummy:
		PropLabel = TEXT("Target dummy");
		SizeCm = FVector(100.0f, 100.0f, 220.0f);
		MaxHp = 1.0f;
		CurrentHp = 1.0f;
		bFragile = false;
		BaseColor = FLinearColor(0.85f, 0.71f, 0.35f, 1.0f);
		MassKg = 80.0f;
		if (CubeMesh) { MeshComponent->SetStaticMesh(CubeMesh); if (BarkMat) { MeshComponent->SetMaterial(0, BarkMat); } }
		break;

	case EEnzzoMagicPropKind::MetalCrate:
		PropLabel = TEXT("Metal crate");
		SizeCm = FVector(110.0f, 110.0f, 110.0f);
		MaxHp = 5.0f;
		CurrentHp = MaxHp;
		bFragile = true;
		BaseColor = FEdenEnvMaterialRules::DefaultTintForMaterial(EEdenEnvMaterial::Metal);
		MassKg = 95.0f;
		if (CubeMesh) { MeshComponent->SetStaticMesh(CubeMesh); if (StoneMat) { MeshComponent->SetMaterial(0, StoneMat); } }
		break;

	case EEnzzoMagicPropKind::IceBlock:
		PropLabel = TEXT("Ice block");
		SizeCm = FVector(115.0f, 115.0f, 115.0f);
		MaxHp = 2.0f;
		CurrentHp = MaxHp;
		bFragile = true;
		BaseColor = FEdenEnvMaterialRules::DefaultTintForMaterial(EEdenEnvMaterial::Ice);
		MassKg = 45.0f;
		if (CubeMesh) { MeshComponent->SetStaticMesh(CubeMesh); if (IceMat) { MeshComponent->SetMaterial(0, IceMat); } }
		break;

	case EEnzzoMagicPropKind::FoliageCluster:
		PropLabel = TEXT("Foliage brush");
		SizeCm = FVector(130.0f, 130.0f, 110.0f);
		MaxHp = 1.0f;
		CurrentHp = MaxHp;
		bFragile = true;
		BaseColor = FEdenEnvMaterialRules::DefaultTintForMaterial(EEdenEnvMaterial::Foliage);
		MassKg = 12.0f;
		if (SphereMesh) { MeshComponent->SetStaticMesh(SphereMesh); if (LeafMat) { MeshComponent->SetMaterial(0, LeafMat); } }
		break;

	default:
		PropLabel = TEXT("Fragment");
		bFragile = false;
		break;
	}

	if (DestructibleComponent)
	{
		switch (InKind)
		{
		case EEnzzoMagicPropKind::Crate:          DestructibleComponent->ConfigureMaterial(EEdenEnvMaterial::Wood, MaxHp, FIntVector(2, 1, 3), true); break;
		case EEnzzoMagicPropKind::Pillar:         DestructibleComponent->ConfigureMaterial(EEdenEnvMaterial::Stone, MaxHp, FIntVector(1, 1, 4), true); break;
		case EEnzzoMagicPropKind::Rock:           DestructibleComponent->ConfigureMaterial(EEdenEnvMaterial::Earth, 6.0f, FIntVector(2, 1, 2), true); break;
		case EEnzzoMagicPropKind::MetalCrate:     DestructibleComponent->ConfigureMaterial(EEdenEnvMaterial::Metal, MaxHp, FIntVector(2, 1, 2), true); break;
		case EEnzzoMagicPropKind::IceBlock:       DestructibleComponent->ConfigureMaterial(EEdenEnvMaterial::Ice, MaxHp, FIntVector(2, 2, 2), true); break;
		case EEnzzoMagicPropKind::FoliageCluster: DestructibleComponent->ConfigureMaterial(EEdenEnvMaterial::Foliage, MaxHp, FIntVector(2, 1, 2), true); break;
		default: break;
		}
	}

	HalfExtentsCm = SizeCm * 0.5f;
	if (!bCustomMeshScale)
	{
		MeshComponent->SetWorldScale3D(SizeCm / 100.0f);
	}
	MeshComponent->SetMassOverrideInKg(NAME_None, MassKg, true);
	MeshComponent->SetSimulatePhysics(true);

	DynamicMaterial = MeshComponent->CreateAndSetMaterialInstanceDynamic(0);
	UpdateDamageMaterial();
}

void AEnzzoMagicProp::ConfigureFragment(
	const FVector& InSizeCm,
	const FLinearColor& InColor,
	float InMassKg,
	const FVector& InitialLinearVel,
	const FVector& ExplosionOrigin)
{
	PropKind = EEnzzoMagicPropKind::Fragment;
	PropLabel = TEXT("Fragment");
	bFragile = false;
	MaxHp = 1.0f;
	CurrentHp = 1.0f;
	BaseColor = InColor;
	HalfExtentsCm = InSizeCm * 0.5f;

	// Scale slightly down (0.94) so fragments separate cleanly without initial interpenetration (props.ts line 313).
	MeshComponent->SetWorldScale3D((InSizeCm * 0.94f) / 100.0f);
	MeshComponent->SetLinearDamping(0.1f);
	MeshComponent->SetAngularDamping(0.4f);
	MeshComponent->SetMassOverrideInKg(NAME_None, FMath::Max(4.0f, InMassKg), true);
	MeshComponent->SetSimulatePhysics(true);
	MeshComponent->SetPhysicsLinearVelocity(InitialLinearVel, false);

	// Ejection impulse matching props.ts lines 327-335
	FVector Away = GetActorLocation() - ExplosionOrigin;
	Away.Z += 60.0f;
	if (Away.SizeSquared() < 1.0f)
	{
		Away = FVector::UpVector;
	}
	Away.Normalize();
	const float EjectSpeedCm = (2.5f + FMath::FRand() * 3.0f) * 100.0f;
	MeshComponent->AddImpulse(Away * EjectSpeedCm, NAME_None, true);

	const FVector Torque(
		FMath::FRandRange(-0.2f, 0.2f) * 10.0f,
		FMath::FRandRange(-0.2f, 0.2f) * 10.0f,
		FMath::FRandRange(-0.2f, 0.2f) * 10.0f);
	MeshComponent->AddAngularImpulseInRadians(Torque, NAME_None, true);

	DynamicMaterial = MeshComponent->CreateAndSetMaterialInstanceDynamic(0);
	UpdateDamageMaterial();
}

FVector AEnzzoMagicProp::GetMagicPropCenterWorld() const
{
	return MeshComponent ? MeshComponent->Bounds.Origin : GetActorLocation();
}

UPrimitiveComponent* AEnzzoMagicProp::GetMagicPropPhysicsPrimitive() const
{
	return MeshComponent;
}

bool AEnzzoMagicProp::ApplyMagicPropDamage(float Amount, const FVector& ExplosionOrigin)
{
	if (bIsBroken || Amount <= 0.0f)
	{
		return false;
	}

	FlashRemaining = 0.18f;
	SetActorTickEnabled(true);

	if (PropKind == EEnzzoMagicPropKind::TargetDummy)
	{
		const int32 Points = FMath::RoundToInt(Amount * 10.0f);
		AccumulatedDummyDamage += Points;
		if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
		{
			if (UEnzzoMagicComponent* Magic = PlayerPawn->FindComponentByClass<UEnzzoMagicComponent>())
			{
				Magic->NotifyDummyDamage(Points);
			}
		}
		UpdateDamageMaterial();
		return false;
	}

	if (!bFragile)
	{
		UpdateDamageMaterial();
		return false;
	}

	const FEnzzoDamageResult Res = FEnzzoMagicRules::ApplyPropDamage(CurrentHp, Amount);
	CurrentHp = Res.RemainingHp;
	if (Res.bBroken)
	{
		BreakApart(ExplosionOrigin);
		return true;
	}

	UpdateDamageMaterial();
	return false;
}

void AEnzzoMagicProp::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (FlashRemaining > 0.0f)
	{
		FlashRemaining = FMath::Max(0.0f, FlashRemaining - DeltaTime);
		UpdateDamageMaterial();
	}
	if (FlashRemaining <= 0.0f)
	{
		SetActorTickEnabled(false);
	}
}

void AEnzzoMagicProp::UpdateDamageMaterial()
{
	if (!DynamicMaterial)
	{
		return;
	}
	const float Wear = (bFragile && MaxHp > 0.0f) ? (1.0f - CurrentHp / MaxHp) * 0.65f : 0.0f;
	const FLinearColor DamagedColor(0.35f, 0.16f, 0.10f, 1.0f); // COLORS.damaged 0x5a2a1a
	const FLinearColor Tinted = FMath::Lerp(BaseColor, DamagedColor, Wear);
	DynamicMaterial->SetVectorParameterValue(TEXT("BaseColor"), Tinted);
	DynamicMaterial->SetVectorParameterValue(TEXT("Color"), Tinted);
	DynamicMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), FlashRemaining > 0.0f ? FLinearColor(0.35f, 0.35f, 0.35f, 1.0f) : FLinearColor::Black);
}

void AEnzzoMagicProp::BreakApart(const FVector& ExplosionOrigin)
{
	if (bIsBroken)
	{
		return;
	}
	bIsBroken = true;

	UWorld* World = GetWorld();
	if (!World)
	{
		Destroy();
		return;
	}

	const FIntVector Grid = FragmentGridForKind(PropKind);
	const FVector FullSize = HalfExtentsCm * 2.0f;
	const FVector CellSize(FullSize.X / Grid.X, FullSize.Y / Grid.Y, FullSize.Z / Grid.Z);
	const FVector Center = GetMagicPropCenterWorld();
	const FQuat Rot = MeshComponent ? MeshComponent->GetComponentQuat() : GetActorQuat();
	const FVector ParentVel = MeshComponent ? MeshComponent->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	const float ParentMass = MeshComponent ? MeshComponent->GetMass() : 40.0f;
	const float FragMass = ParentMass / static_cast<float>(FMath::Max(1, Grid.X * Grid.Y * Grid.Z));
	const FLinearColor FragColor = (PropKind == EEnzzoMagicPropKind::Pillar)
		? FLinearColor(0.73f, 0.71f, 0.66f, 1.0f)  // stone
		: FLinearColor(0.49f, 0.33f, 0.15f, 1.0f); // woodDark

	UEnzzoMagicPropSubsystem* PropSub = World->GetSubsystem<UEnzzoMagicPropSubsystem>();

	for (int32 ix = 0; ix < Grid.X; ++ix)
	{
		for (int32 iy = 0; iy < Grid.Y; ++iy)
		{
			for (int32 iz = 0; iz < Grid.Z; ++iz)
			{
				const FVector LocalOffset(
					(ix + 0.5f) * CellSize.X - HalfExtentsCm.X,
					(iy + 0.5f) * CellSize.Y - HalfExtentsCm.Y,
					(iz + 0.5f) * CellSize.Z - HalfExtentsCm.Z);
				const FVector WorldPos = Center + Rot.RotateVector(LocalOffset);

				FActorSpawnParameters SpawnParams;
				SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AEnzzoMagicProp* Frag = World->SpawnActor<AEnzzoMagicProp>(AEnzzoMagicProp::StaticClass(), WorldPos, Rot.Rotator(), SpawnParams);
				if (Frag)
				{
					Frag->ConfigureFragment(CellSize, FragColor, FragMass, ParentVel, ExplosionOrigin);
					if (PropSub)
					{
						PropSub->RegisterFragment(Frag);
					}
				}
			}
		}
	}

	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		if (UEnzzoMagicComponent* Magic = PlayerPawn->FindComponentByClass<UEnzzoMagicComponent>())
		{
			Magic->NotifyPropBroken();
		}
	}

	Destroy();
}
