#include "Magic/EnzzoGravityField.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

AEnzzoGravityField::AEnzzoGravityField()
{
	PrimaryActorTick.bCanEverTick = true;

	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Influence"));
	RootComponent = Sphere;
	Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SingularityCore"));
	CoreMesh->SetupAttachment(RootComponent);
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreMesh->SetCastShadow(false);
	CoreMesh->SetRelativeScale3D(FVector(0.95f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		CoreMesh->SetStaticMesh(SphereFinder.Object);
	}

	// Paired double-sided horizontal Accretion Disc (bottom + top faces so it glows from above, below & eye-level!)
	EnergyRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SingularityRing"));
	EnergyRingMesh->SetupAttachment(RootComponent);
	EnergyRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EnergyRingMesh->SetCastShadow(false);
	EnergyRingMesh->SetRelativeRotation(FRotator(10.0f, 0.0f, 172.0f));
	EnergyRingMesh->SetRelativeScale3D(FVector(8.2f, 8.2f, 1.0f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneFinder.Succeeded())
	{
		EnergyRingMesh->SetStaticMesh(PlaneFinder.Object);
	}

	EnergyRingTopMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SingularityRingTop"));
	EnergyRingTopMesh->SetupAttachment(RootComponent);
	EnergyRingTopMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EnergyRingTopMesh->SetCastShadow(false);
	EnergyRingTopMesh->SetRelativeRotation(FRotator(10.0f, 0.0f, -8.0f));
	EnergyRingTopMesh->SetRelativeScale3D(FVector(8.2f, 8.2f, 1.0f));
	if (PlaneFinder.Succeeded())
	{
		EnergyRingTopMesh->SetStaticMesh(PlaneFinder.Object);
	}

	// Camera-billboarded Gravitational Lensing Einstein Ring + bright bent-light inner rim (Interstellar / Small Magic look!)
	LensingHaloMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LensingHalo"));
	LensingHaloMesh->SetupAttachment(RootComponent);
	LensingHaloMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LensingHaloMesh->SetCastShadow(false);
	LensingHaloMesh->SetRelativeScale3D(FVector(4.6f, 4.6f, 1.0f));
	if (PlaneFinder.Succeeded()) { LensingHaloMesh->SetStaticMesh(PlaneFinder.Object); }

	LensingInnerRimMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LensingInnerRim"));
	LensingInnerRimMesh->SetupAttachment(RootComponent);
	LensingInnerRimMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LensingInnerRimMesh->SetCastShadow(false);
	LensingInnerRimMesh->SetRelativeScale3D(FVector(2.85f, 2.85f, 1.0f));
	if (PlaneFinder.Succeeded()) { LensingInnerRimMesh->SetStaticMesh(PlaneFinder.Object); }

	InnerPhotonRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InnerPhotonRing"));
	InnerPhotonRing->SetupAttachment(RootComponent);
	InnerPhotonRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InnerPhotonRing->SetCastShadow(false);
	InnerPhotonRing->SetRelativeRotation(FRotator(-16.0f, 0.0f, 192.0f));
	InnerPhotonRing->SetRelativeScale3D(FVector(3.8f, 3.8f, 1.0f));
	if (PlaneFinder.Succeeded())
	{
		InnerPhotonRing->SetStaticMesh(PlaneFinder.Object);
	}

	InnerPhotonTopMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InnerPhotonTop"));
	InnerPhotonTopMesh->SetupAttachment(RootComponent);
	InnerPhotonTopMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InnerPhotonTopMesh->SetCastShadow(false);
	InnerPhotonTopMesh->SetRelativeRotation(FRotator(-16.0f, 0.0f, 12.0f));
	InnerPhotonTopMesh->SetRelativeScale3D(FVector(3.8f, 3.8f, 1.0f));
	if (PlaneFinder.Succeeded())
	{
		InnerPhotonTopMesh->SetStaticMesh(PlaneFinder.Object);
	}

	// Small Magic hole.js: level rune circle above the hole and one below (front-face down toward player)
	UpperRuneRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("UpperRuneRing"));
	UpperRuneRing->SetupAttachment(RootComponent);
	UpperRuneRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UpperRuneRing->SetCastShadow(false);
	UpperRuneRing->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	UpperRuneRing->SetRelativeRotation(FRotator(0.f, 0.f, 180.f));
	UpperRuneRing->SetRelativeScale3D(FVector(4.6f, 4.6f, 1.0f));
	if (PlaneFinder.Succeeded()) { UpperRuneRing->SetStaticMesh(PlaneFinder.Object); }

	LowerRuneRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LowerRuneRing"));
	LowerRuneRing->SetupAttachment(RootComponent);
	LowerRuneRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LowerRuneRing->SetCastShadow(false);
	LowerRuneRing->SetRelativeLocation(FVector(0.f, 0.f, -130.f));
	LowerRuneRing->SetRelativeRotation(FRotator(0.f, 0.f, 180.f));
	LowerRuneRing->SetRelativeScale3D(FVector(4.2f, 4.2f, 1.0f));
	if (PlaneFinder.Succeeded()) { LowerRuneRing->SetStaticMesh(PlaneFinder.Object); }

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RockFinder(TEXT("/Game/LowPolyMarket/Meshes/SM_Rock_02.SM_Rock_02"));
	if (RockFinder.Succeeded()) { DebrisRockMesh = RockFinder.Object; }
	else if (SphereFinder.Succeeded()) { DebrisRockMesh = SphereFinder.Object; }

	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Distortion"));
	Effect->SetupAttachment(RootComponent);
}

void AEnzzoGravityField::Configure(float InRadius, float InDuration, float InForce, UNiagaraSystem* Vfx)
{
	Radius = InRadius;
	Duration = InDuration;
	Force = InForce;
	bFlingOnEnd = false;
	DistortionVfx = Vfx;
	if (Vfx && Effect)
	{
		Effect->SetAsset(Vfx);
	}
}

void AEnzzoGravityField::ConfigureSingularity(float InRadiusCm, float InMaxDurationSec, float InPullForce, float InFlingSpeedCm, UNiagaraSystem* Vfx)
{
	Radius = InRadiusCm;
	Duration = InMaxDurationSec;
	Force = InPullForce;
	FlingSpeedCm = InFlingSpeedCm;
	bFlingOnEnd = true;
	DistortionVfx = Vfx;
	ActiveMetrics.RadiusCm = InRadiusCm;
	ActiveMetrics.DurationSec = InMaxDurationSec;
	ActiveMetrics.VisualScaleMult = FMath::Clamp(InRadiusCm / 1250.0f, 0.75f, 2.2f);
	if (Vfx && Effect)
	{
		Effect->SetAsset(Vfx);
	}
	SyncVisualScaleToMetrics();
}

void AEnzzoGravityField::ConfigureSingularityWithMetrics(const FEdenSingularityMetrics& InMetrics, UNiagaraSystem* Vfx)
{
	ActiveMetrics = InMetrics;
	Radius = InMetrics.RadiusCm;
	Duration = InMetrics.DurationSec;
	Force = FEnzzoMagicLabConfig::SingularityPullForce * InMetrics.PullPower;
	bFlingOnEnd = true;
	DistortionVfx = Vfx;
	if (Vfx && Effect)
	{
		Effect->SetAsset(Vfx);
	}
	if (Sphere)
	{
		Sphere->SetSphereRadius(Radius);
	}
	SyncVisualScaleToMetrics();
}

void AEnzzoGravityField::SetDesiredLocation(const FVector& NewWorldLocation)
{
	DesiredWorldLocation = NewWorldLocation;
	bHasDesiredLocation = true;
}

void AEnzzoGravityField::SyncVisualScaleToMetrics()
{
	// Synchronize visual accretion disc, lensing rings, core & runic rings directly to actual gravitational radius & power!
	const float VisScale = FMath::Clamp(ActiveMetrics.VisualScaleMult, 0.85f, 2.1f);
	const float PulseBoost = (ConsumptionPulseRemaining > 0.0f) ? (1.0f + 0.22f * (ConsumptionPulseRemaining / 0.35f)) : 1.0f;

	if (CoreMesh)            { CoreMesh->SetRelativeScale3D(FVector(1.65f * FMath::Lerp(1.0f, VisScale, 0.55f))); }
	if (EnergyRingMesh)      { EnergyRingMesh->SetRelativeScale3D(FVector(8.5f * VisScale, 8.5f * VisScale, 1.0f)); }
	if (EnergyRingTopMesh)   { EnergyRingTopMesh->SetRelativeScale3D(FVector(8.5f * VisScale, 8.5f * VisScale, 1.0f)); }
	if (LensingHaloMesh)     { LensingHaloMesh->SetRelativeScale3D(FVector(4.8f * VisScale * PulseBoost, 4.8f * VisScale * PulseBoost, 1.0f)); }
	if (LensingInnerRimMesh) { LensingInnerRimMesh->SetRelativeScale3D(FVector(2.95f * VisScale * PulseBoost, 2.95f * VisScale * PulseBoost, 1.0f)); }
	if (InnerPhotonRing)     { InnerPhotonRing->SetRelativeScale3D(FVector(4.0f * VisScale, 4.0f * VisScale, 1.0f)); }
	if (InnerPhotonTopMesh)  { InnerPhotonTopMesh->SetRelativeScale3D(FVector(4.0f * VisScale, 4.0f * VisScale, 1.0f)); }
	if (UpperRuneRing)       { UpperRuneRing->SetRelativeScale3D(FVector(4.8f * VisScale, 4.8f * VisScale, 1.0f)); }
	if (LowerRuneRing)       { LowerRuneRing->SetRelativeScale3D(FVector(4.4f * VisScale, 4.4f * VisScale, 1.0f)); }
}

void AEnzzoGravityField::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bReleased) { return; }

	// Smoothly glide the black hole toward the player's aimed world point while holding Singularity!
	if (bHasDesiredLocation)
	{
		const FVector CurLoc = GetActorLocation();
		const FVector NextLoc = FMath::VInterpTo(CurLoc, DesiredWorldLocation, DeltaTime, 5.5f);
		SetActorLocation(NextLoc, false);
	}

	// Keep gravitational lensing rings smoothly billboarded toward camera at full frame rate
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
		{
			FVector CamLoc;
			FRotator CamRot;
			PC->GetPlayerViewPoint(CamLoc, CamRot);
			const FVector ToCam = (CamLoc - GetActorLocation()).GetSafeNormal();
			if (!ToCam.IsNearlyZero())
			{
				const FRotator BillboardRot = FRotationMatrix::MakeFromZ(ToCam).Rotator();
				if (LensingHaloMesh)     { LensingHaloMesh->SetWorldRotation(BillboardRot); }
				if (LensingInnerRimMesh) { LensingInnerRimMesh->SetWorldRotation(BillboardRot); }
			}
		}
	}

	if (ConsumptionPulseRemaining > 0.0f)
	{
		ConsumptionPulseRemaining = FMath::Max(0.0f, ConsumptionPulseRemaining - DeltaTime);
		SyncVisualScaleToMetrics();
	}
}

