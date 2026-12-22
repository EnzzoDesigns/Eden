#include "Characters/EdenTargetingComponent.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Bosses/EdenBossCharacter.h"
#include "Environment/EdenDestructibleComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"

UEdenTargetingComponent::UEdenTargetingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UEdenTargetingComponent::IsActorDead(const AActor* Candidate)
{
	if (!Candidate || Candidate->IsActorBeingDestroyed()) { return true; }
	if (const AEdenBossCharacter* Boss = Cast<AEdenBossCharacter>(Candidate))
	{
		return Boss->CurrentHealth <= 0.0f;
	}
	for (const TCHAR* DeadPropName : { TEXT("IsDead"), TEXT("bIsDead") })
	{
		if (const FBoolProperty* BoolProp = CastField<FBoolProperty>(Candidate->GetClass()->FindPropertyByName(DeadPropName)))
		{
			if (BoolProp->GetPropertyValue_InContainer(Candidate))
			{
				return true;
			}
		}
	}
	for (const TCHAR* HpPropName : { TEXT("CurrentHealth"), TEXT("Health") })
	{
		if (const FProperty* Prop = Candidate->GetClass()->FindPropertyByName(HpPropName))
		{
			if (const FDoubleProperty* Dbl = CastField<FDoubleProperty>(Prop))
			{
				if (Dbl->GetPropertyValue_InContainer(Candidate) <= 0.0) { return true; }
			}
			else if (const FFloatProperty* Flt = CastField<FFloatProperty>(Prop))
			{
				if (Flt->GetPropertyValue_InContainer(Candidate) <= 0.0f) { return true; }
			}
		}
	}
	return false;
}

EEdenTargetCategory UEdenTargetingComponent::ClassifyActorCategory(const AActor* Candidate, const AActor* OwnerActor)
{
	if (!Candidate || Candidate == OwnerActor || Candidate->IsActorBeingDestroyed()) { return EEdenTargetCategory::None; }
	if (Candidate->IsHidden() || Candidate->GetOwner() == OwnerActor || Candidate->IsAttachedTo(OwnerActor)) { return EEdenTargetCategory::None; }

	const FString Cls = Candidate->GetClass()->GetName();
	if (Cls.Contains(TEXT("Camera")) || Cls.Contains(TEXT("Controller")) || Cls.Contains(TEXT("HUD")) ||
		Cls.Contains(TEXT("TargetPoint")) || Cls.Contains(TEXT("Weapon")) || Cls.Contains(TEXT("Arrow")) ||
		Cls.Contains(TEXT("Vfx")) || Cls.Contains(TEXT("Lightning")) || Cls.Contains(TEXT("Decal")) ||
		Cls.Contains(TEXT("Volume")) || Cls.Contains(TEXT("Brush")))
	{
		return EEdenTargetCategory::None;
	}

	// Friendly player-party heroes
	if (Candidate->IsA(AEdenPlayerCharacter::StaticClass()))
	{
		return EEdenTargetCategory::FriendlyCharacter;
	}

	// Friendly NPCs
	if (Cls.Contains(TEXT("NPC")))
	{
		return EEdenTargetCategory::NPC;
	}

	// Hostile Enemies & Bosses (must be alive!)
	if (Candidate->IsA(AEdenBossCharacter::StaticClass()) ||
		Cls.Contains(TEXT("Enemy")) || Cls.Contains(TEXT("Boss")) ||
		Cls.Contains(TEXT("Monster")) || Cls.Contains(TEXT("Mob")) ||
		Candidate->IsA(ACharacter::StaticClass()) || Candidate->IsA(APawn::StaticClass()))
	{
		return IsActorDead(Candidate) ? EEdenTargetCategory::None : EEdenTargetCategory::HostileEnemy;
	}

	// Destructible objects / Magic Lab props
	if (Candidate->FindComponentByClass<UEdenDestructibleComponent>() != nullptr || Cls.Contains(TEXT("EnzzoMagicProp")))
	{
		return EEdenTargetCategory::DestructibleObject;
	}

	// Landscape / terrain counts as WorldLocation rather than an object
	if (Cls.Contains(TEXT("Landscape")) || Cls.Contains(TEXT("Terrain")))
	{
		return EEdenTargetCategory::WorldLocation;
	}

	// Environmental geometry (trees, rocks, buildings, static meshes)
	if (Candidate->FindComponentByClass<UStaticMeshComponent>() != nullptr)
	{
		return EEdenTargetCategory::EnvironmentObject;
	}

	return EEdenTargetCategory::WorldLocation;
}

