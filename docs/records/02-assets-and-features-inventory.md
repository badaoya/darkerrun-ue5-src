# 02 · 资产与功能清单（Assets & Features Inventory）

> **用途**：区分**场景美术资源**与**玩法系统模块**，逐项记录来源、依赖、处置结论（直接保留 / 调整后保留 / 重新制作 / 暂时搁置）及真实核验状态。  
> **最后更新**：2026-12-01（阶段 1 全量体检完成）

---

## 一、工程与插件基线

| 项目 | 当前值 | 路径 / 备注 |
| :--- | :--- | :--- |
| 引擎与渲染 | UE 5.5.4（Win64 DX12 / SM6 / Lumen / VSM） | `E:\NEW Darker\UE_5.5`（只读） |
| 正式主工程 | `DarkerRun.uproject` | `E:\NEW Darker\DarkerRun\DarkerRun.uproject` |
| 入口地图 | `/Game/Hideout/Maps/Hideout` | 8m×8m 营地房间，待阶段 2 扩展窗外与防线点位 |
| 自定义插件 | `VillagePlayer`（19 源码文件） | 被 `DarkerRun` 单向依赖，含角色/动作/第一人称武器/战斗属性/扫掠 |
| 引擎插件 | `EnhancedInput`、`PCG`、`PythonScriptPlugin` | 已启用 |
| 历史旧工程 | `TavernDungeon`、`DepthsBelow_Playtest`、`ChurchVillage_Playtest`、`RuralCabin_*`、`N639_地牢动作精选` | **全部冻结为只读母本**，不再改动 |

---

## 二、场景与美术资源清单

| 资源 / 目录 | 体量 | 来源 | 依赖关系 | 处置结论 | 核验状态与处理要点 |
| :--- | :---: | :--- | :--- | :--- | :--- |
| **幽暗地牢** `Content/DepthsBelow/`（主图 `Map_Main.umap`） | 1471.6 MB | Sidearm Studios（Dark 10817 原版 Crypt 同源） | 独立材质/光照 | **直接保留** | ✅ 实机 1080p 截图已核验：哥特石雕、烛火与纵深氛围过关，作为阶段 2 唯一地牢样片地图。 |
| **第一人称动作与武器** `Content/SwordMotion/`、`YI_NPC/`、`FantasyWeapons/` | 552.5 MB | 10817 原版动画 + Yarrawah 武器库 + 5 把 OBJ | `VillagePlayer` 插件 | **调整后保留** | ⚠️ 动画底座可用；必须修正：① 血质变平涂荧光粉材质；② 第一人称举盾遮挡过大与贴脸穿镜。 |
| **营地场景** `Content/Hideout/`（`Hideout.umap`） | 18.4 MB | 自建 8m×8m 砖石室 + 桌台/箱子/地毯 | `HideoutManagerActor` | **调整后保留** | ⚠️ 室内暖光质感可用；但左侧拱窗外为纯黑虚空，且无室外院落/防御工事点位，阶段 2 补齐窗外与小块可防营地空间。 |
| **物品图标与基础音效** `Content/Items/Icons/`、`Content/DuelAudio/` | 3.8 MB | 78 枚原版风 PNG + 6 类 SFX005 音效 | UI 与战斗音频 | **直接保留** | ✅ 实机验证无缺失、体积轻。 |
| **角色骨架与护甲资产** `Content/ModularMedievalNPC/` | 1933.9 MB | Polyphoria 商业包（与 Dark 护甲同管线） | 玩家与人型怪共用骨架 | **调整后保留** | ⚠️ 现用村民软帽红衣外观违和；阶段 2 须核查包内盔甲/头盔/暗色材质，先组出 **1 种**暗黑地牢守卫标准外观（淘汰村民外观）。 |
| **暗黑监狱** `Content/Prison/`（`L_prison.umap`） | 1911.7 MB | Modular Prison 商业包 | 无核心逻辑强依赖 | **重新制作 / 移出主线** | ❌ 实机截图确认是**现代混凝土铁丝网监狱**，与中世纪暗黑奇幻冲突，移出主线（避免打进样片包）。 |
| **山地教堂村庄** `Content/Medieval/` | 5275.1 MB | 写实山地教堂场景包（含部分木箱道具 `SM_Prop_Wood_Box_A1`） | `LootContainerActor` 当前引用了其中一个木箱网格 | **暂时搁置** | ⏸️ 场景暂不纳入第一份样片；注意解除样片箱子对 5.2GB 大包的隐式依赖（改用 `DepthsBelow` 或 `Hideout` 本地宝箱/木箱网格）。 |
| **多层地牢** `Content/MultistoryDungeons/` | 506.9 MB | Mana Station（与 Lordenfel 同厂） | 独立 | **暂时搁置** | ⏸️ 含可用中世纪门网格/铁栅栏资源（阶段 2 可按需评估借用门模型），大地图留待阶段 5 扩展。 |
| **洞穴巨魔 Boss** `Content/DarkSample/CaveTroll/` | 27.5 MB | 83 骨骼完整动画资产 | `CaveTrollBossCharacter` | **暂时搁置** | ⏸️ 已有完整跑通基础，但体量与定位属于阶段 5 扩展 Boss，阶段 2 先专注 1 种标准人型地牢敌人。 |

