#include "Magic/EdenMagicVfxActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AEdenMagicVfxActor::AEdenMagicVfxActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneF(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicM(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (PlaneF.Succeeded())  { PlaneMesh = PlaneF.Object; }
	if (SphereF.Succeeded()) { SphereMesh = SphereF.Object; }
	if (CylF.Succeeded())    { CylinderMesh = CylF.Object; }
	if (BasicM.Succeeded())  { BasicShapeMat = BasicM.Object; }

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
	// Horizontal sky/ground effects (Explosion, Frost, Singularity) must stay level (ZeroRotator), not tip 90 deg sideways!
	const bool bKeepLevel = (Preset == EEdenVfxPreset::ExplosionCharge || Preset == EEdenVfxPreset::ExplosionBurst || Preset == EEdenVfxPreset::FrostBurst || Preset == EEdenVfxPreset::SingularityRelease);
	const FRotator SpawnRot = bKeepLevel ? FRotator::ZeroRotator : CleanDir.Rotation();
	AEdenMagicVfxActor* Fx = World->SpawnActor<AEdenMagicVfxActor>(AEdenMagicVfxActor::StaticClass(), Location, SpawnRot, Params);
	if (Fx)
	{
		Fx->InitPreset(Preset, CleanDir, RadiusCm, AccentColor);
	}
	return Fx;
}

UMaterialInstanceDynamic* AEdenMagicVfxActor::CreateRunicCircleMaterial(UObject* Outer, const FString& TextureFileName, const FLinearColor& HdrTint)
{
	static TMap<FString, TWeakObjectPtr<UTexture2D>> CachedTextures;
	UTexture2D* Tex = nullptr;
	if (TWeakObjectPtr<UTexture2D>* Found = CachedTextures.Find(TextureFileName))
	{
		Tex = Found->Get();
	}
	if (!Tex)
	{
		const FString FullPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Magic/VFX"), TextureFileName);
		Tex = FImageUtils::ImportFileAsTexture2D(FullPath);
		if (Tex)
		{
			Tex->AddToRoot();
			CachedTextures.Add(TextureFileName, Tex);
		}
	}

	static TWeakObjectPtr<UMaterialInterface> BaseMat;
	if (!BaseMat.IsValid())
	{
		BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
	}
	if (!BaseMat.IsValid() || !Tex) { return nullptr; }

	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMat.Get(), Outer ? Outer : GetTransientPackage());
	if (Mid)
	{
		Mid->SetTextureParameterValue(TEXT("SlateUI"), Tex);
		Mid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), HdrTint);
		Mid->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
	}
	return Mid;
}

void AEdenMagicVfxActor::SpawnRunicDisc(const FString& TexFile, const FVector& LocalOffset, const FRotator& LocalRot, float StartScale, float EndScale, float SpinDegPerSec, const FLinearColor& HdrTint)
{
	if (!PlaneMesh) { return; }
	UMaterialInstanceDynamic* Mid = CreateRunicCircleMaterial(this, TexFile, HdrTint);
	if (!Mid) { return; }

	// Spawn paired front (+Z up) and back (-Z down, Roll+180) planes so Widget3DPassThrough glows HDR from BOTH above and below!
	for (int32 Face = 0; Face < 2; ++Face)
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(PlaneMesh);
		Comp->SetMaterial(0, Mid);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetReceivesDecals(false);
		Comp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		Comp->SetRelativeLocation(LocalOffset + FVector(0.f, 0.f, Face == 0 ? 0.5f : -0.5f));
		FRotator FaceRot = LocalRot;
		if (Face == 1) { FaceRot.Roll += 180.f; }
		Comp->SetRelativeRotation(FaceRot);
		Comp->SetRelativeScale3D(FVector(StartScale, StartScale, 1.f));
		Comp->RegisterComponent();

		FRunicDiscState St;
		St.Comp = Comp;
		St.Mid = Mid;
		St.BaseTint = HdrTint;
		St.StartScale = StartScale;
		St.EndScale = EndScale;
		St.SpinDegPerSec = (Face == 0) ? SpinDegPerSec : -SpinDegPerSec;
		RunicDiscs.Add(St);
	}
}

