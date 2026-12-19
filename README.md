# Eden Thread & Ash - Central World Tree Setup

## Overview
This setup introduces the **Central World Tree** (Heart of Eden) landmark directly into your Unreal Engine project based on your concept art.

### Features
1. **`AEdenWorldTree` C++ Actor (`Source/EdenThreadAndAsh/World/EdenWorldTree.h`)**:
   - **Heart of Eden Core**: Pulsating pink/magenta light source at the hollow core of the tree (`HeartCoreLight`).
   - **Sanctuary Aura (`SanctuaryCollision`)**: Spherical area (radius: 2500 units) that continuously heals the player character and replenishes stamina.
   - **Interaction Zone**: Trigger prompt at the roots for resonance, saving, and leveling up.
   - **Hanging Crystal Lanterns**: Ambient lighting matching the dangling crystal prisms.

2. **Automated Setup Script (`Scripts/setup_world_tree.py`)**:
   - Automatically imports `Assets/world_tree/CentralTree_Eden.jpg` to `/Game/Art/WorldTree/`.
   - Spawns the `AEdenWorldTree` actor at coordinates `(0, 0, 0)`.
   - Places 4 crystal lantern point lights matching the bough positions in the concept art.
   - Spawns a `PlayerStart` facing the tree so pressing Play immediately frames the tree.

---

## How to Run in Unreal Editor

1. Open **`EdenThreadAndAsh.uproject`** in Unreal Engine 5.8.
2. In the bottom bar, open the **Output Log** or **Python Console** (Cmd + Shift + L or bottom-left drawer).
3. Switch the command line prompt to **Python** and run:
   ```python
   exec(open("/Users/enzzodesigns/CREATIVE WORKS/GameDev/EdenThreadAndAsh/Scripts/setup_world_tree.py").read())
   ```
4. The Central World Tree, lighting, and player spawn will appear in your level.
