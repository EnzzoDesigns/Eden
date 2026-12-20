#include "Weapons/EdenDeerCombatComponent.h"
#include "Weapons/EdenSlashActor.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Bosses/EdenBossCharacter.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Magic/EdenMagicVfxActor.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

UEdenDeerCombatComponent::UEdenDeerCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Mastery.InitDefaults();

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FI(TEXT("/Game/Magic/VFX/NS_Enzzo_FireImpact.NS_Enzzo_FireImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> CI(TEXT("/Game/Magic/VFX/NS_Enzzo_FrostImpact.NS_Enzzo_FrostImpact"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GA(TEXT("/Game/Magic/VFX/NS_Enzzo_MagicGather.NS_Enzzo_MagicGather"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> GV(TEXT("/Game/Magic/VFX/NS_Enzzo_GravityDistortion.NS_Enzzo_GravityDistortion"));
	if (FI.Succeeded()) { FireVfx = FI.Object; }
	if (CI.Succeeded()) { FrostVfx = CI.Object; }
	if (GA.Succeeded()) { GatherVfx = GA.Object; }
	if (GV.Succeeded()) { GravityVfx = GV.Object; }

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> MC1(TEXT("/Game/Characters/DeerArcher/Animations/Combat/Anim_DeerArcher_Melee_Combo1.Anim_DeerArcher_Melee_Combo1"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> MC2(TEXT("/Game/Characters/DeerArcher/Animations/Combat/Anim_DeerArcher_Melee_Combo2.Anim_DeerArcher_Melee_Combo2"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> S1H(TEXT("/Game/Characters/DeerArcher/Animations/Combat/Anim_DeerArcher_Magic_1HAttack.Anim_DeerArcher_Magic_1HAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> S2H1(TEXT("/Game/Characters/DeerArcher/Animations/Combat/Anim_DeerArcher_Magic_2HAttack1.Anim_DeerArcher_Magic_2HAttack1"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> S2H2(TEXT("/Game/Characters/DeerArcher/Animations/Combat/Anim_DeerArcher_Magic_2HAttack2.Anim_DeerArcher_Magic_2HAttack2"));
	if (MC1.Succeeded())  { MeleeCombo1Anim = MC1.Object; }
	if (MC2.Succeeded())  { MeleeCombo2Anim = MC2.Object; }
	if (S1H.Succeeded())  { Slash1HAnim = S1H.Object; }
	if (S2H1.Succeeded()) { Slash2HAnim1 = S2H1.Object; }
	if (S2H2.Succeeded()) { Slash2HAnim2 = S2H2.Object; }
}

void UEdenDeerCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	Mastery.InitDefaults();
	EnsureWeaponVisuals();
	UpdateWeaponVisibility();
}

void UEdenDeerCombatComponent::EnsureWeaponVisuals()
{
	AEdenPlayerCharacter* Deer = Cast<AEdenPlayerCharacter>(GetOwner());
	if (!Deer || Deer->bCanUseMagic || SwordBladeMesh)
	{
		return;
	}
	UStaticMesh* SwordMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LowPolyMarket/Meshes/SM_Sword_01.SM_Sword_01"));
	if (!SwordMesh)
	{
		SwordMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}
	if (!SwordMesh)
	{
		return;
	}

	USceneComponent* AttachParent = Deer->GetMesh() ? static_cast<USceneComponent*>(Deer->GetMesh()) : Deer->GetRootComponent();
	const FName RightSocket = (Deer->GetMesh() && Deer->GetMesh()->DoesSocketExist(TEXT("hand_r"))) ? FName(TEXT("hand_r")) : FName(NAME_None);
	const FName LeftSocket  = (Deer->GetMesh() && Deer->GetMesh()->DoesSocketExist(TEXT("hand_l"))) ? FName(TEXT("hand_l")) : FName(NAME_None);

	auto MakeWeapon = [&](const TCHAR* Name, FName Socket, FVector RelLoc, FRotator RelRot, FVector Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Deer, Name);
		C->SetStaticMesh(SwordMesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetReceivesDecals(false);
		C->AttachToComponent(AttachParent, FAttachmentTransformRules::KeepRelativeTransform, Socket);
		C->SetRelativeLocation(RelLoc);
		C->SetRelativeRotation(RelRot);
		C->SetRelativeScale3D(Scale);
		C->RegisterComponent();
		return C;
	};

	const bool bHasSockets = (RightSocket != NAME_None);
	SwordBladeMesh  = MakeWeapon(TEXT("DeerSwordBlade"),  RightSocket, bHasSockets ? FVector(0.f, 8.f, 0.f) : FVector(38.f, 34.f, 10.f), FRotator(15.f, 0.f, 0.f), FVector(1.05f));
	DaggerRightMesh = MakeWeapon(TEXT("DeerDaggerRight"), RightSocket, bHasSockets ? FVector(0.f, 6.f, 0.f) : FVector(34.f, 30.f, 8.f),  FRotator(25.f, 0.f, 0.f), FVector(0.55f));
	DaggerLeftMesh  = MakeWeapon(TEXT("DeerDaggerLeft"),  LeftSocket,  bHasSockets ? FVector(0.f, 6.f, 0.f) : FVector(34.f, -30.f, 8.f), FRotator(25.f, 0.f, 0.f), FVector(0.55f));
}

void UEdenDeerCombatComponent::PlayDeerCombatAnim(UAnimSequenceBase* Anim, float PlayRate)
{
	if (!Anim) { return; }
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (USkeletalMeshComponent* Mesh = Char->GetMesh())
		{
			if (UAnimInstance* AnimInst = Mesh->GetAnimInstance())
			{
				AnimInst->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.08f, 0.15f, PlayRate);
			}
		}
	}
}

void UEdenDeerCombatComponent::UpdateWeaponVisibility()
{
	AEdenPlayerCharacter* Deer = Cast<AEdenPlayerCharacter>(GetOwner());
	if (!Deer || Deer->bCanUseMagic)
	{
		return;
	}
	EnsureWeaponVisuals();

	const bool bArcher = (Mastery.ActiveClass == EEdenDeerClass::Archer);
	const bool bDagger = (Mastery.ActiveClass == EEdenDeerClass::Dagger);
	const bool bSword  = (Mastery.ActiveClass == EEdenDeerClass::Sword);

	// Hide/show Blueprint BowMesh so the Deer never holds a bow in Sword or Dagger class
	TArray<UPrimitiveComponent*> Prims;
	Deer->GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* P : Prims)
	{
		if (P && P->GetName().Contains(TEXT("Bow"), ESearchCase::IgnoreCase))
		{
			P->SetVisibility(bArcher, true);
		}
	}

	if (SwordBladeMesh)  { SwordBladeMesh->SetVisibility(bSword); }
	if (SwordGuardMesh)  { SwordGuardMesh->SetVisibility(bSword); }
	if (DaggerRightMesh) { DaggerRightMesh->SetVisibility(bDagger); }
	if (DaggerLeftMesh)  { DaggerLeftMesh->SetVisibility(bDagger); }

	// Tint equipped melee blades by active weapon element
	const FLinearColor ElemCol = FEdenDeerCombatRules::ColorForElement(Mastery.ActiveElement);
	const float Emissive = (Mastery.ActiveElement == EEdenWeaponElement::None) ? 0.35f : 3.0f;
	for (UStaticMeshComponent* Blade : { SwordBladeMesh.Get(), DaggerRightMesh.Get(), DaggerLeftMesh.Get() })
	{
		if (!Blade) { continue; }
		if (UMaterialInstanceDynamic* Mat = Blade->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mat->SetVectorParameterValue(TEXT("BaseColor"), ElemCol);
			Mat->SetVectorParameterValue(TEXT("Color"), ElemCol);
			Mat->SetVectorParameterValue(TEXT("EmissiveColor"), ElemCol * Emissive);
		}
	}
}

void UEdenDeerCombatComponent::SwitchCombatClass(EEdenDeerClass NewClass)
{
	if (Mastery.ActiveClass == NewClass)
	{
		return;
	}
	Mastery.ActiveClass = NewClass;
	if (const UWorld* World = GetWorld())
	{
		ClassSwitchReadyTime = World->GetTimeSeconds() + 0.25;
	}
	UpdateWeaponVisibility();
	OnClassChanged.Broadcast(NewClass);
}

void UEdenDeerCombatComponent::CycleCombatClass()
{
	const int32 Next = (static_cast<int32>(Mastery.ActiveClass) + 1) % 3;
	SwitchCombatClass(static_cast<EEdenDeerClass>(Next));
}

void UEdenDeerCombatComponent::SetActiveElement(EEdenWeaponElement NewElement)
{
	if (Mastery.ActiveElement == NewElement)
	{
		return;
	}
	Mastery.ActiveElement = NewElement;
	UpdateWeaponVisibility();
	OnElementChanged.Broadcast(NewElement);
}

void UEdenDeerCombatComponent::CycleElement()
{
	const int32 Next = (static_cast<int32>(Mastery.ActiveElement) + 1) % 6;
	SetActiveElement(static_cast<EEdenWeaponElement>(Next));
}

EEdenWeaponElement UEdenDeerCombatComponent::ConsumeArrowElement()
{
	if (Mastery.ActiveElement == EEdenWeaponElement::None)
	{
		return EEdenWeaponElement::None;
	}
	int32* Count = Mastery.ElementalArrows.Find(Mastery.ActiveElement);
	if (Count && *Count > 0)
	{
		--(*Count);
		return Mastery.ActiveElement;
	}
	return EEdenWeaponElement::None;
}

FVector UEdenDeerCombatComponent::GetAimDirection() const
{
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			FVector CamLoc;
			FRotator ViewRot;
			PC->GetPlayerViewPoint(CamLoc, ViewRot);
			return ViewRot.Vector().GetSafeNormal();
		}
		return Pawn->GetActorForwardVector();
	}
	return FVector::ForwardVector;
}

bool UEdenDeerCombatComponent::PerformMeleeStrike()
{
	UWorld* World = GetWorld();
	AEdenPlayerCharacter* Deer = Cast<AEdenPlayerCharacter>(GetOwner());
	if (!World || !Deer || Deer->bCanUseMagic || Mastery.ActiveClass == EEdenDeerClass::Archer)
	{
		return false;
	}

	const double Now = World->GetTimeSeconds();
	const bool bIsSword = (Mastery.ActiveClass == EEdenDeerClass::Sword);
	const double Cadence = bIsSword ? 0.58 : 0.28; // Sword heavier & deliberate; Dagger fast dual-wield
	if (Now < ClassSwitchReadyTime || (Now - LastMeleeTime) < Cadence)
	{
		return false;
	}

	const float StaminaCost = bIsSword ? 16.0f : 7.0f;
	if (Deer->CurrentStamina < StaminaCost)
	{
		return false;
	}
	Deer->CurrentStamina -= StaminaCost;
	LastMeleeTime = Now;
	bDualWieldOffhandToggle = !bDualWieldOffhandToggle;

	// Play real DeerArcher melee combo animation (faster for Dual Daggers, deliberate for Sword)
	PlayDeerCombatAnim(bDualWieldOffhandToggle ? MeleeCombo1Anim.Get() : MeleeCombo2Anim.Get(), bIsSword ? 1.0f : 1.45f);

	const FVector Dir = GetAimDirection();
	const float RangeCm = bIsSword ? 270.0f : 200.0f;
	const float SweepRadiusCm = bIsSword ? 145.0f : 95.0f;
	const FVector StrikeCenter = Deer->GetActorLocation() + Dir * (RangeCm * 0.65f) + FVector(0.f, 0.f, 35.f);

	// Visible elemental swing arc for every Sword / Dual-Dagger strike
	AEdenMagicVfxActor::SpawnEffect(
		World,
		EEdenVfxPreset::MeleeSlashArc,
		StrikeCenter,
		Dir,
		bIsSword ? 155.0f : 95.0f,
		FEdenDeerCombatRules::ColorForElement(Mastery.ActiveElement));

	const int32 ClassLv = bIsSword ? Mastery.SwordLevel : Mastery.DaggerLevel;
	const float BaseDmg = (bIsSword ? 42.0f : 20.0f) * (1.0f + 0.08f * (ClassLv - 1));
	const float Stagger = bIsSword ? 28.0f : 10.0f;

	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EdenDeerMelee), false, Deer);
	World->OverlapMultiByObjectType(Hits, StrikeCenter, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(SweepRadiusCm), Query);

	AController* Ctrl = Deer->GetController();
	TSet<AActor*> Seen;
	bool bHitAnything = false;

	for (const FOverlapResult& H : Hits)
	{
		AActor* HitActor = H.GetActor();
		if (!HitActor || HitActor == Deer || Seen.Contains(HitActor))
		{
			continue;
		}
		Seen.Add(HitActor);
		bHitAnything = true;

		const FVector HitPos = H.GetComponent() ? H.GetComponent()->Bounds.Origin : HitActor->GetActorLocation();

		if (UEdenDestructibleComponent* EnvDest = HitActor->FindComponentByClass<UEdenDestructibleComponent>())
		{
			FEdenEnvDamageEvent EnvEv;
			EnvEv.Channel = FEdenDeerCombatRules::DamageChannelForElement(Mastery.ActiveElement);
			EnvEv.RawAmount = bIsSword ? 1.4f : 0.7f;
			EnvEv.Origin = Deer->GetActorLocation();
			EnvEv.Direction = Dir;
			EnvEv.ImpulseCm = bIsSword ? 1400.0f : 550.0f;
			EnvEv.InstigatorController = Ctrl;
			EnvEv.DamageCauser = Deer;
			EnvDest->ApplyEnvironmentalDamage(EnvEv);
		}
		else if (HitActor->IsA(APawn::StaticClass()))
		{
			UGameplayStatics::ApplyDamage(HitActor, BaseDmg, Ctrl, Deer, nullptr);
			if (AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(HitActor))
			{
				Boss->ApplyStaggerDamage(Stagger);
			}
		}

		ApplyMeleeElementalEffects(HitActor, H.GetComponent(), HitPos, Dir, bIsSword);
	}

	// Sword-specific Earth ground impact / Light radiant mini-shockwave
	if (bIsSword && (Mastery.ActiveElement == EEdenWeaponElement::Earth || Mastery.ActiveElement == EEdenWeaponElement::Light))
	{
		if (GatherVfx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GatherVfx, StrikeCenter, FRotator::ZeroRotator, FVector(1.1f));
		}
	}

	if (bHitAnything)
	{
		AddClassXP(Mastery.ActiveClass, bIsSword ? 12 : 7);
		AddSlashXP(5);
	}

	return true;
}

