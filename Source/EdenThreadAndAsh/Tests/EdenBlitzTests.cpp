// Automated Regression Tests for:
// 1. Dynamic Hold-B Zig-Zag Blitz (3-loop Close/Medium/Far against real BP_EdenEnemy & AEdenBossCharacter)
// 2. Singularity Gravitational Resistance, Visible Struggle, 5-Attribute Upgrades & Movable Black Hole
#include "Misc/AutomationTest.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Characters/EdenTargetingComponent.h"
#include "Bosses/EdenBossCharacter.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoGravityField.h"
#include "Magic/EnzzoMagicStatusComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

#if WITH_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FEdenBlitzGameplayLoops3xTest,
	"Eden.Magic.BlitzGameplayLoops3x",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEdenBlitzGameplayLoops3xTest::RunTest(const FString& Parameters)
{
	// 1) Verify dynamic distance -> step count scaling monotonically increases from 2 to 10
	TestEqual(TEXT("Close 280cm -> 2 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(280.0f), 2);
	TestEqual(TEXT("Short 500cm -> 3 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(500.0f), 3);
	TestEqual(TEXT("Mid-short 800cm -> 4 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(800.0f), 4);
	TestEqual(TEXT("Medium 1150cm -> 5 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(1150.0f), 5);
	TestEqual(TEXT("Mid-far 1500cm -> 6 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(1500.0f), 6);
	TestEqual(TEXT("Far 1950cm -> 7 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(1950.0f), 7);
	TestEqual(TEXT("Very far 2400cm -> 8 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(2400.0f), 8);
	TestEqual(TEXT("Ultra far 2900cm -> 9 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(2900.0f), 9);
	TestEqual(TEXT("Max range 3500cm -> 10 steps"), AEdenPlayerCharacter::ComputeBlitzStepCount(3500.0f), 10);

	// 2) Verify damped look sensitivity defaults (normal & precision aim)
	const AEdenPlayerCharacter* CDO = GetDefault<AEdenPlayerCharacter>();
	TestTrue(TEXT("BaseLookYawScale damped <= 0.55"), CDO && CDO->BaseLookYawScale <= 0.55f);
	TestTrue(TEXT("AimLookYawScale precision <= 0.30"), CDO && CDO->AimLookYawScale <= 0.30f);
	TestTrue(TEXT("AimLookPitchScale precision <= 0.25"), CDO && CDO->AimLookPitchScale <= 0.25f);

	// 3) Run 3 LIVE Gameplay Loops against REAL BP_EdenEnemy (fallback AEdenBossCharacter if BP unavailable)
	//    with nearby TargetPoint distractions to verify zero false locks!
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("EdenBlitzLoopWorld"));
	if (!TestNotNull(TEXT("Created test world"), TestWorld))
	{
		return false;
	}

	UClass* RealEnemyClass = LoadClass<AActor>(nullptr, TEXT("/Game/Characters/Enemies/BP_EdenEnemy.BP_EdenEnemy_C"));
	if (!RealEnemyClass)
	{
		RealEnemyClass = AEdenBossCharacter::StaticClass();
	}

	const float LoopDistances[3] = { 280.0f, 1150.0f, 2900.0f };
	const int32 ExpectedSteps[3] = { 2, 5, 9 };

	for (int32 LoopIdx = 0; LoopIdx < 3; ++LoopIdx)
	{
		const float EnemyDist = LoopDistances[LoopIdx];
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AEdenPlayerCharacter* Player = TestWorld->SpawnActor<AEdenPlayerCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
		ATargetPoint* Distraction = TestWorld->SpawnActor<ATargetPoint>(FVector(150.f, 20.f, 100.f), FRotator::ZeroRotator, Params);
		AActor* Enemy = TestWorld->SpawnActor<AActor>(RealEnemyClass, FVector(EnemyDist, 0.f, 100.f), FRotator(0.f, 180.f, 0.f), Params);
		if (!TestNotNull(TEXT("Spawned Player"), Player) || !TestNotNull(TEXT("Spawned Real Enemy"), Enemy))
		{
			TestWorld->DestroyWorld(false);
			return false;
		}

		FVector FoundPos = FVector::ZeroVector;
		TWeakObjectPtr<AActor> FoundActor;
		float FoundDist = 0.0f;
		Player->FindZigZagBlitzTarget(FoundPos, FoundActor, FoundDist);

		TestTrue(FString::Printf(TEXT("Loop %d ignored TargetPoint & locked onto real enemy (%s)"), LoopIdx + 1, *Enemy->GetClass()->GetName()),
			FoundActor.Get() == Enemy);
		TestTrue(FString::Printf(TEXT("Loop %d measured accurate distance (%.0f vs %.0f)"), LoopIdx + 1, FoundDist, EnemyDist),
			FMath::Abs(FoundDist - EnemyDist) < 10.0f);
		TestEqual(FString::Printf(TEXT("Loop %d dynamic step count"), LoopIdx + 1),
			AEdenPlayerCharacter::ComputeBlitzStepCount(FoundDist), ExpectedSteps[LoopIdx]);

		if (Distraction) { Distraction->Destroy(); }
		Player->Destroy();
		Enemy->Destroy();
	}

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FEdenSingularityEvolutionTest,
	"Eden.Magic.SingularityResistanceAndUpgrades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEdenSingularityEvolutionTest::RunTest(const FString& Parameters)
{
	// 1) Verify all 6 resistance tiers strictly increase & none are immune
	const float RVeryLow  = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::VeryLow).ComputeTotalResistance();
	const float RLow      = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::Low).ComputeTotalResistance();
	const float RMed      = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::Medium).ComputeTotalResistance();
	const float RHigh     = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::High).ComputeTotalResistance();
	const float RVeryHigh = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::VeryHigh).ComputeTotalResistance();
	const float RBoss     = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::ExtremelyHigh).ComputeTotalResistance();

	TestTrue(TEXT("Resistance tiers strictly ascend"),
		RVeryLow < RLow && RLow < RMed && RMed < RHigh && RHigh < RVeryHigh && RVeryHigh < RBoss);

	// 2) Verify all 5 upgrade attributes scale monotonically from Level 1 to Level 5
	FEdenSingularityUpgradeState Lv1, Lv3, Lv5;
	Lv1.SetAllLevels(1);
	Lv3.SetAllLevels(3);
	Lv5.SetAllLevels(5);

	const FEdenSingularityMetrics M1 = FEnzzoMagicRules::ComputeSingularityMetrics(Lv1);
	const FEdenSingularityMetrics M3 = FEnzzoMagicRules::ComputeSingularityMetrics(Lv3);
	const FEdenSingularityMetrics M5 = FEnzzoMagicRules::ComputeSingularityMetrics(Lv5);

	TestTrue(TEXT("Expanded base radius >= 1200cm"), M1.RadiusCm >= 1200.0f);
	TestTrue(TEXT("Radius scales Lv1 < Lv3 < Lv5"), M1.RadiusCm < M3.RadiusCm && M3.RadiusCm < M5.RadiusCm);
	TestTrue(TEXT("PullPower scales Lv1 < Lv3 < Lv5"), M1.PullPower < M3.PullPower && M3.PullPower < M5.PullPower);
	TestTrue(TEXT("ConsumptionSpeed scales Lv1 < Lv3 < Lv5"), M1.ConsumptionSpeedMult < M3.ConsumptionSpeedMult && M3.ConsumptionSpeedMult < M5.ConsumptionSpeedMult);
	TestTrue(TEXT("Duration scales Lv1 < Lv3 < Lv5"), M1.DurationSec < M3.DurationSec && M3.DurationSec < M5.DurationSec);
	TestTrue(TEXT("EventHorizonPower scales Lv1 < Lv3 < Lv5"), M1.EventHorizonPower < M3.EventHorizonPower && M3.EventHorizonPower < M5.EventHorizonPower);

	// 3) Verify Boss progression example:
	//    Lv1 -> Resisting & cannot be consumed; Lv3 -> Bracing/LosingGround; Lv5 -> Overwhelmed & CAN be consumed!
	const FEdenGravityResistanceProfile BossProf = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::ExtremelyHigh);
	const FEdenGravityResistanceProfile WeakProf = FEdenGravityResistanceProfile::MakeForTier(EEdenGravityResistanceTier::Low);

	const FEdenGravityPullOutcome BossLv1 = FEnzzoMagicRules::EvaluateGravitationalPull(M1, BossProf, 0.9f, 0.0f);
	const FEdenGravityPullOutcome BossLv3 = FEnzzoMagicRules::EvaluateGravitationalPull(M3, BossProf, 0.9f, 1.5f);
	const FEdenGravityPullOutcome BossLv5 = FEnzzoMagicRules::EvaluateGravitationalPull(M5, BossProf, 0.95f, 3.0f);
	const FEdenGravityPullOutcome WeakLv1 = FEnzzoMagicRules::EvaluateGravitationalPull(M1, WeakProf, 0.9f, 0.0f);

	TestEqual(TEXT("Boss at Lv1 is Resisting (can still advance)"), (int32)BossLv1.StruggleState, (int32)EEdenGravityStruggleState::Resisting);
	TestFalse(TEXT("Boss at Lv1 cannot be consumed immediately"), BossLv1.bCanConsumeAtHorizon);
	TestTrue(TEXT("Boss at Lv3 struggles harder than Lv1"), BossLv3.StruggleIntensity > BossLv1.StruggleIntensity && BossLv3.MovementSpeedScale < BossLv1.MovementSpeedScale);
	TestEqual(TEXT("Boss at Lv5 is Overwhelmed"), (int32)BossLv5.StruggleState, (int32)EEdenGravityStruggleState::Overwhelmed);
	TestTrue(TEXT("Boss at Lv5 CAN be consumed at event horizon"), BossLv5.bCanConsumeAtHorizon);

	TestEqual(TEXT("Weak enemy at Lv1 is immediately Overwhelmed"), (int32)WeakLv1.StruggleState, (int32)EEdenGravityStruggleState::Overwhelmed);
	TestTrue(TEXT("Weak enemy at Lv1 can be consumed"), WeakLv1.bCanConsumeAtHorizon);

	// 4) Verify movable Singularity smooth repositioning in a test world
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("EdenSingularityTestWorld"));
	if (TestNotNull(TEXT("Created Singularity test world"), TestWorld))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AEnzzoGravityField* Field = TestWorld->SpawnActor<AEnzzoGravityField>(FVector(0.f, 0.f, 200.f), FRotator::ZeroRotator, Params);
		if (TestNotNull(TEXT("Spawned AEnzzoGravityField"), Field))
		{
			Field->ConfigureSingularityWithMetrics(M3, nullptr);
			Field->SetDesiredLocation(FVector(600.f, 0.f, 200.f));
			Field->Tick(0.25f);
			TestTrue(TEXT("Movable Singularity smoothly moved toward aimed location"), Field->GetActorLocation().X > 100.0f);
			Field->Destroy();
		}
		TestWorld->DestroyWorld(false);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FEdenUniversalTargetingDualBlitzTest,
	"Eden.Magic.UniversalTargetingAndDualBlitz",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEdenUniversalTargetingDualBlitzTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("EdenUniversalTargetingWorld"));
	if (!TestNotNull(TEXT("Created Universal Targeting world"), TestWorld))
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AEdenPlayerCharacter* Player = TestWorld->SpawnActor<AEdenPlayerCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Spawned Player"), Player) || !TestNotNull(TEXT("Has TargetingComponent"), Player->TargetingComponent.Get()))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	UEdenTargetingComponent* TC = Player->TargetingComponent;

	// 1) Free Blitz (No enemy present — open horizon): should select WorldLocation at FreeBlitzMaxRangeCm, NEVER fake an enemy!
	const FEdenTargetInfo FreeSel = TC->UpdateTargeting(FVector(0.f, 0.f, 170.f), FVector(1.f, 0.f, 0.f));
	TestEqual(TEXT("No enemy -> WorldLocation category"), (int32)FreeSel.Category, (int32)EEdenTargetCategory::WorldLocation);
	TestEqual(TEXT("No enemy -> Selected state"), (int32)FreeSel.State, (int32)EEdenTargetingState::Selected);
	TestFalse(TEXT("No enemy -> IsHostileEnemy is false"), FreeSel.IsHostileEnemy());
	TestTrue(TEXT("Free Blitz caps cleanly at FreeBlitzMaxRangeCm"), FMath::Abs(FreeSel.DistanceCm - TC->FreeBlitzMaxRangeCm) < 25.0f);
	TestTrue(TEXT("Free Blitz lock succeeds"), TC->LockSelectedTarget());
	TestEqual(TEXT("Free Blitz Locked state"), (int32)TC->GetLockedTarget().State, (int32)EEdenTargetingState::Locked);
	TC->UnlockTarget();

	// 2) Friendly hero classification (not hostile!)
	AEdenPlayerCharacter* AllyHero = TestWorld->SpawnActor<AEdenPlayerCharacter>(FVector(600.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	TestEqual(TEXT("Ally hero classified as FriendlyCharacter"),
		(int32)UEdenTargetingComponent::ClassifyActorCategory(AllyHero, Player),
		(int32)EEdenTargetCategory::FriendlyCharacter);
	if (AllyHero) { AllyHero->Destroy(); }

	// 3) Combat Blitz: Hostile Enemy Detected -> Selected -> Locked -> Moving Enemy Refresh -> Target Lost
	UClass* RealEnemyClass = LoadClass<AActor>(nullptr, TEXT("/Game/Characters/Enemies/BP_EdenEnemy.BP_EdenEnemy_C"));
	if (!RealEnemyClass) { RealEnemyClass = AEdenBossCharacter::StaticClass(); }
	AActor* Enemy = TestWorld->SpawnActor<AActor>(RealEnemyClass, FVector(1100.f, 0.f, 100.f), FRotator(0.f, 180.f, 0.f), Params);
	if (TestNotNull(TEXT("Spawned Real Hostile Enemy"), Enemy))
	{
		const FEdenTargetInfo CombatSel = TC->UpdateTargeting(FVector(0.f, 0.f, 170.f), FVector(1.f, 0.f, 0.f));
		TestTrue(TEXT("Detected list populated"), TC->GetDetectedTargets().Num() >= 1);
		TestTrue(TEXT("Selected hostile enemy"), CombatSel.IsHostileEnemy() && CombatSel.Actor.Get() == Enemy);
		TestEqual(TEXT("Selected state"), (int32)CombatSel.State, (int32)EEdenTargetingState::Selected);
		TestTrue(TEXT("SafeDestination stops ~95cm in front of enemy"), FMath::Abs(CombatSel.SafeDestination.X - (1100.f - TC->CombatStandOffCm)) < 25.0f);

		TestTrue(TEXT("Lock onto hostile enemy"), TC->LockSelectedTarget());
		TestEqual(TEXT("Locked state"), (int32)TC->GetLockedTarget().State, (int32)EEdenTargetingState::Locked);

		// Moving enemy refresh: move enemy 400 cm further away and confirm SafeDestination updates!
		Enemy->SetActorLocation(FVector(1500.f, 0.f, 100.f));
		TestTrue(TEXT("RefreshLockedTarget tracks moving enemy"), TC->RefreshLockedTarget());
		TestTrue(TEXT("Updated SafeDestination tracks moved enemy"), FMath::Abs(TC->GetLockedTarget().SafeDestination.X - (1500.f - TC->CombatStandOffCm)) < 25.0f);

		// Target lost mid-Blitz: hide/destroy enemy and verify RefreshLockedTarget gracefully reports false
		Enemy->SetActorHiddenInGame(true);
		TestFalse(TEXT("RefreshLockedTarget detects lost/hidden target gracefully"), TC->RefreshLockedTarget());

		Enemy->Destroy();
	}

	TC->UnlockTarget();
	Player->Destroy();
	TestWorld->DestroyWorld(false);
	return true;
}

#endif
