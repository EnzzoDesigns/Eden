# Eden: Thread & Ash — handoff prompt (paste into ChatGPT / Codex)

You are taking over engine work on my Unreal Engine game. Read this fully before changing anything.

## Project
- Game: "Eden: Thread & Ash", stylized 3D third-person action-adventure. PC first.
- Project file (Mac): /Users/enzzodesigns/CREATIVE WORKS/GameDev/EdenThreadAndAsh/EdenThreadAndAsh.uproject
- Engine: Unreal Engine 5.9. Lumen is OFF, Aura plugin is OFF, performance settings applied. Keep it that way.
- Heroes: Deer archer and Owl mage (placeholders).
- World: ~32 km heightmap-based open world using World Partition. Region currently built out: "The Living Canopy" (8 areas: Wardens' Wood, Bough Haven, Mistfall Basin, Glowroot Hollow, Elder's Glade, Spirehold/Canopy Palace, Tethered Isles, plus links between them).
- Levels:
  - Eden_World_v1_2 = has my hand-placed kingdoms (Riverheart, Bayhold). NEVER overwrite or modify.
  - Eden_World_v1_2_Perf_WP = performance copy with placeholder foliage (trees, bushes, rocks, grass) + World Partition.
  - Eden_World_v1_3 = newest level, built from the Perf_WP copy with the new Mistfall Basin and the 6 routes between areas. This is the one I'm testing.
- C++ UI code: Source/EdenThreadAndAsh/UI and Source/EdenThreadAndAsh/World. Helper scripts: tools/eden_ui_* . HUD class is set on BP_EdenGameMode.
- Terrain source art: GameDev/EdenThreadAndAsh/SourceArt/Terrain/v1_3/
- The Desktop file "Open EdenThreadAndAsh.command" launches the editor with a 60 fps cap (the cap in config files does not hold yet — also fix that).

## Rules
- Always work on a COPY of a level or back up files before editing (e.g. .bak-YYYYMMDD). Never touch Eden_World_v1_2.
- The kingdoms Riverheart and Bayhold are placed by me by hand; no script may delete or move them.
- Close the Unreal editor before running any scripted/commandlet builds.
- Don't use assets, names, or characters from other games.
- Explain each change in plain words and tell me exactly what to click or run.

## Bugs to fix now (in Eden_World_v1_3), in this order
1. NO COLLISION on the terrain — the player falls/walks through the ground in parts of the map (maybe all of it).
   - Check whether the ground is a Landscape or imported Static Mesh tiles.
   - Static Mesh: set Collision Complexity = "Use Complex Collision As Simple" (or generate simple collision), collision preset BlockAll, re-save.
   - Landscape: confirm collision on all landscape streaming proxies, and that World Partition has loaded the cells under the player before spawn (streaming source on the player; delay spawn/possess until streaming is complete).
   - Test by walking across every area of the Living Canopy.
2. DRAW DISTANCE / POP-IN — the world loads in too late; you mostly see empty water until you're close.
   - Increase the World Partition runtime grid Loading Range (and cell size if needed) for a 32 km world.
   - Build HLODs (World Partition → Build HLODs) so distant terrain and big shapes (cliffs, pillars, World Trees) show as low-detail stand-ins far away.
   - Raise landscape/mesh LOD distances and foliage cull distances sensibly; keep grass cull short for performance.
   - Goal: terrain and big landmarks visible to the horizon, detail fades in smoothly, stay near 60 fps.
3. MINIMAP BROKEN — it doesn't follow the character, doesn't show the map picture properly, and the yellow quest dot doesn't get closer when I walk.
   - Minimap is a static map texture (not a SceneCapture). Map player world X/Y to texture UV using the world bounds of the terrain the texture was made from; update every tick; rotate with the camera or player.
   - Verify the map texture is actually assigned and is the v1_3 one (4096 px, ~7.8 m/pixel; 8192 is an option).
   - Quest marker "Meet with the Forest Wardens" should point at the "Forest Wardens' Outpost" in Wardens' Wood; position it in world space and convert the same way; distance should shrink as I approach.
   - Make sure the UI C++ code actually compiles and is the version running.
4. FPS cap in config does not hold — make 60 fps (or a setting) stick without the .command file.

## Report back
After each fix: what you changed, which files, and how I test it in-editor.
