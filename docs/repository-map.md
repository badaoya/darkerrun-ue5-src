# DarkerRun Repository Map (`docs/repository-map.md`)

> **使用方式**：任何编码、排障或派单前，先通过本文件定位目标模块、对应测试与受保护路径，**严禁全仓盲搜**。

---

## 1. 核心代码与脚本地图

### 1.1 底层插件：`Plugins/VillagePlayer/Source/VillagePlayer/`（被依赖层，严禁反向依赖 `DarkerRun`）
- **角色与动作底座**：`VillagePlayer.{h,cpp}`、`SwordViewPose.{h,cpp}`、`WeaponAnimProfile.{h,cpp}`、`WeaponLoadout.cpp`、`SwordPractice.cpp`、`SwordMotionAudit.cpp`
- **战斗与命中**：`CombatHit.h`（`FCombatHitSpec` 统一结算）、`CombatAttributeComponent.{h,cpp}`（血量/架势/异常累积）、`WeaponTraceComponent.{h,cpp}`（跨帧弧长扫掠 + 盾优先 + 挥击 ID）、`InnateWeaponSkills.cpp`（14 武器 Q 固有战技与冷却）
- **场景与对决底座**：`TavernRoom.{h,cpp}`、`DungeonDuel.{h,cpp}`、`Expedition.cpp`

### 1.2 主游戏模块：`Source/DarkerRun/`（依赖 `VillagePlayer`）
- **`Core/`**：`DarkerGameInstance.{h,cpp}`（全局生命周期、存档与局内外切换）、`DarkerSaveGame.{h,cpp}`（`v1/v2 → v3` 原子存档迁移）
- **`Extraction/`**：`DarkerRunTypes.h`、`DarkerSaveSlots.{h,cpp}`（双槽世代 + RunID 幂等结算）、`ExtractionZoneActor.{h,cpp}`、`LootContainerActor.{h,cpp}`（防重尸箱/容器与 GUID 持久化）
- **`Hideout/`**：`HideoutSubsystem.{h,cpp}`（三级营地逻辑与安全袋扩容）、`HideoutManagerActor.{h,cpp}`（8m×8m 营地 Lv1/Lv2/Lv3 场景演进）
- **`Items/`**：`DarkerItemTypes.{h,cpp}`、`DarkerItemCatalog.{h,cpp}`（77 件物品与 78 PNG 图标）、`DarkerInventoryContainer.{h,cpp}`（二维网格事务/安全袋/8 槽装备/负重）、`DarkerCraftingCatalog.{h,cpp}`（锻造/+5 强化/四大质变/永久砥石/首领追忆）
- **`Monsters/`**：`MonsterDefinition.{h,cpp}`（20 种怪物与 4 首领数据定义）、`MonsterCharacter.{h,cpp}`、`MonsterAIController.{h,cpp}`、`CaveTrollBossCharacter.{h,cpp}`（2200HP 洞穴巨魔与牵引回位）
- **`UI/`**（M8 1:1 对齐 `../UIPreview` 法环极简黑金 UMG）：
  - `DarkerUIStyle.{h,cpp}`（共享样式、字体、黑金线框）
  - `DarkerBattleHUDWidget.{h,cpp}`（左上残影血条、三异常条、左下 Q 战技十字框、底部 Boss 血条）
  - `DarkerInventoryScreenWidget.{h,cpp}`（8 槽纸娃娃行囊、安全袋、搜刮与仓库）
  - `DarkerStationPanelWidget.{h,cpp}` + `DarkerForgeWeaponPage.cpp`（四页签秘铸锻造/强化/质变/追忆台）
  - `DarkerExpeditionBoardWidget.{h,cpp}`（四图出征板）、`DarkerBestiaryWidget.{h,cpp}`（20 怪图鉴）、`DarkerRunSummaryWidget.{h,cpp}`（撤离/阵亡结算）、`DarkerModalWidget.{h,cpp}`（战地强拆确认弹窗）
- **`Game/`**：`DarkerGameMode.{h,cpp}`、`DarkerPlayerController.{h,cpp}`、`DarkerAudio.{h,cpp}`、`DarkerMonsterPlacement.cpp`
  - **自动化测试（当前 ≥ 15 用例）**：`DarkerM2TransactionsTest.cpp`、`DarkerM3CombatTest.cpp`、`DarkerM4CraftingTest.cpp`、`DarkerM6SystemsTest.cpp`、`DarkerM7EcologyTest.cpp`
  - **实机 QA 探针**：`DarkerM1QA.cpp`、`DarkerM2QA.cpp`、`DarkerM3QA.cpp`、`DarkerM4QA.cpp`、`DarkerM7QA.cpp`、`DarkerM8QA.cpp`

### 1.3 自动化脚本与资产管线：`Scripts/`
- **隔离桌面执行器**：`Scripts/run_qa_background.py`（创建独立 WinSta0 桌面运行 GPU QA）
- **里程碑门禁脚本**：`Scripts/verify_m0.ps1`、`verify_m1.ps1`、`verify_m2.ps1`、`verify_m3.ps1`、`verify_m4.ps1`、`verify_m7.ps1`、`verify_m8.ps1`
- **媒体与资产管线**：`encode_m3_combat_video.py`、`build_hideout_map.py`、`audit_m4_maps.py`、`import_*` / `prepare_*` / `stage_*` / `export_*`

