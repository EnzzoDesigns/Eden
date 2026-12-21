# Eden: Thread & Ash — Full Progress & Handoff Report (for ChatGPT)

**Date:** December 21, 2026  
**Engine:** Unreal Engine 5.9 (macOS / Apple Silicon)  
**Repository:** `https://github.com/EnzzoDesigns/Eden.git`  
**Active Branch:** `feat/magic-lab-integration` (latest commit: `f74d37c`)  
**Local Project:** `/Users/enzzodesigns/Documents/Unreal Projects/EdenThreadAndAsh/EdenThreadAndAsh.uproject`  
**Active Map:** `/Game/Maps/Eden_World_v1_3` *(strictly preserve `Eden_World_v1_2`, Riverheart, and Bayhold)*  
**Build Command:** `./Scripts/build_eden.sh --all-tests`  
**Automated Tests:** **14 / 14 passing** (`Eden.Input` 3/3 + `Eden.Magic` 11/11)

---

## 1. CRITICAL LOCKED COMBAT BALANCE (DO NOT ALTER)

All existing combat balance values are intentionally locked and verified by `Eden.Magic.CombatBalanceLock`:
- **Firebolt**: Tap (`1.0x`, `10 MP`, `40 m/s`) vs. Hold Rapid Burst (`0.62x`, `5 MP`, `0.28s` hold delay, `0.22s` cadence).
- **Charged Blast**: Hold-to-amplify (`1.5 -> 5.0` damage, `3.2m -> 6.5m` radius).
- **Pre-Empty Perfect-Timing Sweet Spot**: Activates in the last **18% of MaxMP**, grants **`1.85x`** power multiplier, rising camera shake (`±3.2 cm`), and release punch shake (`±7.5 cm`).
- **Arcane MP**: `100` max, `14/s` regen after `1.2s` delay; spells fail at `0 MP`; zero hidden Stamina blockers on Owl Mage.
- **Explosion**: Reliable detonation after `>= 0.45s` hold; live `X.Xs` cooldown timers on `UEdenAbilityBarWidget` and `UEdenMagicHudWidget`.
- **Deer Weapon Mastery**: Archer / Dagger / Sword classes, 5 elements (Fire, Ice, Lightning, Light, Earth), 3 Spatial Slashes (Arc Slash, Spatial Cleave, Dimensional Slash).
- **60 FPS & Rendering Guardrails**: Lumen OFF, Virtual Shadow Maps OFF, `MAX_FRAGMENTS = 60`, zero unnecessary dynamic lights.

---

## 2. WHAT HAS BEEN COMPLETED & VERIFIED

