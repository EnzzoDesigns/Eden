#include "Weapons/EdenSlashActor.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Environment/EdenDestructibleStructure.h"
#include "Bosses/EdenBossCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AEdenSlashActor::AEdenSlashActor()
{
	PrimaryActorTick.bCanEverTick = true;

	BladeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SlashBladeMesh"));
	RootComponent = BladeMesh;
	BladeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BladeMesh->SetCastShadow(false);
	BladeMesh->SetReceivesDecals(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		BladeMesh->SetStaticMesh(CubeFinder.Object);
	}

	TrailVfx = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SlashTrail"));
	TrailVfx->SetupAttachment(RootComponent);

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GravVfx(TEXT("/Game/Magic/VFX/NS_Enzzo_GravityDistortion.NS_Enzzo_GravityDistortion"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FrostTrail(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostTrail.NS_Enzzo_FrostTrail"));
	if (GravVfx.Succeeded()) { ImpactDistortionVfx = GravVfx.Object; }
	if (FrostTrail.Succeeded()) { TrailVfx->SetAsset(FrostTrail.Object); }
}

void AEdenSlashActor::ConfigureSlash(EEdenSlashAbility InAbility, const FVector& InDirection, AController* InInstigatorCtrl)
{
	Ability = InAbility;
	MoveDir = InDirection.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	InstigatorCtrl = InInstigatorCtrl;
	SetActorRotation(MoveDir.Rotation());

	FLinearColor Color(0.55f, 0.92f, 1.0f, 1.0f);
	float EmissiveMult = 4.0f;

	if (Ability == EEdenSlashAbility::ArcSlash)
	{
		// Level 1: Traveling crescent energy blade
		bTraveling = true;
		SpeedCm = 2600.0f;
		LifeSec = 1.1f;
		BladeMesh->SetRelativeScale3D(FVector(0.28f, 2.2f, 0.14f));
		Color = FLinearColor(0.50f, 0.92f, 1.00f, 1.0f);
	}
	else if (Ability == EEdenSlashAbility::SpatialCleave)
	{
		// Level 2: Instant spatial cutting line (2200cm forward)
		bTraveling = false;
		LifeSec = 0.45f;
		const float LengthCm = 2200.0f;
		const FVector Mid = GetActorLocation() + MoveDir * (LengthCm * 0.5f);
		SetActorLocation(Mid);
		BladeMesh->SetRelativeScale3D(FVector(LengthCm / 100.0f, 0.14f, 0.45f));
		Color = FLinearColor(0.88f, 0.96f, 1.00f, 1.0f);
		EmissiveMult = 6.5f;

		ApplyCutAlongBox(Mid, FVector(LengthCm * 0.5f, 110.0f, 140.0f), MoveDir.Rotation().Quaternion());
		if (ImpactDistortionVfx && GetWorld())
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactDistortionVfx, Mid, MoveDir.Rotation(), FVector(1.4f));
		}
	}
	else
	{
		// Level 3: Legendary Dimensional Slash tear (2800cm x 320cm)
		bTraveling = false;
		LifeSec = 0.75f;
		const float LengthCm = 2800.0f;
		const FVector Mid = GetActorLocation() + MoveDir * (LengthCm * 0.5f);
		SetActorLocation(Mid);
		BladeMesh->SetRelativeScale3D(FVector(LengthCm / 100.0f, 0.25f, 2.6f));
		Color = FLinearColor(0.68f, 0.35f, 1.00f, 1.0f);
		EmissiveMult = 9.0f;

		ApplyCutAlongBox(Mid, FVector(LengthCm * 0.5f, 220.0f, 260.0f), MoveDir.Rotation().Quaternion());
		if (ImpactDistortionVfx && GetWorld())
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactDistortionVfx, Mid, MoveDir.Rotation(), FVector(2.8f));
		}
	}

	if (UMaterialInstanceDynamic* Mat = BladeMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mat->SetVectorParameterValue(TEXT("BaseColor"), Color);
		Mat->SetVectorParameterValue(TEXT("Color"), Color);
		Mat->SetVectorParameterValue(TEXT("EmissiveColor"), Color * EmissiveMult);
	}

	SetLifeSpan(LifeSec + 0.05f);
}

void AEdenSlashActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;

	if (bTraveling)
	{
		const FVector NextLoc = GetActorLocation() + MoveDir * (SpeedCm * DeltaTime);
		SetActorLocation(NextLoc);
		ApplyCutAlongBox(NextLoc, FVector(75.0f, 125.0f, 80.0f), GetActorQuat());
	}
	else
	{
		// Fade/thin the spatial cut line or dimensional tear cleanly over LifeSec
		const float Alpha = FMath::Clamp(1.0f - (Age / FMath::Max(0.05f, LifeSec)), 0.0f, 1.0f);
		FVector Scale = BladeMesh->GetRelativeScale3D();
		Scale.Y = FMath::Max(0.02f, Scale.Y * (0.92f + 0.08f * Alpha));
		BladeMesh->SetRelativeScale3D(Scale);
	}
}

void AEdenSlashActor::ApplyCutAlongBox(const FVector& Center, const FVector& HalfExtent, const FQuat& Rot)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnzzoSlashCut), false, this);
	if (GetOwner())
	{
		Query.AddIgnoredActor(GetOwner());
	}

	World->OverlapMultiByObjectType(Hits, Center, Rot, ObjParams, FCollisionShape::MakeBox(HalfExtent), Query);

	UEdenDestructionManagerSubsystem* DestMgr = World->GetSubsystem<UEdenDestructionManagerSubsystem>();
	const float EnemyDmg = FEdenDeerCombatRules::SlashEnemyDamage(Ability);
	const float EnvDmg = FEdenDeerCombatRules::SlashEnvDamage(Ability);
	const int32 CutTier = static_cast<int32>(Ability);

	for (const FOverlapResult& H : Hits)
	{
		AActor* HitActor = H.GetActor();
		if (!HitActor || HitActor == GetOwner() || HitActors.Contains(HitActor))
		{
			continue;
		}
		HitActors.Add(HitActor);

		if (AEdenDestructibleStructure* ModStruct = Cast<AEdenDestructibleStructure>(HitActor))
		{
			FEdenEnvDamageEvent CutEv;
			CutEv.Channel = EEdenDamageChannel::SpatialCut;
			CutEv.RawAmount = EnvDmg;
			CutEv.Origin = GetActorLocation();
			CutEv.Direction = MoveDir;
			CutEv.ImpulseCm = 900.0f * CutTier;
			CutEv.bCanSlice = true;
			CutEv.CutTier = CutTier;
			CutEv.InstigatorController = InstigatorCtrl;
			CutEv.DamageCauser = this;
			ModStruct->DamageNearestSection(CutEv);
		}
		else if (HitActor->IsA(APawn::StaticClass()))
		{
			UGameplayStatics::ApplyDamage(HitActor, EnemyDmg, InstigatorCtrl.Get(), this, nullptr);
			if (AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(HitActor))
			{
				Boss->ApplyStaggerDamage(25.0f * CutTier);
			}
		}
		else if (DestMgr)
		{
			FEdenEnvDamageEvent CutEv;
			CutEv.Channel = EEdenDamageChannel::SpatialCut;
			CutEv.RawAmount = EnvDmg;
			CutEv.Origin = GetActorLocation();
			CutEv.Direction = MoveDir;
			CutEv.ImpulseCm = 900.0f * CutTier;
			CutEv.bCanSlice = true;
			CutEv.CutTier = CutTier;
			CutEv.InstigatorController = InstigatorCtrl;
			CutEv.DamageCauser = this;
			DestMgr->ApplyMagicOrWeaponImpact(HitActor, CutEv);
		}
	}
}