bool UEdenTargetingComponent::CheckLineOfSight(const FVector& From, const FVector& To, const AActor* TargetActor) const
{
	if (!bRequireLineOfSight) { return true; }
	UWorld* W = GetWorld();
	const AActor* Owner = GetOwner();
	if (!W || !Owner) { return true; }

	FCollisionQueryParams Params(SCENE_QUERY_STAT(EdenUniversalLOS), false, Owner);
	FHitResult Hit;
	if (!W->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		return true;
	}
	AActor* HitAct = Hit.GetActor();
	if (!HitAct || HitAct == TargetActor)
	{
		return true;
	}
	// Allow tiny grazes right next to the target's capsule
	return FVector::Dist(Hit.ImpactPoint, To) < 90.0f;
}

FVector UEdenTargetingComponent::ComputeSafeDestination(const FVector& RawPoint, const FVector& SurfaceNormal, float StandOffCm, const AActor* IgnoreActor) const
{
	const AActor* Owner = GetOwner();
	UWorld* W = GetWorld();
	const FVector MyLoc = Owner ? Owner->GetActorLocation() : RawPoint;

	FVector Dest = RawPoint;
	if (StandOffCm > 1.0f)
	{
		// Push safely back along horizontal normal (or back toward player) so we never embed inside trees/rocks/buildings/enemies
		FVector PushDir = SurfaceNormal;
		PushDir.Z = 0.0f;
		if (!PushDir.Normalize())
		{
			PushDir = MyLoc - RawPoint;
			PushDir.Z = 0.0f;
			if (!PushDir.Normalize()) { PushDir = Owner ? -Owner->GetActorForwardVector().GetSafeNormal2D() : -FVector::ForwardVector; }
		}
		Dest = RawPoint + PushDir * StandOffCm;
	}

	// Ground-snap destination onto walkable surface beneath it
	if (W && Owner)
	{
		FCollisionQueryParams GndParams(SCENE_QUERY_STAT(EdenSafeDestGround), false, Owner);
		if (IgnoreActor) { GndParams.AddIgnoredActor(IgnoreActor); }
		FHitResult GndHit;
		const float CapHalf = Cast<ACharacter>(Owner) && Cast<ACharacter>(Owner)->GetCapsuleComponent()
			? Cast<ACharacter>(Owner)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
		if (W->LineTraceSingleByChannel(GndHit, FVector(Dest.X, Dest.Y, Dest.Z + 320.f), FVector(Dest.X, Dest.Y, Dest.Z - 600.f), ECC_Visibility, GndParams))
		{
			Dest.Z = GndHit.ImpactPoint.Z + CapHalf + 4.0f;
		}
		else
		{
			Dest.Z = MyLoc.Z;
		}
	}
	return Dest;
}