void AEdenMagicVfxActor::SpawnRisingRuneRing(int32 Count, float RingRadiusCm, float RiseSpeed, const FLinearColor& HdrTint)
{
	if (!PlaneMesh) { return; }
	UMaterialInstanceDynamic* Mid = CreateRunicCircleMaterial(this, TEXT("T_SmallMagic_FloatingRune.png"), HdrTint);
	if (!Mid) { return; }

	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = (2.f * PI * i) / FMath::Max(1, Count);
		const FVector Offset(FMath::Cos(Angle) * RingRadiusCm, FMath::Sin(Angle) * RingRadiusCm, FMath::FRandRange(20.f, 110.f));

		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(PlaneMesh);
		Comp->SetMaterial(0, Mid);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetReceivesDecals(false);
		Comp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		Comp->SetRelativeLocation(Offset);
		Comp->SetRelativeScale3D(FVector(0.75f, 0.75f, 1.f));
		Comp->RegisterComponent();

		FRunicDiscState St;
		St.Comp = Comp;
		St.Mid = Mid;
		St.BaseTint = HdrTint;
		St.StartScale = 0.65f;
		St.EndScale = 1.05f;
		St.SpinDegPerSec = 0.f;
		St.RiseSpeed = RiseSpeed + FMath::FRandRange(-40.f, 60.f);
		St.bBillboard = true;
		RunicDiscs.Add(St);
	}
}