void AEnzzoGravityField::BeginPlay()
{
	Super::BeginPlay();
	DesiredWorldLocation = GetActorLocation();
	bHasDesiredLocation = true;
	Sphere->SetSphereRadius(Radius);
	SyncVisualScaleToMetrics();

	if (CoreMesh)
	{
		// True UNLIT pitch-black event horizon void (absorbs 100% of light, zero gray specular reflection!)
		CoreMesh->SetRelativeScale3D(FVector(1.65f));
		UMaterialInterface* UnlitMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
		UTexture2D* WhiteTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		if (UnlitMat && WhiteTex)
		{
			if (UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(UnlitMat, this))
			{
				Mat->SetTextureParameterValue(TEXT("SlateUI"), WhiteTex);
				Mat->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
				Mat->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
				CoreMesh->SetMaterial(0, Mat);
			}
		}
	}
	if (UMaterialInstanceDynamic* AccretionMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_SingularityRing.png"), FLinearColor(6.8f, 2.2f, 12.5f, 1.0f)))
	{
		if (EnergyRingMesh)    { EnergyRingMesh->SetMaterial(0, AccretionMat);    EnergyRingMesh->SetVisibility(true); }
		if (EnergyRingTopMesh) { EnergyRingTopMesh->SetMaterial(0, AccretionMat); EnergyRingTopMesh->SetVisibility(true); }
	}
	if (LensingHaloMesh)
	{
		if (UMaterialInstanceDynamic* LensMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_SingularityRing.png"), FLinearColor(9.5f, 4.5f, 16.0f, 0.95f)))
		{
			LensingHaloMesh->SetMaterial(0, LensMat);
			LensingHaloMesh->SetVisibility(true);
		}
	}
	if (LensingInnerRimMesh)
	{
		if (UMaterialInstanceDynamic* RimMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_SingularityRing.png"), FLinearColor(16.0f, 12.5f, 20.0f, 1.0f)))
		{
			LensingInnerRimMesh->SetMaterial(0, RimMat);
			LensingInnerRimMesh->SetVisibility(true);
		}
	}
	if (UMaterialInstanceDynamic* PhotonMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_RunicCircle.png"), FLinearColor(8.0f, 4.5f, 14.0f, 0.95f)))
	{
		if (InnerPhotonRing)    { InnerPhotonRing->SetMaterial(0, PhotonMat);    InnerPhotonRing->SetVisibility(true); }
		if (InnerPhotonTopMesh) { InnerPhotonTopMesh->SetMaterial(0, PhotonMat); InnerPhotonTopMesh->SetVisibility(true); }
	}
	if (UpperRuneRing)
	{
		if (UMaterialInstanceDynamic* UpMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_RunicCircle.png"), FLinearColor(4.5f, 1.6f, 8.8f, 0.9f)))
		{
			UpperRuneRing->SetMaterial(0, UpMat);
			UpperRuneRing->SetVisibility(true);
		}
	}
	if (LowerRuneRing)
	{
		if (UMaterialInstanceDynamic* LoMat = AEdenMagicVfxActor::CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_RunicCircle.png"), FLinearColor(4.5f, 1.6f, 8.8f, 0.9f)))
		{
			LowerRuneRing->SetMaterial(0, LoMat);
			LowerRuneRing->SetVisibility(true);
		}
	}

	// Spawn 8 orbiting debris rock chunks circling the accretion disc (Small Magic hole.js visual silhouette)
	if (DebrisRockMesh)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			const float Angle = (2.0f * PI * i) / 8.0f;
			const float OrbitR = 165.0f + (i % 3) * 55.0f;
			UStaticMeshComponent* Rock = NewObject<UStaticMeshComponent>(this);
			Rock->SetStaticMesh(DebrisRockMesh);
			Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Rock->SetCastShadow(false);
			Rock->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			Rock->SetRelativeLocation(FVector(FMath::Cos(Angle) * OrbitR, FMath::Sin(Angle) * OrbitR, FMath::Sin(Angle * 2.f) * 35.f));
			Rock->SetRelativeScale3D(FVector(FMath::FRandRange(0.28f, 0.55f)));
			Rock->RegisterComponent();
			OrbitingDebris.Add(Rock);
		}
	}

	GetWorldTimerManager().SetTimer(
		PullTimer,
		this,
		&AEnzzoGravityField::ApplyPull,
		FEnzzoMagicLabConfig::SingularityPullIntervalSec,
		true);

	if (bFlingOnEnd)
	{
		GetWorldTimerManager().SetTimer(
			AutoReleaseTimer,
			this,
			&AEnzzoGravityField::HandleAutoRelease,
			FMath::Max(0.25f, Duration),
			false);
	}
	else
	{
		SetLifeSpan(Duration);
	}
}

void AEnzzoGravityField::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(PullTimer);
		GetWorldTimerManager().ClearTimer(AutoReleaseTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void AEnzzoGravityField::ApplyPull()
{
	UWorld* World = GetWorld();
	if (!World || bReleased)
	{
		return;
	}

	if (EnergyRingMesh)    { EnergyRingMesh->AddLocalRotation(FRotator(0.0f, 26.0f, 0.0f)); }
	if (EnergyRingTopMesh) { EnergyRingTopMesh->AddLocalRotation(FRotator(0.0f, -26.0f, 0.0f)); }
	if (InnerPhotonRing)   { InnerPhotonRing->AddLocalRotation(FRotator(0.0f, -44.0f, 0.0f)); }
	if (InnerPhotonTopMesh){ InnerPhotonTopMesh->AddLocalRotation(FRotator(0.0f, 44.0f, 0.0f)); }

	// Billboard the Gravitational Lensing Einstein Ring + White-Violet Rim toward the camera every pull tick
	// so bent light visibly wraps around the pitch-black event horizon from ANY viewing angle!
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
	{
		FVector CamLoc;
		FRotator CamRot;
		PC->GetPlayerViewPoint(CamLoc, CamRot);
		const FVector ToCam = (CamLoc - GetActorLocation()).GetSafeNormal();
		if (!ToCam.IsNearlyZero())
		{
			const FRotator BillboardRot = FRotationMatrix::MakeFromZ(ToCam).Rotator();
			if (LensingHaloMesh)     { LensingHaloMesh->SetWorldRotation(BillboardRot); }
			if (LensingInnerRimMesh) { LensingInnerRimMesh->SetWorldRotation(BillboardRot); }
		}
	}
	if (UpperRuneRing)
	{
		UpperRuneRing->AddLocalRotation(FRotator(0.0f, 18.0f, 0.0f));
	}
	if (LowerRuneRing)
	{
		LowerRuneRing->AddLocalRotation(FRotator(0.0f, -22.0f, 0.0f));
	}
	OrbitPhase += 0.28f;
	for (int32 i = 0; i < OrbitingDebris.Num(); ++i)
	{
		if (UStaticMeshComponent* Rock = OrbitingDebris[i])
		{
			const float Angle = (2.0f * PI * i) / FMath::Max(1, OrbitingDebris.Num()) + OrbitPhase * (1.0f + 0.15f * (i % 3));
			const float OrbitR = 165.0f + (i % 3) * 55.0f;
			Rock->SetRelativeLocation(FVector(FMath::Cos(Angle) * OrbitR, FMath::Sin(Angle) * OrbitR, FMath::Sin(Angle * 2.f) * 38.f));
			Rock->AddLocalRotation(FRotator(15.f, 22.f, 10.f));
		}
	}

	TArray<FOverlapResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoSingularityPull), false, this);
	if (GetOwner())
	{
		Query.AddIgnoredActor(GetOwner());
	}

	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);

	World->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Radius), Query);

	UEdenDestructionManagerSubsystem* SingDestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();

	const FVector Center = GetActorLocation();
	TSet<AActor*> Seen;

	for (const FOverlapResult& H : Hits)
	{
		AActor* A = H.GetActor();
		if (!A || A == GetOwner() || A->IsA(AEdenPlayerCharacter::StaticClass()) || Seen.Contains(A) || ArchivedActors.Contains(A))
		{
			continue;
		}
		Seen.Add(A);

		const FVector Delta = Center - A->GetActorLocation();
		const float Dist = Delta.Size();
		if (Dist > Radius)
		{
			continue;
		}

		const float Falloff = FMath::Max(0.25f, FEnzzoMagicRules::BlastFalloff(Dist, Radius));
		const FVector Dir = Delta / FMath::Max(1.0f, Dist);
		const float HorizonRadiusCm = 135.0f * FMath::Lerp(1.0f, ActiveMetrics.VisualScaleMult, 0.45f);

		if (ACharacter* C = Cast<ACharacter>(A))
		{
			UEnzzoMagicStatusComponent* Status = C->FindComponentByClass<UEnzzoMagicStatusComponent>();
			if (!Status)
			{
				Status = NewObject<UEnzzoMagicStatusComponent>(C);
				C->AddInstanceComponent(Status);
				Status->RegisterComponent();
			}

			Status->AddGravityExposure(FEnzzoMagicLabConfig::SingularityPullIntervalSec);
			const FEdenGravityResistanceProfile ResProfile = Status->ResolveGravityResistance();
			const FEdenGravityPullOutcome Outcome = FEnzzoMagicRules::EvaluateGravitationalPull(
				ActiveMetrics,
				ResProfile,
				Falloff,
				Status->GetSustainedGravityExposure());

			// Event Horizon Devour: only consumes high-resistance targets if EventHorizonPower overcomes their resistance!
			if (Dist < HorizonRadiusCm && Outcome.bCanConsumeAtHorizon)
			{
				ConsumeAndArchiveActor(C);
				continue;
			}

			// Visible non-distorting struggle: bracing lean, tremor, slowed walk/anim scaled by resistance vs pull power!
			Status->ApplyGravitationalStruggle(Center, Outcome.StruggleState, Outcome.StruggleIntensity, Outcome.MovementSpeedScale, 0.32f);

			// Spaghettification shrink as overwhelmed/losing-ground enemies approach the event horizon
			if (Dist < HorizonRadiusCm * 2.1f && Outcome.bCanConsumeAtHorizon)
			{
				const float ShrinkAlpha = FMath::Clamp((Dist - HorizonRadiusCm) / (HorizonRadiusCm * 1.1f), 0.14f, 1.0f);
				C->SetActorScale3D(FVector(FMath::Lerp(0.14f, 1.0f, ShrinkAlpha)));
			}

			if (C->GetCharacterMovement())
			{
				// Resisting bosses/elites still retain footing and can fight/advance; overwhelmed targets get dragged straight in!
				const bool bOverrideXY = (Outcome.StruggleState == EEdenGravityStruggleState::Overwhelmed);
				const float UpLift = (Outcome.StruggleState == EEdenGravityStruggleState::Resisting) ? 0.0f : (35.0f * Falloff);
				C->LaunchCharacter(Dir * Outcome.PullVelocityCmPerSec + FVector(0.f, 0.f, UpLift), bOverrideXY, false);
			}
		}
		else if (UPrimitiveComponent* P = H.GetComponent(); P && P->IsSimulatingPhysics())
		{
			if (Dist < HorizonRadiusCm)
			{
				ConsumeAndArchiveActor(A);
				continue;
			}
			if (Dist < HorizonRadiusCm * 2.2f)
			{
				const float ShrinkAlpha = FMath::Clamp((Dist - HorizonRadiusCm) / (HorizonRadiusCm * 1.2f), 0.14f, 1.0f);
				A->SetActorScale3D(FVector(FMath::Lerp(0.14f, 1.0f, ShrinkAlpha)));
			}
			P->WakeRigidBody();
			const FVector PullVel = Dir * (1450.0f * Falloff * ActiveMetrics.PullPower * ActiveMetrics.ConsumptionSpeedMult);
			P->SetPhysicsLinearVelocity(PullVel * 0.48f + P->GetPhysicsLinearVelocity() * 0.52f, false);
		}

		if (SingDestMgr && !A->IsA<APawn>())
		{
			FEdenEnvDamageEvent GravEv;
			GravEv.Channel = EEdenDamageChannel::Gravity;
			GravEv.RawAmount = 0.14f * Falloff * ActiveMetrics.PullPower;
			GravEv.Origin = Center;
			GravEv.Direction = Dir;
			SingDestMgr->ApplyMagicOrWeaponImpact(A, GravEv);
		}
	}
}

