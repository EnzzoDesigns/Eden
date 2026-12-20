# Eden: Thread & Ash — Technical Handoff Report (for GPT-6)

**Date:** December 20, 2026  
**Engine:** Unreal Engine 5.9 (Apple Silicon / macOS)  
**Project Path:** `/Users/enzzodesigns/Documents/Unreal Projects/EdenThreadAndAsh/EdenThreadAndAsh.uproject`  
**Repository:** `https://github.com/EnzzoDesigns/Eden.git`  
**Active Branch:** `feat/magic-lab-integration` (HEAD: `7fda32b`, pushed to `origin`)  
**Primary Active Map:** `/Game/Maps/Eden_World_v1_3` *(do NOT modify `Eden_World_v1_2`, Riverheart, or Bayhold)*  
**Build & Test Status:** Clean primary `libUnrealEditor-EdenThreadAndAsh.dylib` (`13.08s`), **11/11 automated tests passing** (`Eden.Input` 3/3 + `Eden.Magic` 8/8), **zero Blueprint runtime errors**, **zero Chaos physics warnings**.

---

## 1. Executive Summary

**Eden: Thread & Ash** now has a complete, native Unreal Engine 5.9 integration of **Enzzo Magic Lab** alongside **Controlled World Destruction**, **Deer Weapon Mastery**, **Small Magic HDR VFX**, **Arcane MP + Risk/Reward Timing Mechanics**, **360° Blitz Dash & Jump controller bindings**, and **native UE5 Mannequin prototyping characters** with unique per-spell animations.

Two distinct playable hero identities coexist seamlessly on `BP_EdenPlayerCharacter` (switched in-place via `AEdenHUD::EdenSwitchHero()` or the Warden Pause Menu so `BP_EdenHUD` never hits `Accessed None` cast errors):
1. **Owl Mage** (`SKM_Quinn_Simple` placeholder, `bCanUseMagic = true`): Direct spellcaster with 7 Magic Lab spells, Grimoire, Rune Recognizer, Arcane MP pool, Firebolt tap-vs-hold rapid burst, hold-to-amplify + pre-empty Perfect-Timing sweet spot (`1.85x`) with dramatic camera shake, and Doctor Strange / Small Magic HDR VFX.
2. **Deer Warden** (`SKM_Manny_Simple` placeholder, `bCanUseMagic = false`): Enchanted weapon master across 3 live-switchable combat classes (**Archer**, **Dual Daggers**, **Sword**), 5 weapon elements (**Fire, Ice, Lightning, Light, Earth**), and 3 unique **Spatial Slash** abilities (**Arc Slash**, **Spatial Cleave**, **Dimensional Slash**).

---

## 2. Completed Systems & Architecture

### A. Enzzo Magic Lab Core + Phase 4 Extended Spells
**Files:** `Source/EdenThreadAndAsh/Magic/EnzzoMagicComponent.{h,cpp}`, `EnzzoMagicRules.{h,cpp}`, `EnzzoMagicTypes.h`, `EnzzoMagicProjectile.{h,cpp}`, `EnzzoGravityField.{h,cpp}`, `EnzzoMagicStatusComponent.{h,cpp}`, `EnzzoGrimoireActor.{h,cpp}`

- **All 7 Spells Fully Functional:**
  1. **Firebolt**:
     - **Tap**: Full-strength single shot (`1.0x` damage, `10 MP`, single right-hand open-palm cast + right-hand golden-orange palm circle).
     - **Hold (> `0.28s`)**: Enters **Firebolt Rapid Burst** (`0.22s` cadence, `0.62x` damage, `0.65x` impulse, `0.78x` radius, `1.12x` speed, `5 MP`/bolt) until released or out of MP.
  2. **Gravity / Telekinesis**: 12-point wobbly energy tether, lift/hold/throw physics props (`PowerMultiplier` scales throw velocity up to `1.85x`).
  3. **Charged Blast**: Growing energy orb + projectile whose damage, impulse, and radius scale with hold duration and Perfect-Timing release.
  4. **Singularity**: Pitch-black `BasicShapeMaterial` core + tilted purple HDR glowing runic accretion halo + upper/lower rune rings + 8 orbiting rocks; pulls enemies & physics bodies inward, then launches outward on release (`ReleaseAndFling(PowerMultiplier)`).
  5. **Wind**: Forward-facing directional gust corridor (`FVector(120,0,0)` / `FVector(300,0,0)` local forward), pushes enemies/debris with distance falloff and scales with hold power.
  6. **Frost**: Continuous freezing cone stream (`FrostStreamTick`), progressive chill/slow/freeze via `UEnzzoMagicStatusComponent`, shatters frozen targets.
  7. **Explosion**: 6-tier `blast.js` stacked horizontal HDR sky circles held indefinitely while charging (NO hand circles on Explosion); detonates reliably once held `>= 0.45s` with sky-to-ground vertical flash beam, expanding HDR fireball dome, ground shockwave, 12 fire plumes, and 3D ground crater (`EdenGroundImpactActor`).
