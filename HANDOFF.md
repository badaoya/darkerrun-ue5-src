# DarkerRun 里程碑状态账本 (`HANDOFF.md`)

> 每次里程碑验收通过后更新（总行数保持在 160 行以内）。

## 1. 当前基线
- **工程路径**：`E:\NEW Darker\DarkerRun\DarkerRun.uproject`（UE 5.5.4）
- **当前阶段**：**M0 本地实机验收通过，待 Gemini + `gpt-6.2-astra` 终审**。
- **锁定设计**：单人完整闭环 | 硬核全掉仅保安全袋（Lv1 `2×2` / Lv2 `2×3` / Lv3 `3×3`）| 封匣铭纹永久升营地 + 按件词条锻造 | M3 人型敌兵 / M4 洞穴巨魔 Boss

## 2. 里程碑进度
- [ ] **M0**：UE 5.5.4 直接 UBT 编译、Git 基线、双视角剑盾实机复现。终审通过后打 `m0-baseline`。
- [ ] **M1**：8m×8m 紧凑三级营地 `Hideout.umap`（基于 `Modular_Rural_Cabin`）+ 统一中世纪 UMG HUD 与出击板
- [ ] **M2**：封匣双轨物品系统 + 网格背包/安全袋/仓库 + 撤离 RunID 原子结算与死亡闭环
- [ ] **M3**：Dark 10817 多武器战斗打磨（武装剑+盾、双手战斧、刃体扫掠、体力/格挡起落）+ 2–3 种人型敌兵
- [ ] **M4**：三级营地完整升级与 T1–T3 打造联动 + 洞穴巨魔 Boss + 4 张探险大地图正式接入

## 3. 变更日志
- `2026-11-30 | Init`：完成 Gemini + `gpt-6.2-astra` 联合架构规划并获用户拍板；建立 `AGENTS.md` / `GEMINI.md` / `HANDOFF.md`。
- `2026-11-30 | M0 QA`：直接 UBT 附加 `-NoUBA -NoUbaLocal` 编译返回 0。隔离桌面由 RTX 5070（D3D12）运行 `/Game/DepthsBelow/Maps/Map_Main`，验证第一人称待机、右键举盾及 `V` 切换第三人称。

## 4. M0 实机复验

在仓库根目录运行 `python Scripts/run_qa_background.py Scripts/verify_m0.ps1`。启动器使用 Windows PowerShell 和安装了 `pywin32` 的 Python。截图与 `report.json` 位于 `QA/M0/`，本轮日志位于 `Saved/Logs/DarkerRun.log`。

首次启动暴露了两个迁移遗漏。从只读 `TavernDungeon/Content` 按原路径复制以下文件至本仓库的 `Content/`，校验源文件与副本的 SHA-256 一致：

- `Raw2/DarkSource_Skeleton.uasset`
- `Modular_Rural_Cabin/Textures/Tiling/Fabric_Detail_Normal.uasset`

复验找到 `Dark 10817 player` 和 `Dungeon duel ready`，三个禁止日志项均为 0，进程正常退出。剩余 4 条运行警告来自 Unreal Trace Server 启动权限和 Plastic SCM、VisionOS 图标缺失，完整内容见本地报告。