void UEdenDeerCombatComponent::ApplyMeleeElementalEffects(AActor* Target, UPrimitiveComponent* TargetComp, const FVector& HitPos, const FVector& Dir, bool bIsSword)
{
	UWorld* World = GetWorld();
	if (!World || !Target || Mastery.ActiveElement == EEdenWeaponElement::None)
	{
		return;
	}

	auto GetOrAddStatus = [](AActor* A) -> UEnzzoMagicStatusComponent*
	{
		UEnzzoMagicStatusComponent* S = A->FindComponentByClass<UEnzzoMagicStatusComponent>();
		if (!S)
		{
			S = NewObject<UEnzzoMagicStatusComponent>(A);
			A->AddInstanceComponent(S);
			S->RegisterComponent();
		}
		return S;
	};

	AController* Ctrl = Cast<APawn>(GetOwner()) ? Cast<APawn>(GetOwner())->GetController() : nullptr;

	switch (Mastery.ActiveElement)
	{
	case EEdenWeaponElement::Fire:
		if (FireVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FireVfx, HitPos, FRotator::ZeroRotator, FVector(bIsSword ? 0.75f : 0.45f)); }
		if (Target->IsA(APawn::StaticClass()))
		{
			if (UEnzzoMagicStatusComponent* S = GetOrAddStatus(Target))
			{
				S->ApplyBurn(Ctrl, bIsSword ? 5.0f : 3.0f, 3, 0.9f);
			}
		}
		break;

	case EEdenWeaponElement::Ice:
		if (FrostVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FrostVfx, HitPos, FRotator::ZeroRotator, FVector(bIsSword ? 0.8f : 0.5f)); }
		if (UEnzzoMagicStatusComponent* S = GetOrAddStatus(Target))
		{
			// Dagger builds progressive freeze on consecutive hits (0.35); Sword freezes faster (0.6)
			S->ApplyFrostChill(bIsSword ? 0.6f : 0.35f, 0.55f, bIsSword ? 2.5f : 1.8f, TargetComp);
		}
		break;

	case EEdenWeaponElement::Lightning:
		if (GatherVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GatherVfx, HitPos, FRotator::ZeroRotator, FVector(0.65f)); }
		if (Target->IsA(APawn::StaticClass()))
		{
			UGameplayStatics::ApplyDamage(Target, bIsSword ? 14.0f : 9.0f, Ctrl, GetOwner(), nullptr);
		}
		break;

	case EEdenWeaponElement::Light:
		if (GatherVfx) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, GatherVfx, HitPos, FRotator::ZeroRotator, FVector(0.7f)); }
		if (Target->IsA(APawn::StaticClass()))
		{
			if (UEnzzoMagicStatusComponent* S = GetOrAddStatus(Target))
			{
				S->ApplySlow(0.35f, bIsSword ? 1.8f : 1.1f);
			}
		}
		break;

	case EEdenWeaponElement::Earth:
		if (ACharacter* Enemy = Cast<ACharacter>(Target))
		{
			Enemy->LaunchCharacter(Dir * (bIsSword ? 750.0f : 420.0f) + FVector(0.f, 0.f, bIsSword ? 220.f : 100.f), true, false);
		}
		break;

	default:
		break;
	}
}

