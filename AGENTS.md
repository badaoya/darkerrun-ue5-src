# DarkerRun Team Governance & Architecture Rules (`AGENTS.md`)

> 本仓库为 **DarkerRun**（UE 5.5.4）正式主仓。原始原型 `TavernDungeon` 及 `E:\NEW Darker` 下所有原始素材包保持只读不改动。

## 1. 团队分工与推理强度（强制）
- **联合大脑（Brains）**：**Gemini（Antigravity）** + **`gpt-6.2-astra`**（`codex exec --skip-git-repo-check -m gpt-6.2-astra -c 'model_reasoning_effort="high"' -s read-only`）
  - 负责总体架构、审美标准、战斗手感审校、代码/资产还原度审计、里程碑实机截图/视频终审。
- **实机干活主力（Primary Implementer）**：**`gpt-6.2-sol`**（`codex exec --skip-git-repo-check -m gpt-6.2-sol -c 'model_reasoning_effort="high"' -s workspace-write`）
  - 负责 C++ 源码、UE Editor Python 自动化脚本、UBT 编译、隔离桌面实机 GPU QA 跑测与录屏/截图采集。
  - **遇到阻塞、编译疑难或审美/设计分歧时，必须停止猜测并立即向两位大脑汇报。**

## 2. 已锁定的游戏核心设计（不可擅自降级或推翻）
1. **单人完整闭环优先**：首版聚焦单人搜打撤与家园成长闭环，确保存档确定性、高帧率与战斗手感。
2. **地图定位**：
   - **独立紧凑营地**（`/Game/Hideout/Maps/Hideout`）：约 8m×8m 专属木石房间，纯动态 Lumen 光照 + 固定曝光，加载极快；支持 **Lv1 / Lv2 / Lv3 三级外观与设施演进**，分别对应三阶可打造装备。
   - **四大探险地图**：`DepthsBelow/Maps/Map_Main`（幽暗地牢）、`Medieval/Scene/FC_Map_Medieval`（山地教堂村庄，不再充当酒馆）、`MultistoryDungeons/Scenes/First-Person_Demo_V2`（多层地牢）、`Prison/L_level/L_prison`（暗黑监狱）。
3. **硬核死亡与三级安全袋**：
   - 探险阵亡时**硬核全掉**（身上装备与普通背包物品全部丢失），**仅保留安全袋内物品**。
   - 安全袋容量随营地等级成长：**Lv1 = 2×2**、**Lv2 = 2×3**、**Lv3 = 3×3**。
   - 营地需提供基础 T1 保底装备/修配方案，防止玩家阵亡后陷入软死锁。
4. **「封匣（Sealed Reliquary）」与铭纹机制**：
   - 局内产出占大格且有重量的**封匣**：
     - **整匣带回营地**：开启保留稀有**铭纹（Sigil）**与完整珍宝；
     - **战地强拆**：立即获取轻便 1×1 矿料与金币，但**损毁铭纹**。
   - 铭纹用途采用**混合驱动**：**固定数量永久升级营地（Lv1→Lv2→Lv3）**，**高阶词条装备锻造按件消耗**。
5. **100% Dark 原版玩家动作**：
   - 所有玩家武器/移动/格挡/受击动作均基于 `E:\NEW Darker\Dark原版玩家动作_10817` 与 `Dark剑盾动作包_10817` 原版动画资产，保留 `USwordAnimation` 分层/走砍/蹲伏 IK 底座并持续打磨。
6. **怪物推进节奏**：
   - **M3**：先落 2–3 种人型敌兵（如盾卫、重斧/长矛兵、村庄匪徒）跑通数据驱动怪物系统；
   - **M4**：从 `MiaoquTraining10817` 补导完整动画并实机验收后接入**洞穴巨魔（Cave Troll）Boss**。

## 3. 工程与审美铁律
- **禁止临时宿主编译**：必须使用 `E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat DarkerRunEditor Win64 Development -Project="E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoUBA -NoUbaLocal` 直接编译。所有 UBT 编译均追加 `-NoUBA -NoUbaLocal`。
- **禁止原生 `AHUD::DrawRect` 粗陋占位界面**：自 M1 起所有 HUD、背包、容器、打造、地图出击板统一采用中世纪暗金铁艺风格 UMG/Slate 界面。
- **禁止跳过实机验证**：每个里程碑必须产出真实显卡 1920×1080 截图（战斗阶段另加录屏/慢放），通过 Gemini + 6.2 Astra 视觉审核后才可标记完成并打 Git Tag。
- **禁止修改只读母本**：严禁改动 `E:\NEW Darker\TavernDungeon`、`MiaoquTraining10817`、`Dark原版玩家动作_10817`、`UE5.0虚幻乡村...` 等外部原始目录。
