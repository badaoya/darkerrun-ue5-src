# DarkerRun 里程碑状态账本 (`HANDOFF.md`)

> 每次里程碑验收通过后更新（总行数保持在 160 行以内）。

## 1. 当前基线
- **工程路径**：`E:\NEW Darker\DarkerRun\DarkerRun.uproject`（UE 5.5.4）
- **当前阶段**：**M1 已验收打标 (`m1-hideout-ui`) → M2 本地验收候审**。M2 Tag 留待 Gemini 与 Astra 终审。
- **一键试玩入口**：`E:\NEW Darker\DarkerRun\开始DarkerRun试玩.cmd`
- **原生编译命令**：`& "E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat" DarkerRunEditor Win64 Development "-Project=E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoHotReloadFromIDE -NoUBA -NoUbaLocal`
- **锁定设计**：单人完整闭环 | 硬核全掉仅保安全袋（Lv1 `2×2` / Lv2 `2×3` / Lv3 `3×3`）| 封匣铭纹永久升营地 + 按件词条锻造 | M3 人型敌兵 / M4 洞穴巨魔 Boss

## 2. 里程碑进度
- [x] **M0**：规范 UE 5.5.4 C++ 工程底座、直接 UBT 编译、Git 基线（`m0-baseline`）与 RTX 5070 隔离桌面双视角实机验收
- [x] **M1**：8m×8m 紧凑三级营地 `Hideout.umap`（基于 `Medieval/Meshes/Modular`）+ 统一中世纪 UMG HUD 与四图出击板（`m1-hideout-ui`）
- [ ] **M2**：封匣、网格行囊、双槽结算、硬核死亡与三级营地升级已接入。双脑终审和 Tag 待完成。
- [ ] **M3**：Dark 10817 多武器战斗打磨（武装剑+盾、双手战斧、刃体扫掠、体力/格挡起落）+ 2–3 种人型敌兵
- [ ] **M4**：三级营地完整升级与 T1–T3 打造联动 + 洞穴巨魔 Boss + 4 张探险大地图正式接入

## 3. 变更日志
- `2026-11-30 | Init`：完成 Gemini + `gpt-6.2-astra` 联合架构规划并获用户拍板；建立 `AGENTS.md` / `GEMINI.md` / `HANDOFF.md`。
- `2026-11-30 | M0 PASS (m0-baseline)`：建好 `DarkerRun.uproject` + 双 C++ Target + 9 类核心资产与 2 处补齐依赖，原生 UBT (`-NoUBA -NoUbaLocal`) 0 错误编译通过；RTX 5070 1080p 实机三图通过 Gemini + Astra 终审（`804a383`）。
- `2026-11-30 | M1 PASS (m1-hideout-ui)`：`gpt-6.2-sol` 完成 `DarkerRun -> VillagePlayer` 单向模块分层、8m×8m 三级营地 `Hideout.umap`（Lv1 木案 / Lv2 锻炉剑架红毯 / Lv3 吊灯双墙炬雕花盾）、中世纪铁艺中文 UMG（彻底替代 `DrawRect`）与四图出击板（地牢 + 户外村庄转正可出击），按 `gpt-6.2-astra` 审计补齐返营转向角差断言（`yaw 0.0 -> 6.0, delta 6.0`）与 Shipping 预览隔离并复验 `verify_m1.ps1` 全绿（6×1080p 主图 + 4 巡检图零 Error/Ensure）。
- `2026-11-30 | M2 本地候审`：地牢撤离、守卫击杀、重开进程重放 RunID、村庄撤离与升至 Lv2 由 RTX 5070 隔离桌面运行验证。Lv3 消耗、扩容和保留物品 GUID 走 UE 自动化。结果见 [M2 报告](QA/M2/report.json)、[M1 回归](QA/M1/report.json) 和 [事务测试日志](Saved/Logs/M2-automation.log)。

## 4. M2 试玩与复测

- 按 `Tab` 打开行囊，按 `E` 打开营地仓箱或探险宝箱。拖拽时按 `R` 旋转。右键快速转移，`Shift + 右键` 优先收进安全袋。探险中可用 `4` 或在行囊内右键使用绷带。
- 营地仓库或打造台可领保底铁剑盾。安全袋里的主手也计入已有装备。真实升级消耗铭纹与金币，开发预览只改当前房间展示。
- 游戏读取校验通过的最高存档世代。探险中重启会回到对应地图，并恢复该战局的随身物品、宝箱和生命。首次升级 v1 存档时保留旧档。
- 实机复测使用 `python Scripts/run_qa_background.py Scripts/verify_m2.ps1` 和 `python Scripts/run_qa_background.py Scripts/verify_m1.ps1`。M2 的三次进程共用独立测试档，截图和原始日志在 `QA/M2`。