- **No Hidden Stamina Blockers on Owl**: Owl spells run strictly on **Arcane MP** (`MaxMP = 100`, `MPRegenPerSec = 14`, `MPRegenDelaySec = 1.2s`), so Explosion and all other spells always activate immediately when `MP > 0` and `Cooldown == 0`.
- **Pre-Empty Perfect-Timing Sweet Spot & Dramatic Screen Shake:**
  - Holding any non-Firebolt spell drains MP continuously (`8–18 MP/s`) and ramps power `1.0x → 1.45x`.
  - **Last `18%` of MaxMP** (`0 < CurrentMP ≤ 18` after `>= 0.35s` hold): Activates the **Perfect-Timing Window** (`1.85x` power across damage, impulse, fling, wind push, frost freeze, and blast/singularity radius).
  - **Camera Shake**: Rising high-frequency camera tremor (`±2.4 → ±4.3 cm`) while inside the pre-empty window + punchy decaying **`±7.5 cm` impact shake** (`0.28s`) on Perfect Release, cleanly restoring `SavedCameraBaseRelLoc` with zero drift.
  - **Out of MP (`CurrentMP <= 0`)**: Calls `InterruptCast()` — spell fails cleanly without firing/detonating.

### B. Small Magic HDR VFX & Palm-Mounted Magic Circles
**Files:** `Source/EdenThreadAndAsh/Magic/EdenMagicVfxActor.{h,cpp}`, `Content/Magic/VFX/T_SmallMagic_*.png`

- Custom 1024×1024 transparent PNG runic textures (`T_SmallMagic_RunicCircle`, `T_SmallMagic_SingularityRing`, `T_SmallMagic_FloatingRune`).
- Two-sided HDR glowing circles (`Widget3DPassThrough_Translucent` with paired `Roll+180` faces and `OpacityFromTexture = 1.0`) so circles glow identically from above and below.
- **Palm-Mounted Hand Circles**: Tracked to `hand_r` / `hand_l` sockets (`Scale = 0.78`, flaring `1.26x` white-gold & faster spin during the Perfect-Timing window):
  - Firebolt / Firebolt Burst: Right palm only.
  - Gravity, Charged Blast, Singularity, Wind, Frost: Twin counter-rotating palms.
  - Explosion: No hand circles (only the 6-tier stacked sky circles at the target).
- **Zero Lingering Circles**: `ActiveExplosionChargeVfx` is explicitly tracked and destroyed on cancel/detonate; temporary `AEdenMagicVfxActor` instances self-destroy when `Age >= Duration`.

### C. Controlled World Destruction & Modular Structures
**Files:** `Source/EdenThreadAndAsh/Environment/EdenDestructionManagerSubsystem.{h,cpp}`, `EdenDestructionRegionVolume.{h,cpp}`, `EdenDestructibleComponent.{h,cpp}`, `EdenDestructibleStructure.{h,cpp}`, `EdenGroundImpactActor.{h,cpp}`

- Central world-streaming-aware policy manager supporting **Protected**, **Cosmetic Only**, **Partial Destruction**, and **Full Destruction** regions plus per-asset overrides.
- 8 physical material interaction profiles (`Wood`, `Stone`, `Metal`, `Ice`, `Earth`, `Foliage`, `Glass`, `Fabric`).
- Modular multi-section building collapse (`EdenDestructibleStructure`) + 3D terrain craters / cosmetic scorch marks (`EdenGroundImpactActor`).
- Preserves `MAX_FRAGMENTS = 60` global limit and 60 FPS budget (Lumen OFF, VSM OFF, zero dynamic lights per spell).

### D. Deer Weapon Mastery & Spatial Slash Progression
**Files:** `Source/EdenThreadAndAsh/Weapons/EdenDeerCombatComponent.{h,cpp}`, `EdenArrowProjectile.{h,cpp}`, `EdenSpatialSlashActor.{h,cpp}`, `EdenWeaponTypes.h`