bool UEdenDeerCombatComponent::CastSlashAbility(EEdenSlashAbility Ability)
{
	UWorld* World = GetWorld();
	AEdenPlayerCharacter* Deer = Cast<AEdenPlayerCharacter>(GetOwner());
	if (!World || !Deer || Deer->bCanUseMagic)
	{
		return false;
	}
	if (!Mastery.IsSlashUnlocked(Ability))
	{
		return false;
	}

	const int32 Slot = static_cast<int32>(Ability);
	const double Now = World->GetTimeSeconds();
	if (Slot < 1 || Slot > 3 || Now < SlashCooldownEnds[Slot])
	{
		return false;
	}

	const float Cost = FEdenDeerCombatRules::SlashStaminaCost(Ability);
	if (Deer->CurrentStamina < Cost)
	{
		return false;
	}
	Deer->CurrentStamina -= Cost;
	SlashCooldownEnds[Slot] = Now + static_cast<double>(FEdenDeerCombatRules::SlashCooldown(Ability));

	const FVector Dir = GetAimDirection();
	const FVector SpawnLoc = Deer->GetActorLocation() + Dir * 90.0f + FVector(0.f, 0.f, 45.f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Deer;
	SpawnParams.Instigator = Deer;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (AEdenSlashActor* Slash = World->SpawnActor<AEdenSlashActor>(AEdenSlashActor::StaticClass(), SpawnLoc, Dir.Rotation(), SpawnParams))
	{
		Slash->ConfigureSlash(Ability, Dir, Deer->GetController());
		UAnimSequenceBase* SlashAnim = (Ability == EEdenSlashAbility::ArcSlash) ? Slash1HAnim.Get()
			: (Ability == EEdenSlashAbility::SpatialCleave ? Slash2HAnim1.Get() : Slash2HAnim2.Get());
		PlayDeerCombatAnim(SlashAnim, 1.15f);
		AddSlashXP(15);
		return true;
	}
	return false;
}

void UEdenDeerCombatComponent::AddClassXP(EEdenDeerClass ForClass, int32 Amount)
{
	const int32 Gain = FMath::Max(0, Amount);
	auto Advance = [Gain](int32& Xp, int32& Lv)
	{
		Xp += Gain;
		while (Xp >= Lv * 100)
		{
			Xp -= Lv * 100;
			++Lv;
		}
	};

	switch (ForClass)
	{
	case EEdenDeerClass::Archer: Advance(Mastery.ArcherXP, Mastery.ArcherLevel); break;
	case EEdenDeerClass::Dagger: Advance(Mastery.DaggerXP, Mastery.DaggerLevel); break;
	case EEdenDeerClass::Sword:  Advance(Mastery.SwordXP,  Mastery.SwordLevel);  break;
	}
}

void UEdenDeerCombatComponent::AddSlashXP(int32 Amount)
{
	FEdenDeerCombatRules::AddSlashXP(Mastery, Amount);
}

void UEdenDeerCombatComponent::UnlockAllSlashAbilities()
{
	Mastery.SlashMasteryLevel = 3;
	Mastery.SlashXP = FMath::Max(Mastery.SlashXP, 250);
}