### 1.4 Git 跟踪的 `Content/` 白名单（与 `.gitignore` 一致）
仅以下资产目录受 Git 跟踪，其余 `Content/`、`Binaries/`、`Intermediate/`、`Saved/`、`DerivedDataCache/`、`QA/` 均不入库：
- `Content/Items/Icons/*.uasset`
- `Content/Hideout/UI/Expedition/*.uasset`
- `Content/Hideout/UI/Portraits/*.uasset`
- `Content/Hideout/UI/Theme/T_M8_Paperdoll.uasset`

---

## 2. 改动前必读路由（按任务类型）

| 改动领域 | 先读文件 | 必跑验证 |
| :--- | :--- | :--- |
| **战斗 / 武器 / 战技 / 动作** | `CombatHit.h`、`CombatAttributeComponent.h`、`WeaponTraceComponent.h`、`InnateWeaponSkills.cpp`、`DarkerM3CombatTest.cpp`、`DarkerM6SystemsTest.cpp` | UBT + `Automation RunTests DarkerRun.` + `verify_m8.ps1 -Phase combat`（或 `verify_m3.ps1`） |
| **物品 / 背包 / 封匣 / 锻造 / 存档** | `DarkerItemTypes.h`、`DarkerInventoryContainer.h`、`DarkerCraftingCatalog.h`、`DarkerSaveGame.h`、`DarkerSaveSlots.h`、`DarkerM2TransactionsTest.cpp`、`DarkerM4CraftingTest.cpp`、`DarkerM6SystemsTest.cpp` | UBT + 全部自动化测试 + `verify_m2.ps1` + `verify_m4.ps1 -Phase forge` |
| **怪物 / Boss / 四张探险地图** | `MonsterDefinition.h`、`MonsterCharacter.h`、`CaveTrollBossCharacter.h`、`DarkerMonsterPlacement.cpp`、`DarkerM7EcologyTest.cpp` | UBT + 全部自动化测试 + `verify_m7.ps1` |
| **UMG / Slate 界面与视觉** | `../UIPreview/README.md`、`DarkerUIStyle.h`、目标 `Darker*Widget.{h,cpp}`、`DarkerM8QA.cpp` | UBT + `verify_m8.ps1 -Phase ui` + Gemini `read_file` 逐张审 1080p 截图 |
| **营地 Lv1–Lv3 / 关卡** | `HideoutSubsystem.h`、`HideoutManagerActor.h`、`Scripts/build_hideout_map.py`、`DarkerM1QA.cpp` | UBT + `verify_m1.ps1` + Gemini 审图 |

---

## 3. 受保护路径与只读边界

| 路径 | 规则 |
| :--- | :--- |
| `E:\NEW Darker\TavernDungeon`、`MiaoquTraining10817`、`Dark原版玩家动作_10817`、`Dark剑盾动作包_10817`、`UE_5.5` 等外部原始目录 | **绝对只读**，严禁写入或原地修改 |
| `Scripts/verify_m*.ps1` 的 `$prohibited` 报错正则、1920×1080 / RTX 5070 校验与用例数下限 | **受门禁保护**，严禁为通过测试而弱化或删除 |
| `DarkerM*Test.cpp` 既有断言 | **受回归保护**，修改须经两位大脑审批并在审计中单独说明 |
| `.gitignore` 中被排除的大体量资产路径 | 新增需要入库的 `.uasset` 必须显式评估体量并在任务单中说明 |

---

## 4. 确定性命令速查

```powershell
# 1. 原生 UBT 编译（必须带 -NoUBA -NoUbaLocal）
& "E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat" DarkerRunEditor Win64 Development "-Project=E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoHotReloadFromIDE -NoUBA -NoUbaLocal

# 2. 仅跑无头自动化测试（通过隔离桌面验证脚本的 automation 阶段）
python "E:\NEW Darker\DarkerRun\Scripts\run_qa_background.py" "E:\NEW Darker\DarkerRun\Scripts\verify_m8.ps1" -Phase automation

# 3. 跑 M8 全量实机 GPU 验收（含 automation + ui + combat 录屏 + M1/M2/M4 回归）
python "E:\NEW Darker\DarkerRun\Scripts\run_qa_background.py" "E:\NEW Darker\DarkerRun\Scripts\verify_m8.ps1" -Phase all

# 4. 单跑 UI 或战斗阶段（调试期快速反馈）
python "E:\NEW Darker\DarkerRun\Scripts\run_qa_background.py" "E:\NEW Darker\DarkerRun\Scripts\verify_m8.ps1" -Phase ui
python "E:\NEW Darker\DarkerRun\Scripts\run_qa_background.py" "E:\NEW Darker\DarkerRun\Scripts\verify_m8.ps1" -Phase combat

# 5. 人类一键全屏试玩
& "E:\NEW Darker\DarkerRun\开始DarkerRun试玩.cmd"
```
