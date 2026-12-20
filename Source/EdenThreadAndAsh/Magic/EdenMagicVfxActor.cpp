#include "Magic/EdenMagicVfxActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AEdenMagicVfxActor::AEdenMagicVfxActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneF(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneF.Succeeded()) { PlaneMesh = PlaneF.Object; }

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FireM(TEXT("/Game/Fantastic_Village_Pack/materials/MI_FX_fire.MI_FX_fire"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SmokeM(TEXT("/Game/Fantastic_Village_Pack/materials/MI_FX_smoke.MI_FX_smoke"));
	if (FireM.Succeeded())  { FireSpriteMat = FireM.Object; }
	if (SmokeM.Succeeded()) { SmokeSpriteMat = SmokeM.Object; }

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FI(TEXT("/Game/Magic/VFX/NS_Enzzo_FireImpact.NS_Enzzo_FireImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FT(TEXT("/Game/Magic/VFX/NS_Enzzo_FireTrail.NS_Enzzo_FireTrail"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CI(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostImpact.NS_Enzzo_FrostImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CT(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostTrail.NS_Enzzo_FrostTrail"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GV(TEXT("/Game/Magic/VFX/NS_Enzzo_GravityDistortion.NS_Enzzo_GravityDistortion"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GA(TEXT("/Game/Magic/VFX/NS_Enzzo_MagicGather.NS_Enzzo_MagicGather"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CC(TEXT("/Game/Magic/VFX/NS_Enzzo_CastingCircle.NS_Enzzo_CastingCircle"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> RO(TEXT("/Game/Magic/VFX/NS_Enzzo_RuneOrbit.NS_Enzzo_RuneOrbit"));

	if (FI.Succeeded()) { FireImpactVfx = FI.Object; }
	if (FT.Succeeded()) { FireTrailVfx = FT.Object; }
	if (CI.Succeeded()) { FrostImpactVfx = CI.Object; }
	if (CT.Succeeded()) { FrostTrailVfx = CT.Object; }
	if (GV.Succeeded()) { GravityVfx = GV.Object; }
	if (GA.Succeeded()) { GatherVfx = GA.Object; }
	if (CC.Succeeded()) { CircleVfx = CC.Object; }
	if (RO.Succeeded()) { RuneOrbitVfx = RO.Object; }
}

AEdenMagicVfxActor* AEdenMagicVfxActor::SpawnEffect(
	UWorld* World,
	EEdenVfxPreset Preset,
	const FVector& Location,
	const FVector& Direction,
	float RadiusCm,
	const FLinearColor& AccentColor)
{
	if (!World) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector CleanDir = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	AEdenMagicVfxActor* Fx = World->SpawnActor<AEdenMagicVfxActor>(AEdenMagicVfxActor::StaticClass(), Location, CleanDir.Rotation(), Params);
	if (Fx)
	{
		Fx->InitPreset(Preset, CleanDir, RadiusCm, AccentColor);
	}
	return Fx;
}

void AEdenMagicVfxActor::SpawnTranslucentPlumes(UMaterialInterface* Mat, int32 Count, float SpreadCm, float ScaleMin, float ScaleMax, float RiseSpeed)
{
	if (!PlaneMesh || !Mat) { return; }
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = (2.0f * PI * i) / FMath::Max(1, Count) + FMath::FRandRange(-0.35f, 0.35f);
		const float Dist = FMath::FRandRange(SpreadCm * 0.2f, SpreadCm);
		const FVector Offset(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, FMath::FRandRange(15.f, 70.f));

		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(PlaneMesh);
		Comp->SetMaterial(0, Mat);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetReceivesDecals(false);
		Comp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		Comp->SetRelativeLocation(Offset);
		Comp->SetRelativeScale3D(FVector(ScaleMin));
		Comp->RegisterComponent();

		FPlumeState St;
		St.Comp = Comp;
		St.Velocity = FVector(FMath::Cos(Angle) * SpreadCm * 1.4f, FMath::Sin(Angle) * SpreadCm * 1.4f, RiseSpeed + FMath::FRandRange(0.f, 120.f));
		St.StartScale = ScaleMin;
		St.EndScale = ScaleMax;
		Plumes.Add(St);
	}
}

void AEdenMagicVfxActor::InitPreset(EEdenVfxPreset InPreset, const FVector& InDir, float InRadiusCm, const FLinearColor& InColor)
{
	Preset = InPreset;
	Dir = InDir;
	TargetRadiusCm = FMath::Max(80.0f, InRadiusCm);
	UWorld* World = GetWorld();
	const FVector Loc = GetActorLocation();
	const FRotator Rot = Dir.Rotation();

	switch (Preset)
	{
	case EEdenVfxPreset::FireboltBurst:
		Duration = 0.75f;
		if (World)
		{
			if (FireImpactVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireImpactVfx, Loc, Rot, FVector(1.8f)); }
			if (FireTrailVfx)  { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireTrailVfx, Loc, Rot, FVector(1.4f)); }
		}
		SpawnTranslucentPlumes(FireSpriteMat, 3, 55.f, 0.7f, 1.8f, 160.f);
		SpawnTranslucentPlumes(SmokeSpriteMat, 3, 75.f, 0.9f, 2.4f, 210.f);
		break;

	case EEdenVfxPreset::ExplosionBurst:
		Duration = 1.25f;
		if (World)
		{
			if (FireImpactVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireImpactVfx, Loc, FRotator::ZeroRotator, FVector(4.0f)); }
			if (GravityVfx)    { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GravityVfx, Loc, FRotator::ZeroRotator, FVector(3.2f)); }
			if (CircleVfx)     { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, CircleVfx, Loc + FVector(0, 0, 14.f), FRotator::ZeroRotator, FVector(3.8f)); }
			if (RuneOrbitVfx)  { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, RuneOrbitVfx, Loc + FVector(0, 0, 60.f), FRotator::ZeroRotator, FVector(2.8f)); }
		}
		// Small Magic-style billowing fire + smoke plumes
		SpawnTranslucentPlumes(FireSpriteMat, 6, TargetRadiusCm * 0.35f, 1.5f, 4.2f, 280.f);
		SpawnTranslucentPlumes(SmokeSpriteMat, 6, TargetRadiusCm * 0.45f, 2.0f, 5.5f, 340.f);
		break;

	case EEdenVfxPreset::WindGustRings:
		Duration = 0.65f;
		if (World)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				const FVector StepLoc = Loc + Dir * (140.f + i * 280.f);
				if (FrostTrailVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostTrailVfx, StepLoc, Rot, FVector(1.5f + i * 0.35f)); }
			}
			if (GatherVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GatherVfx, Loc + Dir * 120.f, Rot, FVector(2.2f)); }
		}
		SpawnTranslucentPlumes(SmokeSpriteMat, 4, 90.f, 0.8f, 2.6f, 60.f);
		for (FPlumeState& P : Plumes)
		{
			P.Velocity += Dir * 1400.f;
		}
		break;

	case EEdenVfxPreset::FrostBurst:
		Duration = 0.85f;
		if (World)
		{
			if (FrostImpactVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostImpactVfx, Loc, FRotator::ZeroRotator, FVector(2.8f)); }
			if (FrostTrailVfx)  { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostTrailVfx, Loc, FRotator::ZeroRotator, FVector(2.0f)); }
			if (CircleVfx)      { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, CircleVfx, Loc + FVector(0, 0, 10.f), FRotator::ZeroRotator, FVector(1.8f)); }
		}
		break;

	case EEdenVfxPreset::SingularityRelease:
		Duration = 0.9f;
		if (World)
		{
			if (GravityVfx)   { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GravityVfx, Loc, FRotator::ZeroRotator, FVector(3.5f)); }
			if (RuneOrbitVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, RuneOrbitVfx, Loc, FRotator::ZeroRotator, FVector(2.8f)); }
			if (GatherVfx)    { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GatherVfx, Loc, FRotator::ZeroRotator, FVector(3.0f)); }
		}
		break;

	case EEdenVfxPreset::MeleeSlashArc:
		Duration = 0.35f;
		if (World)
		{
			UNiagaraSystem* ArcVfx = (InColor.R > 0.85f && InColor.B < 0.35f) ? FireTrailVfx.Get()
				: ((InColor.B > 0.85f) ? FrostTrailVfx.Get() : GatherVfx.Get());
			if (ArcVfx)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ArcVfx, Loc, Rot, FVector(1.5f));
			}
		}
		break;
	}

	SetActorTickEnabled(Plumes.Num() > 0);
	SetLifeSpan(Duration + 0.05f);
}

void AEdenMagicVfxActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;
	const float T = FMath::Clamp(Age / FMath::Max(0.05f, Duration), 0.0f, 1.0f);

	FVector CamLoc = FVector::ZeroVector;
	bool bHasCam = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		FRotator CamRot;
		PC->GetPlayerViewPoint(CamLoc, CamRot);
		bHasCam = true;
	}

	for (FPlumeState& P : Plumes)
	{
		if (!P.Comp) { continue; }
		P.Velocity *= FMath::Exp(-2.2f * DeltaTime);
		P.Comp->AddWorldOffset(P.Velocity * DeltaTime);

		const float Scale = FMath::Lerp(P.StartScale, P.EndScale, T) * (1.0f - 0.55f * T * T);
		P.Comp->SetWorldScale3D(FVector(FMath::Max(0.05f, Scale)));

		// Billboard translucent fire/smoke plane toward camera
		if (bHasCam)
		{
			const FVector ToCam = (CamLoc - P.Comp->GetComponentLocation()).GetSafeNormal();
			P.Comp->SetWorldRotation(FRotationMatrix::MakeFromZ(ToCam).Rotator());
		}
	}
}
