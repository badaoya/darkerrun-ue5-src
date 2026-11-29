# DarkerRun 里程碑状态账本 (`HANDOFF.md`)

> 每次里程碑验收通过后更新（总行数保持在 160 行以内）。

## 1. 当前基线
- **工程路径**：`E:\NEW Darker\DarkerRun\DarkerRun.uproject`（UE 5.5.4）
- **当前阶段**：**M2 已验收打标 (`m2-items-extraction`) → M3 进行中**（100% Dark 10817 多武器战斗打磨 + 刃体扫掠/体力破防 + 3 种人型敌兵怪物系统）
- **一键试玩入口**：`E:\NEW Darker\DarkerRun\开始DarkerRun试玩.cmd`
- **原生编译命令**：`& "E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat" DarkerRunEditor Win64 Development "-Project=E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoHotReloadFromIDE -NoUBA -NoUbaLocal`
- **锁定设计**：单人完整闭环 | 硬核全掉仅保安全袋（Lv1 `2×2` / Lv2 `2×3` / Lv3 `3×3`）| 封匣铭纹永久升营地 + 按件词条锻造 | M3 人型敌兵 / M4 洞穴巨魔 Boss

## 2. 里程碑进度
- [x] **M0**：规范 UE 5.5.4 C++ 工程底座、直接 UBT 编译、Git 基线（`m0-baseline`）与 RTX 5070 隔离桌面双视角实机验收
- [x] **M1**：8m×8m 紧凑三级营地 `Hideout.umap`（基于 `Medieval/Meshes/Modular`）+ 统一中世纪 UMG HUD 与四图出击板（`m1-hideout-ui`）
- [x] **M2**：封匣双轨物品系统 + 网格背包/安全袋/仓库 + 双槽世代 RunID 原子撤离与硬核死亡闭环（`m2-items-extraction`）
- [ ] **M3**：Dark 10817 多武器战斗打磨（武装剑+盾、双手战斧、刃体扫掠、体力/格挡起落）+ 3 种人型敌兵
- [ ] **M4**：三级营地完整升级与 T1–T3 打造联动 + 洞穴巨魔 Boss + 4 张探险大地图正式接入

## 3. 变更日志
- `2026-11-30 | Init`：完成 Gemini + `gpt-6.2-astra` 联合架构规划并获用户拍板；建立 `AGENTS.md` / `GEMINI.md` / `HANDOFF.md`。
- `2026-11-30 | M0 PASS (m0-baseline)`：建好 `DarkerRun.uproject` + 双 C++ Target + 9 类核心资产与 2 处补齐依赖，原生 UBT 0 错误编译通过；RTX 5070 1080p 实机三图通过 Gemini + Astra 终审（`804a383`）。
- `2026-11-30 | M1 PASS (m1-hideout-ui)`：完成 `DarkerRun -> VillagePlayer` 单向模块分层、8m×8m 三级营地 `Hideout.umap`、中世纪铁艺中文 UMG 与四图出击板（地牢 + 村庄可出击）；补齐返营转向角差断言与 Shipping 预览隔离并复验全绿（`7022f76`）。
- `2026-11-30 | M2 PASS (m2-items-extraction)`：`gpt-6.2-sol` 完成 11 件物品与图标、6×5 背包 / 2×2~3×3 安全袋 / 10×10 仓库 / 装备槽 / 宝箱原子容器事务、封匣战地强拆（毁铭纹取轻料）vs 营地开匣（保铭纹）、负重减速（15.55kg 实测 -3.55%）、双槽世代存档与 RunID 幂等结算、硬核死亡全掉仅保安全袋 + 保底铁剑盾、真实升 Lv2 扩容及 16/16 实机断言与 11 张 1080p 图（`afe60b0`）。随后按 `gpt-6.2-astra` 审计补齐“留盾失剑不重复发盾”“活动战局拦截营地开匣”与禁用主按钮字色对比度，5/5 UE 自动化测试全通过。