- 3 live-switchable classes (**Archer**, **Dual Daggers**, **Sword**), 5 weapon elements (**Fire, Ice, Lightning, Light, Earth**), and 3 Spatial Slash abilities (**Arc Slash**, **Spatial Cleave**, **Dimensional Slash**).
- `AEdenArrowProjectile` includes a `bSpawnSettled` guard on `NotifyActorBeginOverlap`, `NotifyHit`, and `OnHit` (deferred via `SetTimerForNextTick`), permanently eliminating the `BP_EdenHUD` `Set EffectId` / `Set ChargedDamage` pending-kill runtime errors.

### E. UE5 Mannequin Prototyping Characters & 13 Native Montages
**Files:** `Source/EdenThreadAndAsh/Characters/EdenPlayerCharacter.{h,cpp}`, `EdenOwlMageCharacter.cpp`, `Content/Characters/Mannequins/Anims/Custom/*`

- Official UE 5.9 Mannequins pack imported into `/Game/Characters/Mannequins/` (`SKM_Manny_Simple` for Deer Warden, `SKM_Quinn_Simple` for Owl Mage, `ABP_Unarmed`).
- Reversible one-click toggle: `bUseMannequinPlaceholder = true` under **Details → Character | Placeholder** (original Deer/Owl assets untouched).
- **Zero Limb Distortion Guarantee**:
  - `compatible_skeletons` cleared between `SK_Mannequin` and `SK_DeerArcher_Skeleton`.
  - `AEdenPlayerCharacter::PlayAnimMontage` hard-blocks any montage whose skeleton doesn't match the active Mannequin mesh (stopping legacy `BP_EdenPlayerCharacter` / `BP_EdenHUD` `AM_DeerArcher_*` montages from twisting limbs on weapon switch, roll, or combat skills).
- **13 Native `SK_Mannequin` Montages** in `/Game/Characters/Mannequins/Anims/Custom/` (all 89 native bone tracks, preserving `MM_Idle` translations):
  - **Deer Melee & Slashes (4):** `AM_Mannequin_Attack_01`, `AM_Mannequin_Attack_02`, `AM_Mannequin_Attack_03`, `AM_Mannequin_ChargedAttack`.
  - **Owl Per-Spell Forward-Facing Montages (9)** — all FK-verified with hands strictly forward (`y = +45..+62 cm`) and chest/shoulder height (`z = 137..147 cm`, below `head_z = 159 cm`), all `EditAnywhere, BlueprintReadWrite` under **Details → Magic | Animations**:
    - `AM_Mannequin_Spell_Firebolt`, `AM_Mannequin_Spell_FireboltBurst`, `AM_Mannequin_Spell_Gravity`, `AM_Mannequin_Spell_ChargedBlast`, `AM_Mannequin_Spell_Singularity`, `AM_Mannequin_Spell_Wind`, `AM_Mannequin_Spell_Frost`, `AM_Mannequin_Spell_Explosion`, `AM_Mannequin_Spell_ExplosionRelease`.

### F. Controller, Action Bar, Cooldown Timers & Warden Pause Menu
**Files:** `Source/EdenThreadAndAsh/UI/EdenHUD.cpp`, `EdenAbilityBarWidget.{h,cpp}`, `EdenMagicHudWidget.{h,cpp}`, `EdenClassMenuWidget.{h,cpp}`

- **360° Blitz Dash (`B` / `C`) & Jump (`A` / `Space`)**:
  - `A` (`Gamepad_FaceButton_Bottom`) / `Space` → Jump.
  - `B` (`Gamepad_FaceButton_Right`) / `C` → **360° Blitz Dash** reading live Left Stick (`CAS_LeftStick`) and WASD input relative to camera yaw (`1850 cm/s` burst, `0.22s` low-gravity/low-friction dip, clean momentum stop, wind ring VFX, `0.42s` cooldown, `15 Stamina`).
  - Deer Warden is strictly blocked from opening the Owl's Grimoire on `B` / `G`.