void AEdenMagicVfxActor::SetHoldIndefinitely(bool bInHold)
{
	bHoldIndefinitely = bInHold;
	if (bHoldIndefinitely)
	{
		SetLifeSpan(0.0f);
	}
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
		Duration = 0.85f;
		if (World)
		{
			if (FireImpactVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireImpactVfx, Loc, Rot, FVector(1.8f)); }
			if (FireTrailVfx)  { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireTrailVfx, Loc, Rot, FVector(1.4f)); }
		}
		// Fireball magic circle now appears on the caster's hand on cast, NOT at the impact point
		SpawnTranslucentPlumes(FireSpriteMat, 3, 55.f, 0.7f, 1.8f, 160.f);
		SpawnTranslucentPlumes(SmokeSpriteMat, 3, 75.f, 0.9f, 2.4f, 210.f);
		break;

	case EEdenVfxPreset::ExplosionCharge:
		Duration = 2.9f;
		// Faithful Small Magic blast.js 6-tier stacked glowing sky circles + rising runes while charging
		{
			const FLinearColor CrimsonGlow(7.5f, 2.1f, 2.8f, 1.0f);
			const FLinearColor WhiteHotGlow(9.5f, 5.8f, 6.2f, 1.0f);
			const FLinearColor GoldEmber(6.8f, 2.6f, 0.45f, 1.0f);
			static const float HeightsCm[6] = { 210.f, 450.f, 690.f, 960.f, 1260.f, 1620.f };
			static const float RadiiScale[6] = { 9.0f, 4.8f, 7.2f, 3.8f, 11.5f, 3.0f };
			for (int32 i = 0; i < 6; ++i)
			{
				const float SpinDeg = (i % 2 ? -1.f : 1.f) * FMath::RadiansToDegrees(0.4f + 0.1f * i);
				const FLinearColor& Col = (i == 0) ? GoldEmber : ((i >= 4) ? WhiteHotGlow : CrimsonGlow);
				SpawnRunicDisc(
					TEXT("T_SmallMagic_RunicCircle.png"),
					FVector(0.f, 0.f, HeightsCm[i]),
					FRotator::ZeroRotator,
					RadiiScale[i] * 0.72f,
					RadiiScale[i] * 1.05f,
					SpinDeg,
					Col);
			}
			SpawnRisingRuneRing(12, TargetRadiusCm * 0.55f, 190.f, GoldEmber);
		}
		SpawnTranslucentPlumes(FireSpriteMat, 6, TargetRadiusCm * 0.40f, 0.9f, 2.2f, 110.f);
		break;

	case EEdenVfxPreset::ExplosionBurst:
	{
		Duration = 2.2f;
		if (World)
		{
			if (FireImpactVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireImpactVfx, Loc, FRotator::ZeroRotator, FVector(5.2f)); }
			if (GravityVfx)    { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GravityVfx, Loc, FRotator::ZeroRotator, FVector(4.0f)); }
		}
		// 1. Blazing HDR unlit white-gold sky-to-ground ignition flash (NOT dull BasicShapeMaterial!)
		UMaterialInterface* UnlitTranslucent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
		UTexture2D* WhiteSq = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		if (CylinderMesh && UnlitTranslucent && WhiteSq)
		{
			SkyBeamMesh = NewObject<UStaticMeshComponent>(this, TEXT("ExplosionSkyBeam"));
			SkyBeamMesh->SetStaticMesh(CylinderMesh);
			SkyBeamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SkyBeamMesh->SetCastShadow(false);
			SkyBeamMesh->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			SkyBeamMesh->SetRelativeLocation(FVector(0.f, 0.f, 820.f));
			SkyBeamMesh->SetRelativeScale3D(FVector(1.4f, 1.4f, 16.5f));
			SkyBeamMid = UMaterialInstanceDynamic::Create(UnlitTranslucent, this);
			if (SkyBeamMid)
			{
				SkyBeamMid->SetTextureParameterValue(TEXT("SlateUI"), WhiteSq);
				SkyBeamMid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(16.f, 11.f, 3.5f, 1.f));
				SkyBeamMid->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
				SkyBeamMesh->SetMaterial(0, SkyBeamMid);
			}
			SkyBeamMesh->RegisterComponent();
		}
		// 2. True blazing HDR unlit Fireball (incandescent white-gold core + molten orange-crimson flame shell — NEVER a gray ball!)
		if (SphereMesh && UnlitTranslucent && WhiteSq)
		{
			FireballMaxScale = FMath::Clamp(TargetRadiusCm / 58.0f, 5.5f, 11.5f);

			FireballCoreSphere = NewObject<UStaticMeshComponent>(this, TEXT("ExplosionFireballCore"));
			FireballCoreSphere->SetStaticMesh(SphereMesh);
			FireballCoreSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			FireballCoreSphere->SetCastShadow(false);
			FireballCoreSphere->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			FireballCoreSphere->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
			FireballCoreSphere->SetRelativeScale3D(FVector(0.9f));
			FireballCoreMid = UMaterialInstanceDynamic::Create(UnlitTranslucent, this);
			if (FireballCoreMid)
			{
				FireballCoreMid->SetTextureParameterValue(TEXT("SlateUI"), WhiteSq);
				FireballCoreMid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(18.f, 14.f, 5.f, 0.95f));
				FireballCoreMid->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
				FireballCoreSphere->SetMaterial(0, FireballCoreMid);
			}
			FireballCoreSphere->RegisterComponent();

			FireballSphere = NewObject<UStaticMeshComponent>(this, TEXT("ExplosionFireball"));
			FireballSphere->SetStaticMesh(SphereMesh);
			FireballSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			FireballSphere->SetCastShadow(false);
			FireballSphere->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			FireballSphere->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
			FireballSphere->SetRelativeScale3D(FVector(1.3f));
			FireballMid = UMaterialInstanceDynamic::Create(UnlitTranslucent, this);
			if (FireballMid)
			{
				FireballMid->SetTextureParameterValue(TEXT("SlateUI"), WhiteSq);
				FireballMid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(14.f, 4.8f, 0.35f, 0.72f));
				FireballMid->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
				FireballSphere->SetMaterial(0, FireballMid);
			}
			FireballSphere->RegisterComponent();
		}
		// 3. Blazing expanding fiery ground shockwave ring + overhead flare circle
		SpawnRunicDisc(TEXT("T_SmallMagic_SingularityRing.png"), FVector(0.f, 0.f, 28.f), FRotator::ZeroRotator, 2.5f, 15.0f, 65.f, FLinearColor(12.0f, 4.5f, 0.55f, 1.f));
		SpawnRunicDisc(TEXT("T_SmallMagic_RunicCircle.png"), FVector(0.f, 0.f, 420.f), FRotator::ZeroRotator, 6.5f, 12.0f, -45.f, FLinearColor(11.0f, 5.5f, 1.8f, 1.f));
		// 4. Dense billowing bright orange-gold fire plumes & dark ember smoke erupting into a real fireball!
		SpawnTranslucentPlumes(FireSpriteMat, 18, TargetRadiusCm * 0.58f, 2.4f, 6.4f, 320.f);
		SpawnTranslucentPlumes(SmokeSpriteMat, 8, TargetRadiusCm * 0.65f, 2.8f, 6.8f, 260.f);
		break;
	}

	case EEdenVfxPreset::WindGustRings:
		Duration = 0.65f;
		if (World)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				const FVector StepLoc = Loc + Dir * (140.f + i * 280.f);
				if (FrostTrailVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostTrailVfx, StepLoc, Rot, FVector(1.5f + i * 0.35f)); }
			}
		}
		// Actor is already oriented along Dir.Rotation(), so local +X is straight IN FRONT of the caster!
		SpawnRunicDisc(TEXT("T_SmallMagic_RunicCircle.png"), FVector(120.f, 0.f, 0.f), FRotator(90.f, 0.f, 0.f), 2.0f, 3.8f,  140.f, FLinearColor(2.2f, 6.2f, 4.5f, 1.f));
		SpawnRunicDisc(TEXT("T_SmallMagic_RunicCircle.png"), FVector(300.f, 0.f, 0.f), FRotator(90.f, 0.f, 0.f), 2.6f, 5.0f, -120.f, FLinearColor(2.8f, 6.8f, 5.2f, 1.f));
		SpawnTranslucentPlumes(SmokeSpriteMat, 3, 90.f, 0.7f, 2.0f, 50.f);
		for (FPlumeState& P : Plumes)
		{
			P.Velocity += Dir * 1400.f;
		}
		break;

	case EEdenVfxPreset::FrostBurst:
		Duration = 1.15f;
		if (World)
		{
			if (FrostImpactVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostImpactVfx, Loc, FRotator::ZeroRotator, FVector(2.8f)); }
			if (FrostTrailVfx)  { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostTrailVfx, Loc, FRotator::ZeroRotator, FVector(2.0f)); }
		}
		SpawnRunicDisc(TEXT("T_SmallMagic_RunicCircle.png"), FVector(0, 0, 14.f),  FRotator::ZeroRotator, 2.8f, 5.2f,  60.f, FLinearColor(1.4f, 5.2f, 8.5f, 1.f));
		SpawnRunicDisc(TEXT("T_SmallMagic_RunicCircle.png"), FVector(0, 0, 140.f), FRotator::ZeroRotator, 1.8f, 3.2f, -85.f, FLinearColor(2.8f, 6.8f, 9.0f, 1.f));
		break;

	case EEdenVfxPreset::SingularityRelease:
		Duration = 1.2f;
		if (World)
		{
			if (GravityVfx)   { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GravityVfx, Loc, FRotator::ZeroRotator, FVector(3.5f)); }
			if (RuneOrbitVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, RuneOrbitVfx, Loc, FRotator::ZeroRotator, FVector(2.8f)); }
		}
		SpawnRunicDisc(TEXT("T_SmallMagic_SingularityRing.png"), FVector::ZeroVector, FRotator(14.f, 0.f, -8.f), 5.5f, 12.0f, 130.f, FLinearColor(5.5f, 1.8f, 9.5f, 1.f));
		SpawnRisingRuneRing(8, 220.f, 220.f, FLinearColor(5.5f, 2.4f, 9.0f, 1.f));
		break;

	case EEdenVfxPreset::MeleeSlashArc:
		Duration = 0.42f;
		if (World)
		{
			UNiagaraSystem* ArcVfx = (InColor.R > 0.85f && InColor.B < 0.35f) ? FireTrailVfx.Get()
				: ((InColor.B > 0.85f) ? FrostTrailVfx.Get() : GatherVfx.Get());
			if (ArcVfx)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ArcVfx, Loc, Rot, FVector(1.5f));
			}
		}
		SpawnRunicDisc(TEXT("T_SmallMagic_SingularityRing.png"), FVector(0, 0, 10.f), FRotator(18.f, 0.f, 12.f), 1.4f, 3.4f, 240.f, FLinearColor(InColor.R * 5.5f, InColor.G * 5.5f, InColor.B * 5.5f, 1.f));
		break;
	}

	SetActorTickEnabled(Plumes.Num() > 0 || RunicDiscs.Num() > 0 || FireballSphere != nullptr || SkyBeamMesh != nullptr);
	SetLifeSpan(Duration + 0.05f);
}

void AEdenMagicVfxActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;
	const float T = FMath::Clamp(Age / FMath::Max(0.05f, Duration), 0.0f, 1.0f);

	// Animate Small Magic sky-to-ground beam flash (rapidly narrows and vanishes over first 25% of blast)
	if (SkyBeamMesh)
	{
		const float BeamT = FMath::Clamp(T / 0.22f, 0.f, 1.f);
		const float BeamW = FMath::Lerp(1.6f, 0.02f, BeamT);
		SkyBeamMesh->SetRelativeScale3D(FVector(BeamW, BeamW, 16.5f));
		if (BeamT >= 1.f) { SkyBeamMesh->SetVisibility(false); }
	}

	// Animate expanding HDR unlit Fireball (incandescent white-gold core + molten orange-crimson outer shell)
	if (FireballSphere)
	{
		const float Grow = FMath::Clamp(T / 0.26f, 0.f, 1.f);
		const float Fade = FMath::Clamp((T - 0.42f) / 0.58f, 0.f, 1.f);
		const float EaseGrow = 1.f - FMath::Pow(1.f - Grow, 3.f);
		const float ScaleXY = FMath::Lerp(1.3f, FireballMaxScale, EaseGrow) * (1.f - 0.35f * Fade * Fade);
		const float ScaleZ  = ScaleXY * FMath::Lerp(0.88f, 1.12f, Grow);
		FireballSphere->SetRelativeScale3D(FVector(FMath::Max(0.05f, ScaleXY), FMath::Max(0.05f, ScaleXY), FMath::Max(0.05f, ScaleZ)));
		FireballSphere->SetRelativeLocation(FVector(0.f, 0.f, 80.f + T * 240.f));

		if (FireballCoreSphere)
		{
			const float CoreScale = ScaleXY * FMath::Lerp(0.68f, 0.30f, T);
			FireballCoreSphere->SetRelativeScale3D(FVector(FMath::Max(0.05f, CoreScale)));
			FireballCoreSphere->SetRelativeLocation(FVector(0.f, 0.f, 80.f + T * 210.f));
			if (FireballCoreMid)
			{
				const float CoreAlpha = FMath::Clamp(1.f - T * 1.45f, 0.f, 1.f);
				const FLinearColor CoreCol = FLinearColor::LerpUsingHSV(FLinearColor(18.f, 14.f, 5.f, CoreAlpha), FLinearColor(14.f, 5.f, 0.4f, CoreAlpha), FMath::Clamp(T / 0.5f, 0.f, 1.f));
				FireballCoreMid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), CoreCol);
			}
			if (T > 0.70f) { FireballCoreSphere->SetVisibility(false); }
		}

		if (FireballMid)
		{
			const float ShellAlpha = FMath::Clamp((1.f - Fade) * 0.72f, 0.f, 0.72f);
			FLinearColor Col;
			if (T < 0.25f)
			{
				Col = FLinearColor::LerpUsingHSV(FLinearColor(16.f, 9.5f, 2.2f, ShellAlpha), FLinearColor(13.f, 4.0f, 0.28f, ShellAlpha), T / 0.25f);
			}
			else if (T < 0.65f)
			{
				Col = FLinearColor::LerpUsingHSV(FLinearColor(13.f, 4.0f, 0.28f, ShellAlpha), FLinearColor(7.5f, 1.1f, 0.10f, ShellAlpha), (T - 0.25f) / 0.40f);
			}
			else
			{
				Col = FLinearColor::LerpUsingHSV(FLinearColor(7.5f, 1.1f, 0.10f, ShellAlpha), FLinearColor(2.2f, 0.22f, 0.03f, 0.f), (T - 0.65f) / 0.35f);
			}
			FireballMid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), Col);
		}
		if (Fade >= 0.98f) { FireballSphere->SetVisibility(false); }
	}

	FVector CamLoc = FVector::ZeroVector;
	bool bHasCam = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		FRotator CamRot;
		PC->GetPlayerViewPoint(CamLoc, CamRot);
		bHasCam = true;
	}

	// Animate Small Magic glowing runic circles & rising runes
	const float FadeIn = FMath::Clamp(T / 0.12f, 0.f, 1.f);
	const float FadeOut = bHoldIndefinitely ? 1.0f : FMath::Clamp((1.f - T) / 0.25f, 0.f, 1.f);
	const float Alpha = FadeIn * FadeOut;
	for (FRunicDiscState& D : RunicDiscs)
	{
		if (!D.Comp) { continue; }
		const float Sc = FMath::Lerp(D.StartScale, D.EndScale, FMath::Sqrt(T));
		D.Comp->SetRelativeScale3D(FVector(Sc, Sc, 1.f));
		if (D.RiseSpeed != 0.f)
		{
			D.Comp->AddRelativeLocation(FVector(0.f, 0.f, D.RiseSpeed * DeltaTime));
			if (bHoldIndefinitely && D.Comp->GetRelativeLocation().Z > 620.f)
			{
				FVector Loc = D.Comp->GetRelativeLocation();
				Loc.Z = 25.f;
				D.Comp->SetRelativeLocation(Loc);
			}
		}
		if (D.bBillboard && bHasCam)
		{
			const FVector ToCam = (CamLoc - D.Comp->GetComponentLocation()).GetSafeNormal();
			D.Comp->SetWorldRotation(FRotationMatrix::MakeFromZ(ToCam).Rotator());
		}
		else if (D.SpinDegPerSec != 0.f)
		{
			D.Comp->AddLocalRotation(FRotator(0.f, D.SpinDegPerSec * DeltaTime, 0.f));
		}
		if (D.Mid)
		{
			FLinearColor Tint = D.BaseTint;
			Tint.A = Alpha;
			D.Mid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), Tint);
		}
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

	if (!bHoldIndefinitely && Age >= Duration)
	{
		Destroy();
	}
}

