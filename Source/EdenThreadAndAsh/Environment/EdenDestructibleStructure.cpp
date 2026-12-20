#include "Environment/EdenDestructibleStructure.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AEdenDestructibleStructure::AEdenDestructibleStructure()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("StructureRoot"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BoxF(TEXT("/Game/LowPolyMarket/Meshes/SM_Box_01.SM_Box_01"));
	if (BoxF.Succeeded())
	{
		BlockMesh = BoxF.Object;
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeF(TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (CubeF.Succeeded()) { BlockMesh = CubeF.Object; }
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StoneM(TEXT("/Game/Stylized_LowPoly_Rocks_JayantChakradhariAssets/Materials/M_Rock_MasterMaterial.M_Rock_MasterMaterial"));
	if (StoneM.Succeeded()) { StoneMat = StoneM.Object; }

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WoodM(TEXT("/Game/LowPolyMarket/Materials/M_Bark_Master.M_Bark_Master"));
	if (WoodM.Succeeded()) { WoodMat = WoodM.Object; }
}

UEdenDestructibleComponent* AEdenDestructibleStructure::AddSection(
	const TCHAR* Name,
	const FVector& LocalPos,
	const FVector& Scale,
	EEdenEnvMaterial Material,
	float MaxHp,
	bool bLoadBearing,
	UMaterialInterface* MatOverride)
{
	UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(this, FName(FString::Printf(TEXT("%s_Mesh"), Name)));
	if (BlockMesh) { MeshComp->SetStaticMesh(BlockMesh); }
	if (MatOverride) { MeshComp->SetMaterial(0, MatOverride); }
	MeshComp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	MeshComp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
	MeshComp->SetRelativeLocation(LocalPos);
	MeshComp->SetRelativeScale3D(Scale);
	MeshComp->RegisterComponent();

	UEdenDestructibleComponent* Dest = NewObject<UEdenDestructibleComponent>(this, FName(FString::Printf(TEXT("%s_Dest"), Name)));
	Dest->TargetPrimitive = MeshComp;
	Dest->ConfigureMaterial(Material, MaxHp, FIntVector(2, 1, 2), true);
	Dest->bHideInsteadOfDestroy = true;
	Dest->bIsLoadBearing = bLoadBearing;
	Dest->PolicyOverride = StructurePolicyOverride;
	Dest->RegisterComponent();

	AllSections.Add(Dest);
	return Dest;
}

void AEdenDestructibleStructure::BeginPlay()
{
	Super::BeginPlay();

	if (AllSections.Num() > 0) { return; }

	// Foundation (Stone, load-bearing)
	AddSection(TEXT("Foundation"), FVector(0.f, 0.f, 20.f), FVector(4.4f, 4.4f, 0.4f), EEdenEnvMaterial::Stone, 12.0f, true, StoneMat);

	// 4 Load-bearing walls (Stone)
	UEdenDestructibleComponent* WallN = AddSection(TEXT("WallNorth"), FVector(200.f, 0.f, 160.f),  FVector(0.4f, 3.8f, 2.4f), EEdenEnvMaterial::Stone, 4.0f, true, StoneMat);
	UEdenDestructibleComponent* WallS = AddSection(TEXT("WallSouth"), FVector(-200.f, 0.f, 160.f), FVector(0.4f, 3.8f, 2.4f), EEdenEnvMaterial::Stone, 4.0f, true, StoneMat);
	UEdenDestructibleComponent* WallE = AddSection(TEXT("WallEast"),  FVector(0.f, 200.f, 160.f),  FVector(3.8f, 0.4f, 2.4f), EEdenEnvMaterial::Stone, 4.0f, true, StoneMat);
	UEdenDestructibleComponent* WallW = AddSection(TEXT("WallWest"),  FVector(0.f, -200.f, 160.f), FVector(3.8f, 0.4f, 2.4f), EEdenEnvMaterial::Stone, 4.0f, true, StoneMat);

	// Wooden support beam (flammable, load-bearing)
	UEdenDestructibleComponent* Beam = AddSection(TEXT("SupportBeam"), FVector(0.f, 0.f, 285.f), FVector(4.2f, 0.45f, 0.45f), EEdenEnvMaterial::Wood, 2.0f, true, WoodMat);

	// Glass window (fragile, non-load-bearing — shatters even in PartialDestruction regions)
	WindowSection = AddSection(TEXT("FrontWindow"), FVector(222.f, 0.f, 160.f), FVector(0.15f, 1.4f, 1.1f), EEdenEnvMaterial::Glass, 0.6f, false, nullptr);

	// Roof (Wood, structurally supported by walls & beam — collapses if supports break!)
	RoofSection = AddSection(TEXT("Roof"), FVector(0.f, 0.f, 330.f), FVector(4.6f, 4.6f, 0.55f), EEdenEnvMaterial::Wood, 3.5f, false, WoodMat);

	if (RoofSection)
	{
		RoofSection->AddStructuralSupport(WallN);
		RoofSection->AddStructuralSupport(WallS);
		RoofSection->AddStructuralSupport(WallE);
		RoofSection->AddStructuralSupport(WallW);
		RoofSection->AddStructuralSupport(Beam);
	}
}

FEdenEnvDamageResult AEdenDestructibleStructure::DamageNearestSection(const FEdenEnvDamageEvent& Event)
{
	UEdenDestructibleComponent* Best = nullptr;
	float BestDistSq = FLT_MAX;
	for (UEdenDestructibleComponent* S : AllSections)
	{
		if (!S || S->IsDestroyed()) { continue; }
		const FVector Loc = S->TargetPrimitive.IsValid() ? S->TargetPrimitive->GetComponentLocation() : GetActorLocation();
		const float D2 = FVector::DistSquared(Loc, Event.Origin);
		if (D2 < BestDistSq)
		{
			BestDistSq = D2;
			Best = S;
		}
	}
	return Best ? Best->ApplyEnvironmentalDamage(Event) : FEdenEnvDamageResult{};
}

void AEdenDestructibleStructure::RestoreAllSections()
{
	for (UEdenDestructibleComponent* S : AllSections)
	{
		if (S) { S->Restore(); }
	}
}

int32 AEdenDestructibleStructure::GetIntactSectionCount() const
{
	int32 Count = 0;
	for (const UEdenDestructibleComponent* S : AllSections)
	{
		if (S && !S->IsDestroyed()) { ++Count; }
	}
	return Count;
}