- **All 7 Action Buttons Mapped Across Every Class (`AEdenHUD::HandleBarActionInput`)**:
  - `Bow` (`RT` / `LMB`): Owl casts active spell · Archer shoots · Dagger/Sword melee strike
  - `Volley` (`X` / `Q`): Owl Charged Blast · Archer Spread Volley · Dagger/Sword Arc Slash
  - `Pierce` (`Y` / `E`): Owl Wind Gust · Archer Piercing Shot · Dagger/Sword Spatial Cleave
  - `Ward` (`5` / `Select`): Owl Explosion (fallback Singularity) · Deer Dimensional Slash
  - `Dash` (`B` / `C`): 360° Blitz Dash (all classes)
  - `Vessel` (`D-Pad Up` / `F`): Restores +35 HP, full Stamina, +50 MP (all classes)
  - `Menu` (`Start` / `M`): Toggles 7-tab Warden Pause Menu (`CHARACTER`, `INVENTORY`, `SKILLS & MAGIC`, `FAST TRAVEL`, `QUESTS`, `CONTROLS`, `SETTINGS`)
- **Live Cooldown Timers**:
  - Action buttons in `UEdenAbilityBarWidget` dim with a dark overlay and display a bold **`X.Xs` countdown timer** while cooling down.
  - Spell bar in `UEdenMagicHudWidget` shows exact remaining seconds (`Explode 3.8s`, `Singul 4.2s`).

---

## 3. Recent Commit Log (`feat/magic-lab-integration`)

| Commit | Summary |
|---|---|
| `7fda32b` | Prevent Deer from opening Grimoire on `B`/Blitz Dash + 360° Left/Right/Back/Forward Blitz Dash |
| `1847709` | Add Blitz Dash (`B`) & Jump (`A`) controller bindings + block incompatible `DeerArcher` Blueprint montages on Mannequin |
| `2632380` | Fix hands-above-head `Rotator` order across all 9 spell animations, map all class action buttons, fix Explosion activation, add live cooldown timers |
| `cd42366` | Block `BP_EdenArrowProjectile` overlap/hit destruction during `FinishSpawningActor` (fixes `Set EffectId`/`ChargedDamage` pending-kill errors) |
| `b0393cc` | Fix Mannequin attack distortion by authoring native `SK_Mannequin` melee & open-palm montages |
| `400ad01` | Swap playable characters to UE5 Mannequin (Manny/Quinn) with reversible toggle |
| `163f25c` | Trigger Perfect-Timing window right before MP runs out (last 18% MP) + add dramatic camera shake |
| `587ef19` | Add Firebolt hold-burst (`0.62x` rapid), hold-to-amplify + Perfect-Timing sweet spot (`1.85x`), longer palm cast animations |
| `c5b25ac` | Doctor Strange-style dual-hand palm magic circles, Firebolt right-hand circle, no hand circles on Explosion |
| `5504b3b` | Owl Arcane MP bar with auto-regen & continuous hold-to-channel spells |
| `6fe50ac` | Fix `BP_EdenHUD` `Accessed None`, `ComplexAsSimple` physics warnings, and full Explosion fireball + sky beam VFX |

---

## 4. Build, Workflow & Guardrails for Next Agent (GPT-6)

1. **Fast Build & Test Command:**
   ```bash
   cd "/Users/enzzodesigns/Documents/Unreal Projects/EdenThreadAndAsh"
   ./Scripts/build_eden.sh --all-tests
   ```
   *Always ensure Unreal Editor is closed before final build so UBT links primary `libUnrealEditor-EdenThreadAndAsh.dylib` (not `-000X.dylib` hot-reload).*
2. **UE Python `Rotator` Gotcha:** Always use keyword args `unreal.Rotator(pitch=..., yaw=..., roll=...)` — positional order in UE Python is `(roll, pitch, yaw)`.
3. **Content `.gitignore`:** `Content/` is gitignored; generated `.uasset`s live locally in `Content/Characters/Mannequins/Anims/Custom/` and `Content/Magic/VFX/`.
4. **Performance & Map Constraints:** Target 60 FPS (Lumen OFF, VSM OFF, zero dynamic lights per spell, `MAX_FRAGMENTS = 60`). Never modify `Eden_World_v1_2`, Riverheart, or Bayhold.
5. **Recommended Next Priorities for GPT-6:**
   - Visual polish & custom hand-keyed / mocap animations replacing the prototype Mannequin spell poses when final Deer & Owl rigged models are ready (`bUseMannequinPlaceholder = false`).
   - Add dedicated sound effects (SFX) for Blitz Dash, Firebolt burst, Perfect-Timing chime/rumble, and Explosion detonation.
   - Add hit-stop / directional Blitz Dash animation montages (left/right/back/forward dodge lean) on `SK_Mannequin`.
   - Expand world destruction region volumes (`AEdenDestructionRegionVolume`) and modular destructible structures (`AEdenDestructibleStructure`) across combat zones in `Eden_World_v1_3`.