FEdenTargetInfo UEdenTargetingComponent::UpdateTargeting(const FVector& AimOrigin, const FVector& AimDir)
{
	DetectedTargets.Reset();
	SelectedTarget = FEdenTargetInfo();

	UWorld* W = GetWorld();
	const AActor* Owner = GetOwner();
	if (!W || !Owner)
	{
		return SelectedTarget;
	}

	const FVector MyLoc = Owner->GetActorLocation();
	const FVector SafeAimDir = AimDir.IsNearlyZero() ? Owner->GetActorForwardVector() : AimDir.GetSafeNormal();
	FVector AimDirFlat = SafeAimDir;
	AimDirFlat.Z = 0.0f;
	if (!AimDirFlat.Normalize()) { AimDirFlat = Owner->GetActorForwardVector().GetSafeNormal2D(); }

	const float DirectCos = FMath::Cos(FMath::DegreesToRadians(DirectCrosshairHalfAngleDeg));
	const float ConeCos   = FMath::Cos(FMath::DegreesToRadians(AimAssistConeHalfAngleDeg));

	FEdenTargetInfo BestDirectEnemy;
	float BestDirectDot = DirectCos;
	FEdenTargetInfo BestConeEnemy;
	float BestConeScore = -1e9f;

	// Stage 1: Scan all eligible hostile enemies within detection range & cone (with LOS verification)
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		const EEdenTargetCategory Cat = ClassifyActorCategory(A, Owner);
		if (Cat != EEdenTargetCategory::HostileEnemy) { continue; }

		const FVector TLoc = A->GetActorLocation();
		const float Dist2D = FVector::Dist2D(MyLoc, TLoc);
		if (Dist2D < 50.0f || Dist2D > MaxEnemyRangeCm) { continue; }

		FVector FromPlayer2D = TLoc - MyLoc;
		FromPlayer2D.Z = 0.0f;
		const float PlayerDot = FromPlayer2D.IsNearlyZero() ? 1.0f : FVector::DotProduct(FromPlayer2D.GetSafeNormal(), AimDirFlat);
		if (PlayerDot < 0.25f) { continue; }

		const FVector TargetCenter = TLoc + FVector(0.f, 0.f, 55.f);
		const float CamDot = FVector::DotProduct((TargetCenter - AimOrigin).GetSafeNormal(), SafeAimDir);
		const float BestDot = FMath::Max(CamDot, PlayerDot);
		if (BestDot < ConeCos) { continue; }

		const bool bHasLOS = CheckLineOfSight(AimOrigin, TargetCenter, A);
		if (bRequireLineOfSight && !bHasLOS) { continue; }

		FEdenTargetInfo Info;
		Info.Category = EEdenTargetCategory::HostileEnemy;
		Info.State = EEdenTargetingState::Detected;
		Info.Actor = A;
		Info.TargetLocation = TLoc;
		const FVector ToPlayerDir = (MyLoc - TLoc).GetSafeNormal2D();
		Info.SurfaceNormal = ToPlayerDir.IsNearlyZero() ? -AimDirFlat : ToPlayerDir;
		Info.SafeDestination = ComputeSafeDestination(TLoc, Info.SurfaceNormal, FMath::Min(CombatStandOffCm, Dist2D), A);
		Info.DistanceCm = Dist2D;
		Info.DisplayName = A->GetClass()->GetName();
		Info.bHasLineOfSight = bHasLOS;
		DetectedTargets.Add(Info);

		if (CamDot >= BestDirectDot)
		{
			BestDirectDot = CamDot;
			BestDirectEnemy = Info;
		}
		const float Score = CamDot * 2000.0f + PlayerDot * 600.0f - Dist2D * 0.025f;
		if (Score > BestConeScore)
		{
			BestConeScore = Score;
			BestConeEnemy = Info;
		}
	}

	// Priority 1: Hostile enemy directly under reticle; Priority 2: Hostile enemy in aim-assist cone
	if (BestDirectEnemy.IsValid())
	{
		SelectedTarget = BestDirectEnemy;
		SelectedTarget.State = EEdenTargetingState::Selected;
		return SelectedTarget;
	}
	if (BestConeEnemy.IsValid())
	{
		SelectedTarget = BestConeEnemy;
		SelectedTarget.State = EEdenTargetingState::Selected;
		return SelectedTarget;
	}

	// Stage 2 (Free Targeting — No hostile enemy selected):
	// Trace camera reticle against actual world geometry (trees, rocks, buildings, NPCs, destructibles, terrain)
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(EdenFreeTargetTrace), false, Owner);
	FHitResult Hit;
	const FVector TraceEnd = AimOrigin + SafeAimDir * (FreeBlitzMaxRangeCm + 450.0f);
	if (W->LineTraceSingleByChannel(Hit, AimOrigin, TraceEnd, ECC_Visibility, TraceParams))
	{
		AActor* HitActor = Hit.GetActor();
		const EEdenTargetCategory Cat = HitActor ? ClassifyActorCategory(HitActor, Owner) : EEdenTargetCategory::WorldLocation;

		// Clamp destination horizontally to FreeBlitzMaxRangeCm from the player
		FVector RawPt = Hit.ImpactPoint;
		FVector Delta2D = RawPt - MyLoc;
		Delta2D.Z = 0.0f;
		float Dist2D = Delta2D.Size();
		if (Dist2D > FreeBlitzMaxRangeCm)
		{
			RawPt = MyLoc + (Delta2D / Dist2D) * FreeBlitzMaxRangeCm;
			Dist2D = FreeBlitzMaxRangeCm;
		}

		const bool bIsVerticalObstacle = (FMath::Abs(Hit.ImpactNormal.Z) < 0.55f) ||
			(Cat == EEdenTargetCategory::EnvironmentObject) ||
			(Cat == EEdenTargetCategory::DestructibleObject) ||
			(Cat == EEdenTargetCategory::NPC) ||
			(Cat == EEdenTargetCategory::FriendlyCharacter);

		FEdenTargetInfo Info;
		Info.Category = (Cat == EEdenTargetCategory::None) ? EEdenTargetCategory::WorldLocation : Cat;
		Info.State = EEdenTargetingState::Selected;
		Info.Actor = (Info.Category != EEdenTargetCategory::WorldLocation) ? HitActor : nullptr;
		Info.TargetLocation = RawPt;
		Info.SurfaceNormal = Hit.ImpactNormal;
		Info.SafeDestination = ComputeSafeDestination(RawPt, Hit.ImpactNormal, bIsVerticalObstacle ? EnvironmentStandOffCm : 0.0f, HitActor);
		Info.DistanceCm = FVector::Dist2D(MyLoc, Info.SafeDestination);
		Info.bHasLineOfSight = true;

		if (Info.Category == EEdenTargetCategory::WorldLocation)
		{
			Info.DisplayName = TEXT("Terrain");
		}
		else if (HitActor)
		{
			Info.DisplayName = HitActor->GetName();
		}

		SelectedTarget = Info;
		DetectedTargets.Add(Info);
		return SelectedTarget;
	}

	// Stage 3: Open-world horizon (aiming at open sky/air) -> project to ground at FreeBlitzMaxRangeCm along camera forward
	const FVector HorizonRaw = MyLoc + AimDirFlat * FreeBlitzMaxRangeCm;
	FEdenTargetInfo OpenInfo;
	OpenInfo.Category = EEdenTargetCategory::WorldLocation;
	OpenInfo.State = EEdenTargetingState::Selected;
	OpenInfo.TargetLocation = HorizonRaw;
	OpenInfo.SurfaceNormal = FVector::UpVector;
	OpenInfo.SafeDestination = ComputeSafeDestination(HorizonRaw, FVector::UpVector, 0.0f, nullptr);
	OpenInfo.DistanceCm = FVector::Dist2D(MyLoc, OpenInfo.SafeDestination);
	OpenInfo.DisplayName = TEXT("Open Ground");
	OpenInfo.bHasLineOfSight = true;

	SelectedTarget = OpenInfo;
	return SelectedTarget;
}

