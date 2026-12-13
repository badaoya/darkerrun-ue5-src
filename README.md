# DarkerRun (Unreal Engine 5.5 C++ Source)

A medieval dark-fantasy **PvPvE Extraction Action RPG & Hideout Defense** codebase built in C++ on **Unreal Engine 5.5**.

[![Engine](https://img.shields.io/badge/Unreal%20Engine-5.5-0E1128?logo=unrealengine)](https://www.unrealengine.com/)
[![Language](https://img.shields.io/badge/C%2B%2B-UE5%20Runtime-00599C?logo=cplusplus)](Source/DarkerRun/)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

> **Note on Binary Assets**: This repository contains the C++ runtime source (`Source/`), custom plugin (`Plugins/VillagePlayer/`), UE Python asset pipelines, automated QA/verification harnesses (`Scripts/`), lightweight tracked UI icons, and architecture documentation (`docs/`). Large binary `.uasset` content packs, `Binaries/`, `Intermediate/`, and `Saved/` are intentionally excluded via `.gitignore`.

---

## Key Features & Systems

- **Decoupled Combat & Movement Plugin (`Plugins/VillagePlayer/`)**
  - Strict unidirectional architecture (`DarkerRun -> VillagePlayer`)
  - Cross-frame swept-arc melee hit tracing (`WeaponTraceComponent`) with guard-priority resolution and per-swing deduplication IDs
  - Health, poise/stagger, and triple status buildup (`CombatAttributeComponent`)
  - 14 innate weapon skills with cooldown and montage integration (`InnateWeaponSkills`)
- **Transactional Extraction & Inventory Systems (`Source/DarkerRun/Extraction/`, `Items/`)**
  - 2D grid inventory transactions, 8-slot paperdoll equipment, encumbrance, and expandable secure pouch
  - Dual-slot generational save protection (`DarkerSaveSlots`) and atomic `v1/v2 -> v3` save migration (`DarkerSaveGame`)
  - `RunID`-based idempotent extraction/death settlement and persistent GUID loot containers
  - 77-item catalog and multi-tab crafting/forging system (`+5` upgrades, 4 infusions, boss remembrances)
- **Hideout Progression & Monster Ecology (`Hideout/`, `Monsters/`)**
  - 3-tier hideout progression (`HideoutSubsystem`, `HideoutManagerActor`) evolving toward buildable fortifications & wave defense
  - 20 monster definitions & 4 bosses, including Cave Troll AI and leash recovery (`CaveTrollBossCharacter`)
- **Minimalist Dark-Gold UMG / Slate UI (`UI/`)**
  - Shared styling system (`DarkerUIStyle`) covering battle HUD, 8-slot inventory, 4-tab forge station, expedition board, 20-monster bestiary, and run summary screens
- **Automated C++ Regression Tests & GPU QA Harness (`Source/DarkerRun/Game/`, `Scripts/`)**
  - 15+ native UE Automation tests (`DarkerM2TransactionsTest`, `DarkerM3CombatTest`, `DarkerM4CraftingTest`, `DarkerM6SystemsTest`, `DarkerM7EcologyTest`)
  - Milestone verification gates (`Scripts/verify_m0.ps1` – `verify_m8.ps1`) and an isolated-desktop GPU QA runner (`Scripts/run_qa_background.py`)

---

## Repository Structure

```text
.
├── DarkerRun.uproject                 # UE 5.5 project descriptor (EnhancedInput, PCG, PythonScriptPlugin)
├── Config/                            # Engine, game, and input configuration
├── Plugins/
│   └── VillagePlayer/                 # Base player movement, combat hit, weapon trace, and skill plugin
├── Source/
│   └── DarkerRun/
│       ├── Core/                      # GameInstance lifecycle & atomic v1/v2 -> v3 save migration
│       ├── Extraction/                # Dual-slot saves, extraction zones, persistent loot containers
│       ├── Game/                      # GameMode, PlayerController, audio, C++ automation tests & QA probes
│       ├── Hideout/                   # Lv1-Lv3 hideout progression subsystem & manager
│       ├── Items/                     # Item catalog, 2D grid inventory, crafting & infusion systems
│       ├── Monsters/                  # Monster definitions, AI controllers, boss characters
│       └── UI/                        # Dark-gold UMG/Slate HUD, inventory, forge, bestiary widgets
├── Scripts/                           # Milestone verification scripts, isolated QA runner & asset pipelines
├── docs/
│   ├── repository-map.md              # Full module map & verification routing
│   └── records/                       # Project goals, asset inventory, issue tracker, acceptance log
└── LICENSE                            # MIT License
```

---

## Prerequisites & Building

- **Engine**: Unreal Engine `5.5` (tested on `5.5.4`, DX12 + SM6 + Lumen + VSM)
- **Toolchain**: Visual Studio 2022 with C++ Game Development workload (Windows 64-bit)
- **Scripting**: Python 3.10+ (for asset pipelines and background QA runner)

### Build with Unreal Build Tool (Win64 Editor)

```powershell
& "<UE_5.5_ROOT>\Engine\Build\BatchFiles\Build.bat" `
  DarkerRunEditor Win64 Development `
  "-Project=<PROJECT_ROOT>\DarkerRun.uproject" `
  -NoHotReloadFromIDE -NoUBA -NoUbaLocal
```

### Run Automated Tests & Milestone Verification

```powershell
# Headless UE C++ Automation test suite (DarkerRun.*)
python Scripts\run_qa_background.py Scripts\verify_m8.ps1 -Phase automation

# Full milestone verification (automation + UI + combat capture + regression)
python Scripts\run_qa_background.py Scripts\verify_m8.ps1 -Phase all
```

---

## Documentation & Roadmap

- [Repository & Module Map](docs/repository-map.md)
- [01 · Project Goals & Rules](docs/records/01-project-goals-and-rules.md)
- [02 · Assets & Features Inventory](docs/records/02-assets-and-features-inventory.md)
- [03 · Current Tasks & Issues](docs/records/03-current-tasks-and-issues.md)
- [04 · Versions & Acceptance Log](docs/records/04-versions-and-acceptance.md)

---

## 中文简介

**DarkerRun** 是一个基于 **Unreal Engine 5.5（C++ / Slate / UMG）** 开发的中世纪暗黑奇幻 **PvPvE 搜打撤与营地防线建设** 开源代码库。

- **分层模块设计**：底层插件 `Plugins/VillagePlayer`（动作、跨帧弧长武器扫掠命中、盾优先结算、架势与异常状态、14 种武器固有战技）与主模块 `Source/DarkerRun`（`DarkerRun -> VillagePlayer` 单向依赖）。
- **核心玩法系统**：二维网格背包与 8 槽装备、安全袋、双槽世代防坏档与 `v1/v2 -> v3` 原子存档迁移、`RunID` 幂等撤离结算、锻造/强化/质变系统、20 种怪物与 Boss AI、极简黑金 UMG 界面。
- **工程化质量门禁**：内置 15+ 个 UE C++ 自动化回归测试用例与 M0–M8 里程碑验收脚本（`Scripts/verify_m*.ps1`、`Scripts/run_qa_background.py`），并配套完整架构地图与版本台账（`docs/`）。
- **资产说明**：为保持仓库精简，大体积二进制 `.uasset` 资源包未纳入 Git 版本控制，本仓库聚焦于 C++ 源码、插件、自动化脚本与文档。

---

## License

This project's source code and scripts are licensed under the [MIT License](LICENSE).
