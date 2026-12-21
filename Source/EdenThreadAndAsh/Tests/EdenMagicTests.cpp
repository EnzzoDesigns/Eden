// Automation tests for Enzzo Magic Lab pure rules, rune combo recognizer, and cast FSM.
// Mirrors src/test/spellRules.test.ts and smallmagic/combo.js behaviour 1:1.
// Run headless:
//   UnrealEditor-Cmd <uproject> -ExecCmds="Automation RunTests Eden.Magic" -TestExit="Automation Test Queue Empty" -nullrhi -unattended -nosplash -nopause -stdout
#include "Misc/AutomationTest.h"
#include "Magic/EnzzoMagicRules.h"
#include "Magic/EnzzoRuneRecognizer.h"
#include "Magic/EnzzoMagicProp.h"
#include "Magic/EnzzoMagicPropSubsystem.h"
#include "Magic/EnzzoMagicComponent.h"
#include "Environment/EdenEnvironmentTypes.h"
#include "Environment/EdenDestructionManagerSubsystem.h"
#include "Weapons/EdenWeaponTypes.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenMagicSpellRulesTest, "Eden.Magic.SpellRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenMagicSpellRulesTest::RunTest(const FString& Parameters)
{
	// 1. Charge grows with hold time and caps at full
	TestEqual(TEXT("charge at 0s"), FEnzzoMagicRules::ChargeLevel(0.0f), 0.0f);
	TestEqual(TEXT("charge at half"), FEnzzoMagicRules::ChargeLevel(FEnzzoMagicLabConfig::BlastChargeTimeSec * 0.5f), 0.5f, 1e-4f);
	TestEqual(TEXT("charge caps at 1"), FEnzzoMagicRules::ChargeLevel(FEnzzoMagicLabConfig::BlastChargeTimeSec * 3.0f), 1.0f);

	// 2. Charged blast is larger, slower, and stronger than a firebolt
	const FEnzzoBlastParams Full = FEnzzoMagicRules::ComputeBlastParams(1.0f);
	const FEnzzoBlastParams Min = FEnzzoMagicRules::ComputeBlastParams(0.0f);
	const FEnzzoBlastParams Fire = FEnzzoMagicLabConfig::FireboltParams();

	TestEqual(TEXT("full blast speed"), Full.SpeedMps, FEnzzoMagicLabConfig::BlastMaxSpeedMps, 1e-4f);
	TestEqual(TEXT("full blast radius"), Full.RadiusM, FEnzzoMagicLabConfig::BlastMaxRadiusM, 1e-4f);
	TestEqual(TEXT("full blast impulse"), Full.Impulse, FEnzzoMagicLabConfig::BlastMaxImpulse, 1e-4f);
	TestEqual(TEXT("full blast damage"), Full.Damage, FEnzzoMagicLabConfig::BlastMaxDamage, 1e-4f);
	TestEqual(TEXT("full blast size"), Full.SizeM, FEnzzoMagicLabConfig::BlastMaxSizeM, 1e-4f);

	TestEqual(TEXT("min blast speed"), Min.SpeedMps, FEnzzoMagicLabConfig::BlastMinSpeedMps, 1e-4f);
	TestTrue(TEXT("full blast slower than firebolt"), Full.SpeedMps < Fire.SpeedMps);
	TestTrue(TEXT("full blast wider than firebolt"), Full.RadiusM > Fire.RadiusM);
	TestTrue(TEXT("full blast stronger impulse than firebolt"), Full.Impulse > Fire.Impulse);
	TestTrue(TEXT("min blast stronger impulse than firebolt"), Min.Impulse > Fire.Impulse);

	// 3. Explosions weaken with distance and stop at radius
	TestEqual(TEXT("falloff at center"), FEnzzoMagicRules::BlastFalloff(0.0f, 4.0f), 1.0f, 1e-4f);
	TestEqual(TEXT("falloff at half radius"), FEnzzoMagicRules::BlastFalloff(2.0f, 4.0f), 0.65f, 1e-4f);
	TestEqual(TEXT("falloff at radius"), FEnzzoMagicRules::BlastFalloff(4.0f, 4.0f), 0.0f, 1e-4f);
	TestEqual(TEXT("falloff outside radius"), FEnzzoMagicRules::BlastFalloff(9.0f, 4.0f), 0.0f, 1e-4f);

	// 4. A crate survives one firebolt and breaks on the second
	const FEnzzoDamageResult FirstCrate = FEnzzoMagicRules::ApplyPropDamage(FEnzzoMagicLabConfig::CrateHp, Fire.Damage);
	TestFalse(TEXT("crate survives first firebolt"), FirstCrate.bBroken);
	const FEnzzoDamageResult SecondCrate = FEnzzoMagicRules::ApplyPropDamage(FirstCrate.RemainingHp, Fire.Damage);
	TestTrue(TEXT("crate breaks on second firebolt"), SecondCrate.bBroken);

	// 5. A full charged blast breaks a pillar outright, a firebolt does not
	TestTrue(TEXT("full blast breaks pillar"), FEnzzoMagicRules::ApplyPropDamage(FEnzzoMagicLabConfig::PillarHp, Full.Damage).bBroken);
	TestFalse(TEXT("firebolt does not break pillar"), FEnzzoMagicRules::ApplyPropDamage(FEnzzoMagicLabConfig::PillarHp, Fire.Damage).bBroken);

	// 6. Cooldown fraction runs from 1 to 0
	TestEqual(TEXT("cooldown full"), FEnzzoMagicRules::CooldownFraction(1.4f, 1.4f), 1.0f, 1e-4f);
	TestEqual(TEXT("cooldown half"), FEnzzoMagicRules::CooldownFraction(0.7f, 1.4f), 0.5f, 1e-4f);
	TestEqual(TEXT("cooldown ready"), FEnzzoMagicRules::CooldownFraction(0.0f, 1.4f), 0.0f, 1e-4f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenMagicRuneRecognizerTest, "Eden.Magic.RuneRecognizer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenMagicRuneRecognizerTest::RunTest(const FString& Parameters)
{
	FEnzzoRuneRecognizer Rec;

	// sunder: Vael tap, Orun tap, Vael tap -> explosion
	Rec.Press(EEnzzoRuneKey::Vael, 0.0);
	TestNull(TEXT("step 1 incomplete"), Rec.Release(EEnzzoRuneKey::Vael, 0.1));
	Rec.Press(EEnzzoRuneKey::Orun, 0.3);
	TestNull(TEXT("step 2 incomplete"), Rec.Release(EEnzzoRuneKey::Orun, 0.4));
	Rec.Press(EEnzzoRuneKey::Vael, 0.6);
	const FEnzzoRuneCombo* Sunder = Rec.Release(EEnzzoRuneKey::Vael, 0.7);
	TestNotNull(TEXT("sunder recognized"), Sunder);
	if (Sunder)
	{
		TestEqual(TEXT("sunder id"), Sunder->Id, FName(TEXT("sunder")));
		TestEqual(TEXT("sunder spell"), Sunder->SpellId, FName(TEXT("explosion")));
	}

	// hourglass: Vael hold >= 0.6s, then Orun tap -> time
	Rec.Press(EEnzzoRuneKey::Vael, 2.0);
	TestNull(TEXT("hold step 1 incomplete"), Rec.Release(EEnzzoRuneKey::Vael, 2.65));
	Rec.Press(EEnzzoRuneKey::Orun, 2.9);
	const FEnzzoRuneCombo* Hourglass = Rec.Release(EEnzzoRuneKey::Orun, 3.0);
	TestNotNull(TEXT("hourglass recognized"), Hourglass);
	if (Hourglass)
	{
		TestEqual(TEXT("hourglass spell"), Hourglass->SpellId, FName(TEXT("time")));
	}

	// Gap timeout (> 1.2s) forgets partial sequence
	Rec.Press(EEnzzoRuneKey::Orun, 5.0);
	Rec.Release(EEnzzoRuneKey::Orun, 5.1);
	TestEqual(TEXT("1 partial sign"), Rec.GetProgress(5.5).Signs.Num(), 1);
	TestFalse(TEXT("not stale yet at 1.0s"), Rec.Tick(6.1));
	TestTrue(TEXT("stale after 1.2s"), Rec.Tick(6.4));
	TestEqual(TEXT("cleared after timeout"), Rec.GetProgress(6.4).Signs.Num(), 0);

	// Grimoire has 9 pages
	TestEqual(TEXT("9 grimoire pages"), FEnzzoRuneRecognizer::DefaultGrimoirePages().Num(), 9);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenMagicCastStateTest, "Eden.Magic.CastStateMachine", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenMagicCastStateTest::RunTest(const FString& Parameters)
{
	FEnzzoCastStateSnapshot S;
	TestEqual(TEXT("starts ready"), (int32)S.Name, (int32)EEnzzoLabCastState::Ready);

	// Gathering enters Charging
	S = FEnzzoRuneRecognizer::NextCastState(S, { 0.3f, false, 0.0f }, 0.05f);
	TestEqual(TEXT("enters charging"), (int32)S.Name, (int32)EEnzzoLabCastState::Charging);

	// Dropping gather without kick or flow enters Interrupted
	S = FEnzzoRuneRecognizer::NextCastState(S, { 0.0f, false, 0.0f }, 0.05f);
	TestEqual(TEXT("enters interrupted"), (int32)S.Name, (int32)EEnzzoLabCastState::Interrupted);

	// Stays interrupted for < 0.7s, then returns to Ready
	S = FEnzzoRuneRecognizer::NextCastState(S, { 0.0f, false, 0.0f }, 0.3f);
	TestEqual(TEXT("stays interrupted"), (int32)S.Name, (int32)EEnzzoLabCastState::Interrupted);
	S = FEnzzoRuneRecognizer::NextCastState(S, { 0.0f, false, 0.0f }, 0.5f);
	TestEqual(TEXT("returns to ready"), (int32)S.Name, (int32)EEnzzoLabCastState::Ready);

	// Flow enters Releasing and stays for ReleaseShownSec after ending
	S = FEnzzoRuneRecognizer::NextCastState(S, { 0.0f, true, 0.0f }, 0.05f);
	TestEqual(TEXT("flow enters releasing"), (int32)S.Name, (int32)EEnzzoLabCastState::Releasing);
	S = FEnzzoRuneRecognizer::NextCastState(S, { 0.0f, false, 0.0f }, 0.1f);
	TestEqual(TEXT("holds releasing briefly"), (int32)S.Name, (int32)EEnzzoLabCastState::Releasing);
	S = FEnzzoRuneRecognizer::NextCastState(S, { 0.0f, false, 0.0f }, 0.3f);
	TestEqual(TEXT("back to ready after release window"), (int32)S.Name, (int32)EEnzzoLabCastState::Ready);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenMagicPropDestructionTest, "Eden.Magic.PropDestructionRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenMagicPropDestructionTest::RunTest(const FString& Parameters)
{
	const FIntVector CrateGrid = AEnzzoMagicProp::FragmentGridForKind(EEnzzoMagicPropKind::Crate);
	const FIntVector PillarGrid = AEnzzoMagicProp::FragmentGridForKind(EEnzzoMagicPropKind::Pillar);
	TestEqual(TEXT("crate spawns 6 fragments (2x1x3)"), CrateGrid.X * CrateGrid.Y * CrateGrid.Z, 6);
	TestEqual(TEXT("pillar spawns 4 fragments (1x1x4)"), PillarGrid.X * PillarGrid.Y * PillarGrid.Z, 4);

	// FIFO cap enforces MAX_FRAGMENTS = 60, dropping oldest first
	TArray<int32> Queue;
	for (int32 i = 0; i < 75; ++i)
	{
		Queue.Add(i);
	}
	const int32 Dropped = UEnzzoMagicPropSubsystem::TrimFragmentQueue(Queue, FEnzzoMagicLabConfig::MaxFragments);
	TestEqual(TEXT("dropped 15 oldest fragments"), Dropped, 15);
	TestEqual(TEXT("queue capped at 60"), Queue.Num(), FEnzzoMagicLabConfig::MaxFragments);
	TestEqual(TEXT("oldest surviving fragment is 15"), Queue[0], 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenMagicPhase4RulesTest, "Eden.Magic.Phase4ExtendedRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenMagicPhase4RulesTest::RunTest(const FString& Parameters)
{
	// 1. All 7 spells have valid positive cooldowns
	TestEqual(TEXT("7 total spells"), FEnzzoMagicLabConfig::NumSpells, 7);
	for (int32 i = 0; i < FEnzzoMagicLabConfig::NumSpells; ++i)
	{
		const float Cd = FEnzzoMagicLabConfig::CooldownForSpell(static_cast<EEnzzoMagicLabSpell>(i));
		TestTrue(FString::Printf(TEXT("spell %d has positive cooldown"), i), Cd > 0.0f);
	}

	// 2. Wind distance falloff: 1.0 at origin, 0.6 at half range, 0.0 at/beyond range
	TestEqual(TEXT("wind falloff at 0"), FEnzzoMagicRules::WindFalloff(0.0f, 16.0f), 1.0f, 1e-4f);
	TestEqual(TEXT("wind falloff at half"), FEnzzoMagicRules::WindFalloff(8.0f, 16.0f), 0.6f, 1e-4f);
	TestEqual(TEXT("wind falloff at range"), FEnzzoMagicRules::WindFalloff(16.0f, 16.0f), 0.0f, 1e-4f);

	// 3. Frost progressive chill reaches freeze threshold after 5 ticks of 0.22
	float Chill = 0.0f;
	for (int32 t = 0; t < 4; ++t)
	{
		TestFalse(TEXT("not frozen yet"), FEnzzoMagicRules::AdvanceFrostChill(Chill, FEnzzoMagicLabConfig::FrostChillPerTick));
	}
	TestTrue(TEXT("freezes on 5th tick"), FEnzzoMagicRules::AdvanceFrostChill(Chill, FEnzzoMagicLabConfig::FrostChillPerTick));
	TestEqual(TEXT("chill clamped at 1.0"), Chill, 1.0f, 1e-4f);

	// 4. Explosion charge curve & pillar destruction
	TestEqual(TEXT("explosion half charge"), FEnzzoMagicRules::ExplosionChargeLevel(FEnzzoMagicLabConfig::ExplosionChargeTimeSec * 0.5f), 0.5f, 1e-4f);
	TestEqual(TEXT("explosion full charge"), FEnzzoMagicRules::ExplosionChargeLevel(FEnzzoMagicLabConfig::ExplosionChargeTimeSec), 1.0f, 1e-4f);
	TestTrue(TEXT("explosion breaks stone pillar"), FEnzzoMagicRules::ApplyPropDamage(FEnzzoMagicLabConfig::PillarHp, FEnzzoMagicLabConfig::ExplosionParams().Damage).bBroken);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenPhase5EnvDestructionTest, "Eden.Magic.Phase5EnvDestruction", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenPhase5EnvDestructionTest::RunTest(const FString& Parameters)
{
	// Material resistances & reactions
	TestTrue(TEXT("wood weak to fire"), FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial::Wood, EEdenDamageChannel::Fire, false) > 1.5f);
	TestTrue(TEXT("wood can ignite"), FEdenEnvMaterialRules::CanIgnite(EEdenEnvMaterial::Wood));
	TestTrue(TEXT("foliage can ignite and reacts to wind"), FEdenEnvMaterialRules::CanIgnite(EEdenEnvMaterial::Foliage) && FEdenEnvMaterialRules::ReactsToWind(EEdenEnvMaterial::Foliage));
	TestTrue(TEXT("stone resists fire"), FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial::Stone, EEdenDamageChannel::Fire, false) < 0.3f);
	TestTrue(TEXT("frozen stone takes brittle 2x bonus vs physical"),
		FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial::Stone, EEdenDamageChannel::Physical, true) >
		FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial::Stone, EEdenDamageChannel::Physical, false) * 1.9f);
	TestTrue(TEXT("metal conducts electricity"), FEdenEnvMaterialRules::ConductsElectricity(EEdenEnvMaterial::Metal));
	TestTrue(TEXT("ice melts rapidly from fire"), FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial::Ice, EEdenDamageChannel::Fire, false) >= 2.5f);
	TestEqual(TEXT("ice immune to frost"), FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial::Ice, EEdenDamageChannel::Frost, false), 0.0f);

	// Cut tiers: Wood=1 (Arc), Stone=2 (SpatialCleave), Metal=3 (DimensionalSlash)
	TestEqual(TEXT("wood cut tier 1"), FEdenEnvMaterialRules::RequiredCutTier(EEdenEnvMaterial::Wood), 1);
	TestEqual(TEXT("stone cut tier 2"), FEdenEnvMaterialRules::RequiredCutTier(EEdenEnvMaterial::Stone), 2);
	TestEqual(TEXT("metal cut tier 3"), FEdenEnvMaterialRules::RequiredCutTier(EEdenEnvMaterial::Metal), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenPhase5DeerMasteryTest, "Eden.Magic.Phase5DeerMastery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenPhase5DeerMasteryTest::RunTest(const FString& Parameters)
{
	FEdenWeaponMasteryState State;
	State.InitDefaults();

	// Level 1 Arc Slash unlocked by default; Level 2 & 3 locked until XP thresholds
	TestTrue(TEXT("Arc Slash unlocked at Lv 1"), State.IsSlashUnlocked(EEdenSlashAbility::ArcSlash));
	TestFalse(TEXT("Spatial Cleave locked at Lv 1"), State.IsSlashUnlocked(EEdenSlashAbility::SpatialCleave));
	TestFalse(TEXT("Dimensional Slash locked at Lv 1"), State.IsSlashUnlocked(EEdenSlashAbility::DimensionalSlash));

	FEdenDeerCombatRules::AddSlashXP(State, 100);
	TestTrue(TEXT("Spatial Cleave unlocked at 100 XP"), State.IsSlashUnlocked(EEdenSlashAbility::SpatialCleave));
	TestFalse(TEXT("Dimensional Slash still locked at 100 XP"), State.IsSlashUnlocked(EEdenSlashAbility::DimensionalSlash));

	FEdenDeerCombatRules::AddSlashXP(State, 150);
	TestTrue(TEXT("Dimensional Slash unlocked at 250 XP"), State.IsSlashUnlocked(EEdenSlashAbility::DimensionalSlash));

	// Slash power & resource progression scales monotonically
	TestTrue(TEXT("Dimensional > Spatial > Arc damage"),
		FEdenDeerCombatRules::SlashEnemyDamage(EEdenSlashAbility::DimensionalSlash) > FEdenDeerCombatRules::SlashEnemyDamage(EEdenSlashAbility::SpatialCleave) &&
		FEdenDeerCombatRules::SlashEnemyDamage(EEdenSlashAbility::SpatialCleave) > FEdenDeerCombatRules::SlashEnemyDamage(EEdenSlashAbility::ArcSlash));
	TestTrue(TEXT("Dimensional > Spatial > Arc cooldown"),
		FEdenDeerCombatRules::SlashCooldown(EEdenSlashAbility::DimensionalSlash) > FEdenDeerCombatRules::SlashCooldown(EEdenSlashAbility::SpatialCleave) &&
		FEdenDeerCombatRules::SlashCooldown(EEdenSlashAbility::SpatialCleave) > FEdenDeerCombatRules::SlashCooldown(EEdenSlashAbility::ArcSlash));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenWorldDestructionPermissionsTest, "Eden.Magic.WorldDestructionPermissions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenWorldDestructionPermissionsTest::RunTest(const FString& Parameters)
{
	// 1. Extended 8-material rules: Glass & Fabric
	TestTrue(TEXT("Glass shatters easily under physical/explosion"), FEdenEnvMaterialRules::ResistanceMultiplier(EEdenEnvMaterial::Glass, EEdenDamageChannel::Explosion, false) >= 2.5f);
	TestTrue(TEXT("Glass is fragile shatter"), FEdenEnvMaterialRules::IsFragileShatter(EEdenEnvMaterial::Glass));
	TestTrue(TEXT("Fabric ignites"), FEdenEnvMaterialRules::CanIgnite(EEdenEnvMaterial::Fabric));
	TestTrue(TEXT("Fabric reacts to wind"), FEdenEnvMaterialRules::ReactsToWind(EEdenEnvMaterial::Fabric));
	TestEqual(TEXT("Glass cut tier 1"), FEdenEnvMaterialRules::RequiredCutTier(EEdenEnvMaterial::Glass), 1);
	TestEqual(TEXT("Fabric cut tier 1"), FEdenEnvMaterialRules::RequiredCutTier(EEdenEnvMaterial::Fabric), 1);

	// 2. Auto-classification from world static mesh / material names
	TestEqual(TEXT("Classify window as Glass"), FEdenEnvMaterialRules::ClassifyMaterialFromName(TEXT("SM_House_WindowPane")), EEdenEnvMaterial::Glass);
	TestEqual(TEXT("Classify banner as Fabric"), FEdenEnvMaterialRules::ClassifyMaterialFromName(TEXT("SM_Village_BannerCloth")), EEdenEnvMaterial::Fabric);
	TestEqual(TEXT("Classify crate as Wood"), FEdenEnvMaterialRules::ClassifyMaterialFromName(TEXT("SM_Market_WoodCrate")), EEdenEnvMaterial::Wood);
	TestEqual(TEXT("Classify gate as Metal"), FEdenEnvMaterialRules::ClassifyMaterialFromName(TEXT("SM_IronGate_01")), EEdenEnvMaterial::Metal);
	TestEqual(TEXT("Classify bush as Foliage"), FEdenEnvMaterialRules::ClassifyMaterialFromName(TEXT("SM_Forest_Bush_02")), EEdenEnvMaterial::Foliage);
	TestEqual(TEXT("Classify glacier as Ice"), FEdenEnvMaterialRules::ClassifyMaterialFromName(TEXT("M_Frost_SnowPeak")), EEdenEnvMaterial::Ice);

	// 3. Regional policy + asset-level override precedence
	TestEqual(TEXT("Inherit Protected"),
		FEdenEnvMaterialRules::ResolveEffectivePolicy(EEdenDestructionPolicy::Protected, EEdenDestructionPolicyOverride::InheritFromRegion),
		EEdenDestructionPolicy::Protected);
	TestEqual(TEXT("Destructible barrel overrides Protected city"),
		FEdenEnvMaterialRules::ResolveEffectivePolicy(EEdenDestructionPolicy::Protected, EEdenDestructionPolicyOverride::ForceFullDestruction),
		EEdenDestructionPolicy::FullDestruction);
	TestEqual(TEXT("Quest shrine overrides FullDestruction wilderness"),
		FEdenEnvMaterialRules::ResolveEffectivePolicy(EEdenDestructionPolicy::FullDestruction, EEdenDestructionPolicyOverride::ForceProtected),
		EEdenDestructionPolicy::Protected);

	// 4. Region containment checks (sphere & box)
	FEdenDestructionRegionDef City;
	City.RegionId = TEXT("Riverheart_Village");
	City.Center = FVector(4200.f, -1800.f, 0.f);
	City.RadiusCm = 2400.f;
	City.Policy = EEdenDestructionPolicy::Protected;
	TestTrue(TEXT("Inside Riverheart"), City.ContainsPoint(FVector(4200.f, -1800.f, 100.f)));
	TestFalse(TEXT("Outside Riverheart in Wilderness"), City.ContainsPoint(FVector(12000.f, 9000.f, 0.f)));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenCombatBalanceLockTest, "Eden.Magic.CombatBalanceLock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenCombatBalanceLockTest::RunTest(const FString& Parameters)
{
	const UEnzzoMagicComponent* CDO = GetDefault<UEnzzoMagicComponent>();
	TestNotNull(TEXT("UEnzzoMagicComponent CDO valid"), CDO);
	if (!CDO) { return false; }

	// 1. Locked Firebolt tap vs hold-burst balance
	TestEqual(TEXT("Firebolt single MP cost"), CDO->FireboltMPCost, 10.0f, 1e-4f);
	TestEqual(TEXT("Firebolt burst MP cost"), CDO->FireboltBurstMPCost, 5.0f, 1e-4f);
	TestEqual(TEXT("Firebolt burst delay"), CDO->FireboltBurstDelaySec, 0.28f, 1e-4f);
	TestEqual(TEXT("Firebolt burst interval"), CDO->FireboltBurstIntervalSec, 0.22f, 1e-4f);
	TestEqual(TEXT("Firebolt burst damage scale"), CDO->FireboltBurstDamageScale, 0.62f, 1e-4f);

	// 2. Locked Arcane MP pool & regen
	TestEqual(TEXT("Arcane MaxMP"), CDO->MaxMP, 100.0f, 1e-4f);
	TestEqual(TEXT("Arcane MPRegenPerSec"), CDO->MPRegenPerSec, 14.0f, 1e-4f);
	TestEqual(TEXT("Arcane MPRegenDelaySec"), CDO->MPRegenDelaySec, 1.2f, 1e-4f);

	// 3. Locked Pre-Empty Perfect-Timing window & 1.85x multiplier + screen shake
	TestEqual(TEXT("Perfect-Timing MP threshold ratio"), CDO->PerfectTimingMPThresholdRatio, 0.18f, 1e-4f);
	TestEqual(TEXT("Perfect-Timing multiplier"), CDO->PerfectTimingMultiplier, 1.85f, 1e-4f);
	TestTrue(TEXT("Perfect window camera shake > 0"), CDO->PerfectWindowShakeAmplitudeCm > 0.0f);
	TestTrue(TEXT("Perfect release camera shake > window shake"), CDO->PerfectReleaseShakeAmplitudeCm > CDO->PerfectWindowShakeAmplitudeCm);

	// 4. Locked Firebolt, Charged Blast & Explosion core spell values
	const FEnzzoBlastParams FB = FEnzzoMagicLabConfig::FireboltParams();
	TestEqual(TEXT("Firebolt speed 40 m/s"), FB.SpeedMps, 40.0f, 1e-4f);
	TestEqual(TEXT("Firebolt damage 1.0"), FB.Damage, 1.0f, 1e-4f);
	const FEnzzoBlastParams BlastFull = FEnzzoMagicRules::ComputeBlastParams(1.0f);
	TestEqual(TEXT("Charged Blast max damage 5.0"), BlastFull.Damage, 5.0f, 1e-4f);
	TestEqual(TEXT("Charged Blast max radius 6.5m"), BlastFull.RadiusM, 6.5f, 1e-4f);

	// 5. Locked Deer Spatial Slash damage scaling
	TestTrue(TEXT("Dimensional Slash > Spatial Cleave > Arc Slash"),
		FEdenDeerCombatRules::SlashEnvDamage(EEdenSlashAbility::DimensionalSlash) > FEdenDeerCombatRules::SlashEnvDamage(EEdenSlashAbility::SpatialCleave)
		&& FEdenDeerCombatRules::SlashEnvDamage(EEdenSlashAbility::SpatialCleave) > FEdenDeerCombatRules::SlashEnvDamage(EEdenSlashAbility::ArcSlash));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdenRealWorldRegionsAndPersistenceTest, "Eden.Magic.RealWorldRegionsAndPersistence", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEdenRealWorldRegionsAndPersistenceTest::RunTest(const FString& Parameters)
{
	EEdenDestructionPolicy Policy;
	EEdenDestructionResetPolicy Reset;
	float Delay = 0.0f;

	// 1. Real Eden_World_v1_3 Protected settlements, towns, villages, shrines & capitals
	TestTrue(TEXT("MistfallTown classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("mistfall"), TEXT("MistfallTown"), TEXT("town"), Policy, Reset, Delay));
	TestEqual(TEXT("MistfallTown Protected"), Policy, EEdenDestructionPolicy::Protected);

	TestTrue(TEXT("Riverheart Capital classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("riverheart_capital"), NAME_None, TEXT(""), Policy, Reset, Delay));
	TestEqual(TEXT("Riverheart Capital Protected"), Policy, EEdenDestructionPolicy::Protected);

	TestTrue(TEXT("Bayhold classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("bayhold"), NAME_None, TEXT(""), Policy, Reset, Delay));
	TestEqual(TEXT("Bayhold Protected"), Policy, EEdenDestructionPolicy::Protected);

	TestTrue(TEXT("RuneShrine1 classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("living_canopy"), TEXT("RuneShrine1"), TEXT("shrine"), Policy, Reset, Delay));
	TestEqual(TEXT("RuneShrine1 Protected"), Policy, EEdenDestructionPolicy::Protected);

	TestTrue(TEXT("ReclaimedHaven classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("dawnbloom"), TEXT("ReclaimedHaven"), TEXT("town"), Policy, Reset, Delay));
	TestEqual(TEXT("ReclaimedHaven Protected"), Policy, EEdenDestructionPolicy::Protected);

	// 2. Real Eden_World_v1_3 Partial Destruction ruins, arenas & friendly outposts
	TestTrue(TEXT("FrostfallRuins classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("frostcrown"), TEXT("FrostfallRuins"), TEXT("ruin"), Policy, Reset, Delay));
	TestEqual(TEXT("FrostfallRuins Partial"), Policy, EEdenDestructionPolicy::PartialDestruction);
	TestEqual(TEXT("FrostfallRuins ResetOnLeave"), Reset, EEdenDestructionResetPolicy::ResetOnLeave);

	TestTrue(TEXT("EldersGladeArena classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("living_canopy"), TEXT("EldersGladeArena"), TEXT("canopy_area"), Policy, Reset, Delay));
	TestEqual(TEXT("EldersGladeArena Partial"), Policy, EEdenDestructionPolicy::PartialDestruction);
	TestEqual(TEXT("EldersGladeArena ResetOnLeave"), Reset, EEdenDestructionResetPolicy::ResetOnLeave);

	// 3. Real Eden_World_v1_3 Full Destruction enemy camps, dungeons/caves & wilderness biomes
	TestTrue(TEXT("WarlordCamps classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("badlands"), TEXT("WarlordCamps"), TEXT("outpost"), Policy, Reset, Delay));
	TestEqual(TEXT("WarlordCamps FullDestruction"), Policy, EEdenDestructionPolicy::FullDestruction);
	TestEqual(TEXT("WarlordCamps ResetOnLeave"), Reset, EEdenDestructionResetPolicy::ResetOnLeave);

	TestTrue(TEXT("DeepShaftCave classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("badlands"), TEXT("DeepShaftCave"), TEXT("cave"), Policy, Reset, Delay));
	TestEqual(TEXT("DeepShaftCave FullDestruction"), Policy, EEdenDestructionPolicy::FullDestruction);

	TestTrue(TEXT("Verdant Wilds classified"), UEdenDestructionManagerSubsystem::ClassifyEdenWorldLocationPolicy(TEXT("verdant"), NAME_None, TEXT(""), Policy, Reset, Delay));
	TestEqual(TEXT("Verdant Wilds FullDestruction"), Policy, EEdenDestructionPolicy::FullDestruction);
	TestEqual(TEXT("Verdant Wilds PersistUntilReload"), Reset, EEdenDestructionResetPolicy::PersistUntilReload);

	// 4. Permanent destruction JSON save/reload round-trip
	const FString TempSave = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames/Test_EdenDestructionState.json"));
	UEdenDestructionManagerSubsystem* Writer = NewObject<UEdenDestructionManagerSubsystem>();
	Writer->MarkActorPermanentlyDestroyed(TEXT("WarlordGate_01"));
	Writer->MarkActorPermanentlyDestroyed(TEXT("ObsidianTower_North"));
	TestTrue(TEXT("Save permanent state"), Writer->SavePermanentDestructionState(TempSave));

	UEdenDestructionManagerSubsystem* Reader = NewObject<UEdenDestructionManagerSubsystem>();
	TestTrue(TEXT("Load permanent state"), Reader->LoadPermanentDestructionState(TempSave));
	TestTrue(TEXT("Reloaded WarlordGate_01"), Reader->IsActorPermanentlyDestroyed(TEXT("WarlordGate_01")));
	TestTrue(TEXT("Reloaded ObsidianTower_North"), Reader->IsActorPermanentlyDestroyed(TEXT("ObsidianTower_North")));
	TestFalse(TEXT("Unmarked actor not destroyed"), Reader->IsActorPermanentlyDestroyed(TEXT("IntactBridge_01")));
	IFileManager::Get().Delete(*TempSave, false, true, true);

	return true;
}

#endif