// ============================================================================
// AEdenLightningStreakActor — Pure 3D Jagged Lightning Bolt Streak (No Circles)
// ============================================================================

AEdenLightningStreakActor::AEdenLightningStreakActor()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

AEdenLightningStreakActor* AEdenLightningStreakActor::SpawnStreak(
	UWorld* World,
	const FVector& StartPos,
	const FVector& EndPos,
	float RealLifetimeSec,
	const FLinearColor& CoreColor,
	const FLinearColor& GlowColor)
{
	if (!World) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEdenLightningStreakActor* Actor = World->SpawnActor<AEdenLightningStreakActor>(AEdenLightningStreakActor::StaticClass(), StartPos, FRotator::ZeroRotator, Params);
	if (Actor)
	{
		Actor->RealDuration = FMath::Max(0.15f, RealLifetimeSec);
		Actor->BuildBolt(StartPos, EndPos, CoreColor, GlowColor);
	}
	return Actor;
}

void AEdenLightningStreakActor::BuildBolt(const FVector& StartPos, const FVector& EndPos, const FLinearColor& CoreColor, const FLinearColor& GlowColor)
{
	UStaticMesh* CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
	UTexture2D* WhiteTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
	if (!CylMesh || !BaseMat || !WhiteTex) { return; }

	const FVector Delta = EndPos - StartPos;
	const float TotalLen = Delta.Size();
	if (TotalLen < 20.0f) { return; }

	const FVector Dir = Delta / TotalLen;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Dir, Right).GetSafeNormal();

	const int32 NumSegs = FMath::Clamp(FMath::RoundToInt(TotalLen / 55.0f), 5, 14);
	TArray<FVector> Points;
	Points.Reserve(NumSegs + 1);
	Points.Add(StartPos);
	for (int32 i = 1; i < NumSegs; ++i)
	{
		const float Alpha = static_cast<float>(i) / static_cast<float>(NumSegs);
		const float JitterR = FMath::FRandRange(-42.0f, 42.0f);
		const float JitterU = FMath::FRandRange(-24.0f, 32.0f);
		Points.Add(FMath::Lerp(StartPos, EndPos, Alpha) + Right * JitterR + Up * JitterU);
	}
	Points.Add(EndPos);

	auto AddSegmentMesh = [&](const FVector& A, const FVector& B, float RadiusCm, const FLinearColor& Color)
	{
		const FVector Seg = B - A;
		const float Len = Seg.Size();
		if (Len < 2.0f) { return; }
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(CylMesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetupAttachment(RootComponent);
		Comp->RegisterComponent();

		const FVector MidPt = (A + B) * 0.5f;
		const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, Seg / Len);
		Comp->SetWorldLocationAndRotation(MidPt, Rot);
		const float XYScale = FMath::Max(0.02f, (RadiusCm * 2.0f) / 100.0f);
		Comp->SetWorldScale3D(FVector(XYScale, XYScale, Len / 100.0f));

		if (UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			Mid->SetTextureParameterValue(TEXT("SlateUI"), WhiteTex);
			Mid->SetVectorParameterValue(TEXT("TintColorAndOpacity"), Color);
			Mid->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
			Comp->SetMaterial(0, Mid);
			BoltMids.Add(Mid);
			BaseColors.Add(Color);
		}
	};

	for (int32 i = 0; i < Points.Num() - 1; ++i)
	{
		AddSegmentMesh(Points[i], Points[i + 1], 4.0f, CoreColor);
		AddSegmentMesh(Points[i], Points[i + 1], 11.5f, GlowColor);

		if (i > 0 && i < Points.Num() - 2 && (i % 2 == 0))
		{
			const float Side = (i % 4 == 0) ? 1.0f : -1.0f;
			const FVector ForkEnd = Points[i] + Dir * FMath::FRandRange(35.f, 75.f) + Right * (Side * FMath::FRandRange(45.f, 95.f)) + Up * FMath::FRandRange(-20.f, 45.f);
			AddSegmentMesh(Points[i], ForkEnd, 3.0f, GlowColor);
		}
	}
}

