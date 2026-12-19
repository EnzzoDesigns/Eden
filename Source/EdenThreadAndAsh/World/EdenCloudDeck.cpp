#include "World/EdenCloudDeck.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Scalability.h"
#include "TimerManager.h"
#include "UI/EdenUITypes.h"

namespace
{
	void MakeCheapVisual(UPrimitiveComponent* C)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCastShadow(false);
		C->SetCanEverAffectNavigation(false);
		C->bReceivesDecals = false;
		C->bHiddenInSceneCapture = true; // keep the deck out of the minimap capture
		C->SetTranslucentSortPriority(1);
	}
}

AEdenCloudDeck::AEdenCloudDeck()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable); // BeginPlay moves the deck to the data-table height
	RootComponent = Root;

	Layer0 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Layer0"));
	Layer1 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Layer1"));
	Layer2 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Layer2"));
	for (UPrimitiveComponent* C : TArray<UPrimitiveComponent*>{ Layer0, Layer1, Layer2 })
	{
		C->SetupAttachment(Root);
		C->SetMobility(EComponentMobility::Movable);
		MakeCheapVisual(C);
	}

	ZonesTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/UI/Zones/DT_Zones.DT_Zones")));
	PlaneMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Plane.Plane")));
	DeckMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/FX/CloudDeck/M_CloudDeck.M_CloudDeck")));
	DeckMaterialMasked = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/FX/CloudDeck/M_CloudDeck_Masked.M_CloudDeck_Masked")));
}

bool AEdenCloudDeck::ReadRow(FVector2D& OutCentre, float& OutDeckZ) const
{
	if (UDataTable* Table = ZonesTable.LoadSynchronous())
	{
		if (const FEdenZoneRow* Row = Table->FindRow<FEdenZoneRow>(ZoneRowName, TEXT("EdenCloudDeck"), false))
		{
			OutCentre = Row->CentreCm;
			OutDeckZ = Row->CloudDeckZCm;
			return true;
		}
	}
	return false;
}

void AEdenCloudDeck::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildDeck();
}

void AEdenCloudDeck::BeginPlay()
{
	FVector2D Centre; float DeckZ = 0.f;
	if (bDeckEnabled && bUseRowValues && ReadRow(Centre, DeckZ))
	{
		SetActorLocation(FVector(Centre.X, Centre.Y, DeckZ));
	}
	const Scalability::FQualityLevels Q = Scalability::GetQualityLevels();
	bLowQuality = Q.EffectsQuality <= 1;

	Super::BeginPlay();
	RebuildDeck();

	if (bDeckEnabled && GetWorld()->IsGameWorld())
	{
		UpdateSun();
		GetWorldTimerManager().SetTimer(ActivationTimer, this, &AEdenCloudDeck::CheckActivation, FMath::Max(0.2f, ActivationCheckSeconds), true, 0.f);
	}
}

void AEdenCloudDeck::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ActivationTimer);
	Super::EndPlay(EndPlayReason);
}

void AEdenCloudDeck::SetDeckEnabled(bool bEnabled)
{
	bDeckEnabled = bEnabled;
	RebuildDeck();
}

void AEdenCloudDeck::SetupLayer(UStaticMeshComponent* Layer, int32 Index, UStaticMesh* Mesh, UMaterialInterface* Mat)
{
	const bool bVisible = bDeckEnabled && !(bLowQuality && Index != 1); // Low/Medium: only the middle layer
	Layer->SetVisibility(bVisible);
	if (!bDeckEnabled || !Mesh) { return; }
	Layer->SetStaticMesh(Mesh);
	// Engine plane is 100 x 100 cm.
	const float S = PlaneSizeCm / 100.f;
	const float Offs[3] = { 0.f, 0.071f, -0.053f }; // small XY shifts so the layers do not line up
	Layer->SetRelativeLocation(FVector(PlaneSizeCm * Offs[Index], -PlaneSizeCm * Offs[Index] * 0.6f, LayerZOffsetsCm[Index]));
	Layer->SetRelativeRotation(FRotator(0.f, LayerYawDeg[Index], 0.f));
	Layer->SetRelativeScale3D(FVector(S, S, 1.f));
	if (Mat)
	{
		UMaterialInstanceDynamic* MID = Layer->CreateDynamicMaterialInstance(0, Mat);
		if (MID)
		{
			MID->SetScalarParameterValue(TEXT("DeckZ"), GetActorLocation().Z);
			MID->SetScalarParameterValue(TEXT("LayerSeed"), 0.37f * (Index + 1));
			MID->SetScalarParameterValue(TEXT("SpeedScale"), 1.f + 0.35f * Index);
			MID->SetScalarParameterValue(TEXT("OpacityScale"), LayerOpacity[Index]);
			MIDs.Add(MID);
		}
	}
}

void AEdenCloudDeck::RebuildDeck()
{
	MIDs.Reset();
	UStaticMesh* Plane = bDeckEnabled ? PlaneMesh.LoadSynchronous() : nullptr;
	UMaterialInterface* DeckMat = bDeckEnabled ? (bUseMaskedFallback ? DeckMaterialMasked : DeckMaterial).LoadSynchronous() : nullptr;
	SetupLayer(Layer0, 0, Plane, DeckMat);
	SetupLayer(Layer1, 1, Plane, DeckMat);
	SetupLayer(Layer2, 2, Plane, DeckMat);
	SetActorHiddenInGame(!bDeckEnabled || !bActive);
#if WITH_EDITOR
	SetIsTemporarilyHiddenInEditor(!bDeckEnabled);
#endif
}

void AEdenCloudDeck::UpdateSun()
{
	float SunUp = 0.6f;
	TActorIterator<ADirectionalLight> It(GetWorld()); // first directional light only
	if (It)
	{
		SunUp = FMath::Clamp(static_cast<float>(-It->GetActorForwardVector().Z), 0.f, 1.f);
	}
	for (UMaterialInstanceDynamic* MID : MIDs) { if (MID) { MID->SetScalarParameterValue(TEXT("SunUp"), SunUp); } }
}

void AEdenCloudDeck::CheckActivation()
{
	if (!bDeckEnabled) { return; }
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager) { return; }
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const bool bShouldBeActive = FVector::Dist2D(Cam, GetActorLocation()) <= ActivationRadiusCm;
	if (bShouldBeActive != bActive)
	{
		bActive = bShouldBeActive;
		SetActorHiddenInGame(!bActive);
	}
}