---

## 三、玩法与系统模块清单

| 模块 | 源码位置 | 依赖 | 处置结论 | 代码状态 vs 体验状态 |
| :--- | :--- | :--- | :--- | :--- |
| **物品目录与二维网格容器** | `Source/DarkerRun/Items/` | 无外部依赖 | **直接保留**（阶段 2–3 加联机权威同步包装） | 代码 ✅（自动化测试全绿）；体验 ⚠️ 需在联机权威模式下验证装取/容器占锁防复制。 |
| **双槽世代存档与 RunID 幂等** | `Source/DarkerRun/Core/DarkerSaveGame.*`、`Extraction/DarkerSaveSlots.*` | `Items` | **调整后保留** | 代码 ✅；体验 ⚠️ 需补营地防御工事状态持久化、联机服务端落盘边界，以及**独立 PC 打包版**退出重进验收。 |
| **极简黑金 UMG 界面** | `Source/DarkerRun/UI/` | `DarkerGameInstance`、`Items` | **调整后保留** | 代码 ✅（M8 1080p 截图过关）；体验 ⚠️ 需精简样片无关页签、补开门/搜刮/建造/联机状态提示。 |
| **第一人称手部/武器/近战命中** | `Plugins/VillagePlayer/` | 仅引擎模块（严禁反向依赖 `DarkerRun`） | **调整后保留（按 PvPvE 权威改造）** | 代码 ✅（本地 0 错）；联网 ❌（当前 0 行 Replication）；体验 ⚠️ 需修第一人称视距/盾遮挡、血质变荧光红、命中反馈与起手可读性。 |
| **地牢可交互门系统** | 暂无 | `VillagePlayer` / `DarkerRun` | **重新制作** | 代码 ❌（0 实现）；体验 ❌。阶段 2 必须做成 **Server 权威可复制门 Actor**（玩家开关 + 碰撞/阻断视线 + AI 交互/绕行兼容）。 |
| **地牢关卡布局（入口/房间/敌人/宝箱/撤离点）** | `Game/DarkerGameMode.cpp`、`Game/DarkerMonsterPlacement.cpp` | `DepthsBelow/Map_Main` | **重新制作** | 代码 ⚠️ 当前仅在出生点 `1.4m–3.3m` 旁刷 1 箱 1 撤离圈、`3.3m–13.6m` 直线铺怪；体验 ❌ 缺乏真实“入口→开门→进房战斗→搜索拾取”节奏。 |
| **营地定点防御工事建造与受控袭击** | 当前仅 `HideoutManagerActor` 静态 3 档显隐 | `Hideout`、`SaveGame` | **重新制作** | 代码 ❌；体验 ❌。阶段 2 搭营地空间与防线基准点位，阶段 3 接入建造消耗与存档，阶段 4 接入受控怪物袭击防守。 |
| **复杂养成与 20 怪图鉴**（+5 强化/四大质变/追忆/多图） | `DarkerCraftingCatalog.*`、`DarkerBestiaryWidget.*`、`MonsterDefinition.*` | `Items`、`UI` | **暂时搁置** | 代码 ✅ 保留不删；样片期不作为核心验收路径，避免分散质量焦点。 |
| **独立 Win64 PC 打包管线** | `Config/DefaultGame.ini`（仅配置了 `MapsToCook`） | 全工程 | **重新制作（从零验证）** | 代码 ⚠️ 仅有 `UnrealEditor.exe -game` 试玩脚本；体验 ❌ 尚未打过独立 Win64 包。 |