AEdenLightningStreakActor* AEdenLightningStreakActor::SpawnBodyAuraArc(
	UWorld* World,
	AActor* FollowActor,
	float RealLifetimeSec,
	const FLinearColor& CoreColor,
	const FLinearColor& GlowColor)
{
	if (!World || !FollowActor) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEdenLightningStreakActor* Actor = World->SpawnActor<AEdenLightningStreakActor>(
		AEdenLightningStreakActor::StaticClass(),
		FollowActor->GetActorLocation(),
		FRotator::ZeroRotator,
		Params);
	if (Actor)
	{
		Actor->RealDuration = FMath::Max(0.08f, RealLifetimeSec);
		Actor->AttachedTarget = FollowActor;
		Actor->BuildBodyArc(FollowActor, CoreColor, GlowColor);
	}
	return Actor;
}

void AEdenLightningStreakActor::BuildBodyArc(AActor* FollowActor, const FLinearColor& CoreColor, const FLinearColor& GlowColor)
{
	if (!FollowActor) { return; }
	const FVector Base = FollowActor->GetActorLocation();
	const FVector Fwd = FollowActor->GetActorForwardVector();
	const FVector Right = FollowActor->GetActorRightVector();

	// Start near torso/shoulders/arms and crackle outward & backward like live Thunder Breathing lightning!
	const FVector StartPt = Base
		+ FVector(0.f, 0.f, FMath::FRandRange(-35.f, 55.f))
		+ Right * FMath::FRandRange(-32.f, 32.f)
		+ Fwd * FMath::FRandRange(-15.f, 25.f);
	const FVector EndPt = Base
		+ FVector(0.f, 0.f, FMath::FRandRange(-65.f, 95.f))
		+ Right * FMath::FRandRange(-110.f, 110.f)
		- Fwd * FMath::FRandRange(30.f, 150.f);

	BuildBolt(StartPt, EndPt, CoreColor, GlowColor);
}

void AEdenLightningStreakActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const float RealDt = FMath::Clamp(static_cast<float>(FApp::GetDeltaTime()), 0.001f, 0.05f);
	RealAge += RealDt;

	// If attached to a moving character, follow their live position so body arcs stay anchored to them!
	if (AttachedTarget.IsValid())
	{
		SetActorLocation(AttachedTarget->GetActorLocation());
	}

	const float T = FMath::Clamp(RealAge / FMath::Max(0.05f, RealDuration), 0.0f, 1.0f);
	const float Flicker = (FMath::FRand() > 0.25f) ? 1.0f : 0.45f;
	const float Alpha = FMath::Pow(1.0f - T, 1.35f) * Flicker;
	for (int32 i = 0; i < BoltMids.Num(); ++i)
	{
		if (BoltMids[i])
		{
			FLinearColor C = BaseColors[i];
			C.A *= Alpha;
			C.R *= (0.35f + 0.65f * Alpha);
			C.G *= (0.35f + 0.65f * Alpha);
			C.B *= (0.35f + 0.65f * Alpha);
			BoltMids[i]->SetVectorParameterValue(TEXT("TintColorAndOpacity"), C);
		}
	}

	if (RealAge >= RealDuration)
	{
		Destroy();
	}
}
