// Automated 3-Loop Gameplay Verification for Dynamic Zig-Zag Blitz & Camera Aim Sensitivity.
#include "Misc/AutomationTest.h"
#include "Characters/EdenPlayerCharacter.h"
#include "Bosses/EdenBossCharacter.h"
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

	// 3) Run 3 LIVE Gameplay Loops in a temporary game world with nearby distraction TargetPoints!
	//    Close (280cm -> 2 steps), Medium (1150cm -> 5 steps), Far (2900cm -> 9 steps)
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("EdenBlitzLoopWorld"));
	if (!TestNotNull(TEXT("Created test world"), TestWorld))
	{
		return false;
	}

	const float LoopDistances[3] = { 280.0f, 1150.0f, 2900.0f };
	const int32 ExpectedSteps[3] = { 2, 5, 9 };

	for (int32 LoopIdx = 0; LoopIdx < 3; ++LoopIdx)
	{
		const float EnemyDist = LoopDistances[LoopIdx];
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AEdenPlayerCharacter* Player = TestWorld->SpawnActor<AEdenPlayerCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
		// Spawn a nearby TargetPoint right in front of the player to verify it NEVER hijacks enemy lock-on!
		ATargetPoint* Distraction = TestWorld->SpawnActor<ATargetPoint>(FVector(150.f, 20.f, 100.f), FRotator::ZeroRotator, Params);
		AEdenBossCharacter* Enemy = TestWorld->SpawnActor<AEdenBossCharacter>(FVector(EnemyDist, 0.f, 100.f), FRotator(0.f, 180.f, 0.f), Params);
		if (!TestNotNull(TEXT("Spawned Player"), Player) || !TestNotNull(TEXT("Spawned Enemy"), Enemy))
		{
			TestWorld->DestroyWorld(false);
			return false;
		}

		FVector FoundPos = FVector::ZeroVector;
		TWeakObjectPtr<AActor> FoundActor;
		float FoundDist = 0.0f;
		Player->FindZigZagBlitzTarget(FoundPos, FoundActor, FoundDist);

		TestTrue(FString::Printf(TEXT("Loop %d ignored TargetPoint & locked onto real enemy"), LoopIdx + 1), FoundActor.Get() == Enemy);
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

#endif
