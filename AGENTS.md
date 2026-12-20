# Notes for Coding Agents (Unreal Engine 5.9 - Eden Thread & Ash)

This project uses Unreal Engine 5.9 Preview with full AI Agent integration (OpenCode).

## Where things are

- `EdenThreadAndAsh.uproject`: The Unreal Engine project file.
- `Config/`: Engine and game settings (`DefaultEngine.ini`, `DefaultEditorPerProjectUserSettings.ini`, `AIAssistant.json`).
- `Content/`: Game assets (`.uasset`, `.umap`). Binary: do not edit as text. Edit via Unreal MCP, Python, or Editor UI.
- `Source/`: C++ game modules (`EdenThreadAndAsh`).
- `Scripts/`: Automation and tooling scripts.
- `Saved/Logs/`: Editor logs (`EdenThreadAndAsh.log`).

## Engine & Agent Integration

- **Unreal Assistant**: Integrated in-editor AI agent window powered by OpenCode (`opencode acp`).
  - Hotkey in editor: `Alt + F1` to summon the assistant drawer/tab.
  - Hover inspect: `F1` to query UI elements and assets under the cursor.
- **Model Context Protocol (MCP)**:
  - Unreal Engine MCP Server: `http://127.0.0.1:8000/mcp`
  - Connected to OpenCode: Provides full toolset access for assets, levels, blueprints, materials, console commands, and Python scripting.

## Headless & Editor Scripting (macOS)

```bash
# Fast low-noise incremental build + optional headless tests (preferred for credit efficiency)
./Scripts/build_eden.sh --test Eden.Magic

# Run Python script in headless editor
"/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "/Users/enzzodesigns/CREATIVE WORKS/GameDev/EdenThreadAndAsh/EdenThreadAndAsh.uproject" -AgentMode -run=pythonscript -script=<file.py>

# Start editor with MCP enabled on port 8000
"/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "/Users/enzzodesigns/CREATIVE WORKS/GameDev/EdenThreadAndAsh/EdenThreadAndAsh.uproject" -ModelContextProtocolPort=8000
```
