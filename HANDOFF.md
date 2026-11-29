# DarkerRun 里程碑状态账本 (`HANDOFF.md`)

> 每次里程碑验收通过后更新（总行数保持在 160 行以内）。

## 1. 当前基线
- **工程路径**：`E:\NEW Darker\DarkerRun\DarkerRun.uproject`（UE 5.5.4）
- **当前阶段**：**M3 已验收打标 (`m3-combat-monsters`) → M4（终章）进行中**（三级营地 T1–T3 完整打造与按件铭纹词条 + 洞穴巨魔 Boss + 四张大地图全开放 + SFX005 音效）
- **一键试玩入口**：`E:\NEW Darker\DarkerRun\开始DarkerRun试玩.cmd`
- **原生编译命令**：`& "E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat" DarkerRunEditor Win64 Development "-Project=E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoHotReloadFromIDE -NoUBA -NoUbaLocal`
- **锁定设计**：单人完整闭环 | 硬核全掉仅保安全袋（Lv1 `2×2` / Lv2 `2×3` / Lv3 `3×3`）| 封匣铭纹永久升营地 + 按件词条锻造 | M3 人型敌兵 / M4 洞穴巨魔 Boss

## 2. 里程碑进度
- [x] **M0**：规范 UE 5.5.4 C++ 工程底座、直接 UBT 编译、Git 基线（`m0-baseline`）与 RTX 5070 隔离桌面双视角实机验收
- [x] **M1**：8m×8m 紧凑三级营地 `Hideout.umap`（基于 `Medieval/Meshes/Modular`）+ 统一中世纪 UMG HUD 与四图出击板（`m1-hideout-ui`）
- [x] **M2**：封匣双轨物品系统 + 网格背包/安全袋/仓库 + 双槽世代 RunID 原子撤离与硬核死亡闭环（`m2-items-extraction`）
- [x] **M3**：Dark 10817 多武器战斗打磨（武装剑+盾、双手战斧、刃体扫掠、体力/破防/45ms 顿帧）+ 3 种人型敌兵与可搜刮尸箱（`m3-combat-monsters`）
- [ ] **M4**：三级营地完整升级与 T1–T3 打造联动 + 洞穴巨魔 Boss + 4 张探险大地图正式接入

## 3. 变更日志
- `2026-11-30 | Init`：完成 Gemini + `gpt-6.2-astra` 联合架构规划并获用户拍板；建立 `AGENTS.md` / `GEMINI.md` / `HANDOFF.md`。
- `2026-11-30 | M0 PASS (m0-baseline)`：建好 `DarkerRun.uproject` + 双 C++ Target + 9 类核心资产与 2 处补齐依赖，原生 UBT 0 错误编译通过；RTX 5070 1080p 实机三图通过双脑终审（`804a383`）。
- `2026-11-30 | M1 PASS (m1-hideout-ui)`：完成 `DarkerRun -> VillagePlayer` 单向模块分层、8m×8m 三级营地 `Hideout.umap`、中世纪铁艺中文 UMG 与四图出击板；补齐返营转向角差断言与 Shipping 预览隔离并复验全绿（`7022f76`）。
- `2026-11-30 | M2 PASS (m2-items-extraction)`：完成 11 件物品、封匣战地强拆 vs 营地开匣、二维网格原子事务、负重减速、双槽世代存档与 RunID 幂等结算、硬核死亡与保底剑盾、真实升 Lv2 扩容及 16/16 实机断言；按 Astra 审计修补保底盾重复与活动战局开匣门禁，5/5 自动化全绿（`fb47a75`）。
- `2026-11-30 | M3 PASS (m3-combat-monsters)`：`gpt-6.2-sol` 迁入 `SM_GreatAxe` 并导入全部 23 段 Dark 10817 原版动画（35,593 项骨骼比对），落地 `UWeaponAnimProfile`、`UWeaponTraceComponent` 跨帧弧长细分扫掠、`UCombatAttributeComponent`（体力/破防/45ms 顿帧）与 3 种数据驱动人型敌兵（石廊盾卫/重装斧手/村庄匪徒，死后生成防重尸箱），M1/M2/M3 与原速/¼速慢放录屏全绿（`644b665`）。随后按 `gpt-6.2-astra` 审计补齐同刻盾身接触盾优先排序、显式挥击 ID、蒙太奇成功后扣体力及 `DarkerRun.M3.WeaponTraceContactPriority` 自动化测试，6/6 UE 自动化全绿。