void AEnzzoGravityField::ConsumeAndArchiveActor(AActor* Target)
{
	if (!Target || Target == GetOwner() || Target->IsA(AEdenPlayerCharacter::StaticClass()) || ArchivedActors.Contains(Target))
	{
		return;
	}
	// Never archive huge static landscape/world architecture — only pawns/enemies & movable physics props!
	const bool bIsEnemyOrPawn = Target->IsA(APawn::StaticClass()) || Target->GetClass()->GetName().Contains(TEXT("Enemy"));
	bool bHasSimPhysics = false;
	TArray<UPrimitiveComponent*> Prims;
	Target->GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* P : Prims)
	{
		if (P && P->IsSimulatingPhysics())
		{
			bHasSimPhysics = true;
			break;
		}
	}
	if (!bIsEnemyOrPawn && !bHasSimPhysics)
	{
		return;
	}

	ArchivedActors.Add(Target);
	ConsumptionPulseRemaining = 0.35f;
	SyncVisualScaleToMetrics();

	// 1) Register lethal kill damage for enemies/bosses
	if (bIsEnemyOrPawn)
	{
		AController* InstCtrl = Cast<APawn>(GetOwner()) ? Cast<APawn>(GetOwner())->GetController() : nullptr;
		UGameplayStatics::ApplyDamage(Target, 99999.0f, InstCtrl, this, nullptr);
	}

	// 2) Cleanly archive/deactivate in-place (zero GC/rebuild CPU spike, 0.00 ms tick/physics cost, never comes back out!)
	if (ACharacter* C = Cast<ACharacter>(Target))
	{
		if (UCharacterMovementComponent* Move = C->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
			Move->DisableMovement();
		}
	}
	for (UPrimitiveComponent* P : Prims)
	{
		if (P)
		{
			if (P->IsSimulatingPhysics()) { P->SetSimulatePhysics(false); }
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	Target->SetActorHiddenInGame(true);
	Target->SetActorEnableCollision(false);
	Target->SetActorTickEnabled(false);
}

void AEnzzoGravityField::HandleAutoRelease()
{
	ReleaseAndFling();
}

void AEnzzoGravityField::ReleaseAndFling(float PowerMultiplier)
{
	if (bReleased)
	{
		return;
	}
	bReleased = true;
	const float Mult = FMath::Clamp(PowerMultiplier, 0.5f, 2.5f);

	UWorld* World = GetWorld();
	if (World)
	{
		GetWorldTimerManager().ClearTimer(PullTimer);
		GetWorldTimerManager().ClearTimer(AutoReleaseTimer);

		TArray<FOverlapResult> Hits;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoSingularityFling), false, this);
		if (GetOwner())
		{
			Query.AddIgnoredActor(GetOwner());
		}
		FCollisionObjectQueryParams ObjParams;
		ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
		ObjParams.AddObjectTypesToQuery(ECC_Pawn);

		const float EffectiveRadius = Radius * FMath::Lerp(1.15f, 1.38f, FMath::Clamp((Mult - 1.0f) / 0.85f, 0.0f, 1.0f));
		World->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(EffectiveRadius), Query);

		const FVector Center = GetActorLocation();
		TSet<AActor*> Seen;

		for (const FOverlapResult& H : Hits)
		{
			AActor* A = H.GetActor();
			if (!A || A == GetOwner() || A->IsA(AEdenPlayerCharacter::StaticClass()) || Seen.Contains(A) || ArchivedActors.Contains(A))
			{
				continue;
			}
			Seen.Add(A);

			const float Dist = FVector::Dist(A->GetActorLocation(), Center);
			// Final implosion: anything sucked close (< 300 cm) is permanently devoured/archived — never flung back out!
			if (Dist < 300.0f)
			{
				ConsumeAndArchiveActor(A);
			}
		}

		if (DistortionVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, DistortionVfx, Center, FRotator::ZeroRotator, FVector(2.5f * FMath::Sqrt(Mult)));
		}
		AEdenMagicVfxActor::SpawnEffect(World, EEdenVfxPreset::SingularityRelease, Center, FVector::UpVector, EffectiveRadius);
	}

	Destroy();
}