bool UEdenTargetingComponent::LockSelectedTarget()
{
	if (!SelectedTarget.IsValid())
	{
		return false;
	}
	LockedTarget = SelectedTarget;
	LockedTarget.State = EEdenTargetingState::Locked;
	return true;
}

bool UEdenTargetingComponent::RefreshLockedTarget()
{
	if (!HasLockedTarget())
	{
		return false;
	}
	const AActor* Owner = GetOwner();
	if (!Owner) { return false; }
	const FVector MyLoc = Owner->GetActorLocation();

	if (LockedTarget.Category == EEdenTargetCategory::HostileEnemy)
	{
		AActor* Act = LockedTarget.Actor.Get();
		if (!Act || Act->IsActorBeingDestroyed() || Act->IsHidden() || IsActorDead(Act))
		{
			// Hostile target was lost or died during activation — keep last safe destination but signal target lost
			LockedTarget.Actor.Reset();
			return false;
		}
		const FVector TLoc = Act->GetActorLocation();
		const float Dist2D = FVector::Dist2D(MyLoc, TLoc);
		const FVector ToPlayer = (MyLoc - TLoc).GetSafeNormal2D();
		LockedTarget.TargetLocation = TLoc;
		LockedTarget.SurfaceNormal = ToPlayer.IsNearlyZero() ? -Owner->GetActorForwardVector().GetSafeNormal2D() : ToPlayer;
		LockedTarget.SafeDestination = ComputeSafeDestination(TLoc, LockedTarget.SurfaceNormal, FMath::Min(CombatStandOffCm, Dist2D), Act);
		LockedTarget.DistanceCm = Dist2D;
		return true;
	}

	// Non-hostile / WorldLocation lock: distance updates as player moves toward SafeDestination
	LockedTarget.DistanceCm = FVector::Dist2D(MyLoc, LockedTarget.SafeDestination);
	return true;
}

void UEdenTargetingComponent::UnlockTarget()
{
	LockedTarget = FEdenTargetInfo();
}