### A. Enzzo Magic Lab Core & Extended Spells (Phases 0–5)
- Full native UE5 C++ port of Firebolt, Telekinesis, Charged Blast, Singularity, Wind, Frost, Explosion, Rune Combo Recognizer, Grimoire, Magic Stance, and Magic HUD (`Source/EdenThreadAndAsh/Magic/`).
- Doctor Strange-style hand-attached glowing runic casting circles for Owl spells (Firebolt circle on hand, Explosion main sky-stack circles only).
- **Singularity (`EnzzoGravityField.{h,cpp}`)**: Upgraded with unlit pitch-black event horizon core, camera-billboarded gravitational lensing Einstein rings, double-sided accretion disc, and **CPU-friendly Devour & Archive behavior** (`ConsumeAndArchiveActor`) — enemies and physics objects shrink into the event horizon, take lethal damage, and deactivate/archive in-place (`Hidden`, `NoCollision`, `Tick=false`, `0.00 ms` CPU) instead of flinging back out. *(See Open Issue #3 for visual shader polish still needed.)*

### B. Real-World Environmental Destruction & 9 Encounter Sites
- `UEdenDestructionManagerSubsystem` (`Source/EdenThreadAndAsh/Environment/`) enforces **Protected** (towns/villages/shrines), **PartialDestruction** (ruins/arenas/outposts), and **FullDestruction** (enemy camps/caves/dungeons/wilderness) using real `EdenRegions.json` & `DT_MapPOI` data.
- `ApplyRadialInstancedDestruction` breaks individual foliage/PCG trees, bushes, rocks, and boulders (`UInstancedStaticMeshComponent`) with fragment bursts (`MAX_FRAGMENTS = 60`), region reset (`ResetOnLeave`), and JSON persistence (`PermanentSave`).
- Added `AEdenWorldEncounterSite` + 9 terrain-snapped lazy-spawned sites (3 Enemy Camps, 3 Caves, 3 Dungeons) + console commands (`EdenSpawnCamp`, `EdenSpawnCave`, `EdenSpawnDungeon`).

### C. Characters, Mannequin Prototypes & Native Animations
- Swapped prototype characters to official UE 5.9 Mannequins (`SKM_Manny_Simple` for Deer, `SKM_Quinn_Simple` for Owl, `ABP_Unarmed`), reversible via `bUseMannequinPlaceholder = true`.
- Fixed all limb distortion by clearing `compatible_skeletons` and overriding `AEdenPlayerCharacter::PlayAnimMontage` to reject non-matching skeletons.
- Authored 9 native `SK_Mannequin` forward-facing spell montages (`AM_Mannequin_Spell_*`) + 4 native melee montages (`AM_Mannequin_Attack_01..03`, `AM_Mannequin_ChargedAttack`).

### D. Controller Input, Haptics & Bug Fixes
- **Strict `A` & `B` Button Purity**:
  - `A` (`Gamepad_FaceButton_Bottom`) = **Jump ONLY** (stripped from `IMC_EnzzoMagic`).
  - `B` (`Gamepad_FaceButton_Right`) = **Dash / Zig-Zag Blitz ONLY** (removed from menu/controls close).
  - `X` & `Y` = True Hold-to-Charge → Release-to-Attack.
  - `Start` (`Gamepad_Special_Right`) = Opens **and** closes the Warden Pause Menu.
- **Tuned Camera Sensitivity + Soft Aim-Assist** (`AEdenPlayerCharacter::Look()`):
  - Damped normal look (`0.48x` Yaw / `0.40x` Pitch), precision aim slowdown (`0.24x` / `0.20x` while holding `LT` / aiming / charging), and soft aim-assist slowdown (`0.55x`) within `~15°` of a target.
- **Controller Haptic Feedback** (`Source/EdenThreadAndAsh/Input/EdenHaptics.h`):
  - Native `PlayDynamicForceFeedback` profiles across Bow shots, Dagger/Sword hits, Spatial Slashes, Owl spells, normal Dash, and Zig-Zag Blitz (including **directional Left/Right motor rumble** per zig-zag step).
- **Fixed `BP_EdenHUD` / `BP_EdenArrowProjectile` Pending-Kill Runtime Errors** (`f74d37c`):
  - Root cause: `BP_EdenArrowProjectile`'s Blueprint `Event BeginPlay` called `K2_DestroyActor()` synchronously inside `FinishSpawningActor` before `BP_EdenHUD` ran `Set EffectId` and `Set ChargedDamage`.
  - Fixed by overriding `AEdenArrowProjectile::K2_DestroyActor()` to defer destruction cleanly (`SetLifeSpan(0.25f)`) while `!bSpawnSettled`.

---

## 3. OPEN ISSUES & UNFINISHED WORK (PRIORITY HANDOFF FOR CHATGPT)

### ISSUE 1 (HIGH PRIORITY): Hold-`B` Slow-Motion Zig-Zag Blitz — Dynamic Distance Scaling & Target Lock NOT Working Properly
**What the user wants:**
- **Tap `B`**: Normal directional dash (`28 Stamina`).
- **Hold `B`** (high stamina cost, `60 Stamina`, so it cannot be spammed):
  1. Character drops into a forward sprinter crouch with live crackling lightning coming off their body.
  2. World slows down to near-stopped time (`0.04x` slow-mo), and the camera smoothly transitions from a low crouch angle to a **motionless elevated dual-subject frame** showing both the player and the enemy (the user confirmed the current fixed camera is good — **do not break the camera**).
  3. An on-screen alternating **`Left → Right → Left → Right...`** combination appears.
  4. **CRITICAL REQUIREMENT (CURRENTLY BROKEN):** The number of Left/Right button inputs **MUST dynamically adjust based on the exact distance between the player and the enemy**:
     - **Close to the enemy** → fewer Left/Right buttons, stopping right in front of the enemy (NEVER overshooting past them).
     - **Far from the enemy** → more Left/Right buttons, covering the full distance so you ALWAYS reach right in front of the enemy (NEVER falling short).
  5. Each Left flick immediately blitzes the character **Forward-Left** in slow-motion; each Right flick blitzes **Forward-Right** in slow-motion (with speed blur + live lightning off the body).
  6. The **final** Left/Right step lands directly in front of the enemy (no extra jump afterward) and immediately flows into a **powerful Sword/Dagger slash finisher**.

**What is currently broken in live gameplay:**
- In live testing on `Eden_World_v1_3`, the Blitz **still does not dynamically adjust the number of Left/Right buttons based on distance**:
  - When close to an enemy, it **overshoots** past the enemy (too many steps / too much forward distance).
  - When far from an enemy, it **undershoots** and stops short of the enemy (not enough steps / not enough forward distance).
- Although the unit test `Eden.Magic.BlitzGameplayLoops3x` passes on spawned `AEdenBossCharacter`s in a clean test world, real enemies/targets in `Eden_World_v1_3` are likely either:
  1. Not matching `ClassifyBlitzTargetTier()` in `EdenPlayerCharacter.cpp` (falling back to the fixed `1400 cm` / 5-step fallback — verify via the new `LOCKED: <TargetClass> (X FT • Y STEPS)` vs `NO TARGET LOCKED` HUD readout in PIE!), **OR**
  2. Locking onto the wrong actor or failing to recompute/bound step length cleanly during live gameplay.

**Relevant files to inspect & fix:**
- `Source/EdenThreadAndAsh/Characters/EdenPlayerCharacter.h`
- `Source/EdenThreadAndAsh/Characters/EdenPlayerCharacter.cpp` (`ClassifyBlitzTargetTier`, `FindZigZagBlitzTarget`, `ComputeBlitzStepCount`, `BuildZigZagWaypoints`, `BeginZigZagSlowMo`, `TryAdvanceZigZagStep`, `UpdateZigZagBlitz`, `ExecuteZigZagFinisherStrike`)
- `Source/EdenThreadAndAsh/UI/EdenHUD.cpp` (`DrawHUD`)
- `Source/EdenThreadAndAsh/Tests/EdenBlitzTests.cpp`

---

### ISSUE 2 (HIGH PRIORITY): Explosion & Charged Blast VFX Are Still Placeholder Blockouts (Not Finished)
**What is currently wrong:**
- In `Source/EdenThreadAndAsh/Magic/EdenMagicVfxActor.cpp` (`EEdenVfxPreset::ExplosionBurst` and `FireboltBurst`), the big Explosion and Charged Blast still look like **basic primitive sphere/plane blockouts** rather than real, finished fireball explosions.
- Switching `BasicShapeMaterial` to `Widget3DPassThrough_Translucent` removed the flat gray diffuse look, but it is still primitive sphere geometry + basic sprite planes — **not** a finished volumetric/Niagara fireball explosion with rich fire turbulence, shockwave distortion, glowing embers, heat haze, and smoke billows.

**What needs to be built:**
- Proper production-grade **Niagara + custom shader/material VFX** for:
  - **Explosion** (true fiery fireball eruption — NOT a nuclear mushroom cloud, NOT a plain sphere blockout; layered turbulent fire core, bright flash, expanding shockwave ring, sparks/embers, and curling dark smoke).
  - **Charged Blast** (distinct energetic projectile + fiery impact detonation).
- Must stay **60 FPS friendly** (zero unnecessary dynamic lights, Lumen OFF, VSM OFF).

---

### ISSUE 3 (MEDIUM PRIORITY): Singularity Black Hole Visual Polish
- `AEnzzoGravityField` (`Source/EdenThreadAndAsh/Magic/EnzzoGravityField.cpp`) currently builds the black hole from an unlit black sphere + camera-billboarded `T_SmallMagic_SingularityRing.png` planes.
- Needs a **true gravitational lensing refraction/distortion material** (bending the actual background scene light around the event horizon like Interstellar / Small Magic) plus live verification in `Eden_World_v1_3` that `ConsumeAndArchiveActor` cleanly devours and archives `BP_EdenEnemy` actors.

---

### ISSUE 4 (LOW / FUTURE): Custom Character Models & Authored Blitz Animations
- Characters currently use temporary UE5 Mannequins (`bUseMannequinPlaceholder = true`).
- The Blitz crouch pose currently uses a procedural mesh tilt/offset (`SetBlitzCrouchPose`) rather than a custom-authored sprinter crouch / zig-zag dash / thunderclap draw animation.
- The lightning streak (`AEdenLightningStreakActor`) uses procedural jagged 3D cylinder meshes rather than a dedicated Niagara ribbon/lightning system.

---

## 4. QUICK START PROMPT FOR CHATGPT

> "Here is the current handoff report for my Unreal Engine 5.9 game **Eden: Thread & Ash** (`feat/magic-lab-integration`, commit `f74d37c`).  
> Two top priorities right now:  
> 1. **Fix the Hold-`B` Slow-Motion Zig-Zag Blitz** so it reliably locks onto real enemies in `Eden_World_v1_3` and **dynamically adjusts the number of Left/Right inputs based on distance** — fewer buttons when close (never overshooting), more buttons when far (never falling short), always finishing right in front of the enemy and slashing them. Keep the current motionless elevated Blitz camera and locked combat balance untouched.  
> 2. **Replace the placeholder blockout VFX on Explosion, Charged Blast, and Singularity** with real, finished, 60-FPS-friendly Niagara & custom shader VFX (true fiery fireball explosion, true light-bending gravitational lensing black hole).  
> Please help me diagnose why the Blitz isn't scaling buttons in `Eden_World_v1_3` and give me a clear, exact implementation prompt/spec to get both fixed properly."
