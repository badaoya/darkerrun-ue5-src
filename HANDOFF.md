# DarkerRun 里程碑状态账本 (`HANDOFF.md`)

> 每次里程碑验收通过后更新（总行数保持在 160 行以内）。

## 1. 当前基线（阶段 1 评估与四表建档完成 → 推进五阶段 PvPvE 标准样片）
- **工程路径**：`E:\NEW Darker\DarkerRun\DarkerRun.uproject`（UE 5.5.4）
- **历史基线 Tag**：`m8-elden-ui-complete`（M0–M8 单机原型全验收基线）
- **核心活文档（四份记录）**：
  - [01 · 项目目标与规则](docs/records/01-project-goals-and-rules.md)
  - [02 · 资产与功能清单](docs/records/02-assets-and-features-inventory.md)
  - [03 · 当前任务与已知问题](docs/records/03-current-tasks-and-issues.md)
  - [04 · 版本与验收记录](docs/records/04-versions-and-acceptance.md)
- **新锁定方向（2026-12-01 用户拍板）**：包含 PvP（PvPvE 撤离/攻防，自阶段 2 起按 Server 权威 + Replication 重构底座）| 定点可建防御工事 + 受控怪物袭击 | 以 `DarkerRun` 为起点按五阶段推进
- **一键试玩入口**：`E:\NEW Darker\DarkerRun\开始DarkerRun试玩.cmd`
- **原生编译命令**：`& "E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat" DarkerRunEditor Win64 Development "-Project=E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoHotReloadFromIDE -NoUBA -NoUbaLocal`

## 2. 里程碑进度
- [x] **M0**（`m0-baseline`）：规范 UE 5.5.4 C++ 工程底座、直接 UBT 编译、Git 基线与 RTX 5070 隔离桌面双视角实机验收
- [x] **M1**（`m1-hideout-ui`）：8m×8m 紧凑三级营地 `Hideout.umap`（Lv1/Lv2/Lv3）+ 统一中世纪铁艺中文 UMG 与出击板
- [x] **M2**（`m2-items-extraction`）：封匣双轨物品系统 + 网格背包/安全袋/仓库 + 双槽世代 RunID 原子撤离与硬核死亡闭环
- [x] **M3**（`m3-combat-monsters`）：Dark 10817 多武器战斗打磨（武装剑+盾、双手战斧、刃体扫掠、同刻盾优先、体力/破防/45ms 顿帧）+ 3 种人型敌兵与防重尸箱
- [x] **M4**（`m4-vertical-slice`）：三级双页打造台与 13 条 T1–T3 配方（按件铭纹词条锻造）+ 洞穴巨魔 Boss（83 骨骼动画/半血咆哮双锤/牵引回位）+ 四张探险大地图全开放 + 22/22 物品图标 + SFX005 音效收官
- [x] **M5**（`m5-ui-redesign`）：Dark and Darker 风格暗黑奇幻 UI/UX 全面视觉重制（23 张定制黑曜石浮雕/鎏金边角/拉丝锻铁/羽化丝带/槽位纹理 + 古典中文字体体系 `STZHONGS` / `Noto Sans SC` + 7 套 UMG 界面重构与 1080p GPU 实机逐张审图定版）
- [x] **M6**（`m6-elden-systems`）：无体力条战斗底座（盾牌减伤+独立架势破防+Q 键 14 武器固有战技防切装冷却+LeftAlt 三档负重闪避+出血/冻伤/猩红腐败异常与苔药涂油）+ 8 槽法环装备与 77 件物品（78/78 原版高精 PNG 图标）+ `+1~+5` 锻造石强化/四大质变/永久砥石与首领追忆图纸 + `v1/v2 → v3` 原子存档迁移
- [x] **M7**（`m7-monsters-3d`）：5 把精选 3D 武器 OBJ 导入与四大质变 PBR 材质实例 + 四图 20 种怪物与 4 位双阶段区域首领完整生态（墓穴骑士长/血誓牧首/失魂王/2200HP 洞穴巨魔）+ 跨进程重启尸体/GUID 持久验证与 15/15 自动化测试通过
- [x] **M8**（`m8-elden-ui-complete`）：UE5 UMG 1:1 对齐新版 `UIPreview` 法环极简黑金体系（无体力条左上残影血条/护符徽记/中下三异常条/左下 Q 战技实时冷却十字框/底部 Boss 血条、8 槽纸娃娃行囊、四页签锻造/强化/质变/追忆台、四图出征板与 20 怪「暗域图鉴」独立界面）+ 15/15 自动化与 M1/M2/M4/M8 RTX 5070 1080p 全量实机验收

## 3. 变更日志
- `2026-11-30 | Init`：完成 Gemini + `gpt-6.2-astra` 联合架构规划并获用户拍板；建立 `AGENTS.md` / `GEMINI.md` / `HANDOFF.md`。
- `2026-11-30 | M0 PASS (m0-baseline)`：建好 `DarkerRun.uproject` + 双 C++ Target + 核心资产与隔离桌面 QA 底座，原生 UBT 0 错误编译通过（`804a383`）。
- `2026-11-30 | M1 PASS (m1-hideout-ui)`：完成单向模块分层、8m×8m 三级营地 `Hideout.umap`、中世纪铁艺中文 UMG 与四图出击板；补齐返营转向角差断言与 Shipping 预览隔离（`7022f76`）。
- `2026-11-30 | M2 PASS (m2-items-extraction)`：完成 11 件物品、封匣战地强拆 vs 营地开匣、二维网格原子事务、负重减速、双槽世代存档与 RunID 幂等结算、硬核死亡与保底剑盾；按 Astra 审计修补保底盾重复与活动战局开匣门禁（`fb47a75`）。
- `2026-11-30 | M3 PASS (m3-combat-monsters)`：迁入 `SM_GreatAxe` 并导入 23 段 Dark 10817 原版动画，落地 `UWeaponAnimProfile`、`UWeaponTraceComponent` 跨帧弧长细分扫掠（含同刻盾优先与显式挥击 ID）、`UCombatAttributeComponent` 与 3 种人型敌兵（`3fd5eca`）。
- `2026-11-30 | M4 PASS (m4-vertical-slice)`：完成双页三级打造台与 13 条 T1–T3 配方（4 种 T3 铭纹词条穿脱与持久化验证）、洞穴巨魔 83 骨骼完整动画 + 半血咆哮双锤 + 22m 牵引回位、多层地牢与暗黑监狱正式迁入开放、22/22 物品 `Texture2D` 图标与 T3 巨盾第一人称视野优化、6 类 SFX005 + 10817 巨魔咆哮声接入，9/9 UE 自动化测试与 M1–M4 RTX 5070 隔离桌面全量回归零报错通过（`2a69065`）。
- `2026-11-30 | M5 PASS (m5-ui-redesign)`：Gemini 亲自重制全部 7 套 UMG 界面与视觉体系：生成并导入 23 张暗黑奇幻九宫格材质资产至 `/Game/Hideout/UI/Theme/`（黑曜石织锦面板、鎏金菱形分割线与标题横幅、锻铁/鎏金/猩红立体按钮、凹陷背包格与安全袋金格、金属槽液态血/体力条、羽化战斗丝带与地图渐变暗角）；切换全字库古典衬线体 `STZHONGS.TTF` + `Noto Sans SC Medium`；重构底部居中战斗 HUD、顶部悬浮 Boss 血条、战桌画框四图出征板、带 44px 稀有度图标的三栏打造台、带实时顶栏货币与单行负重的背包搜刮页、以及带 40px 图标列表的撤离/阵亡结算页。通过 9/9 UE 自动化测试及 M1/M2/M4 RTX 5070 1080p 隔离桌面实机零错复验。
- `2026-11-30 | M6 PASS (m6-elden-systems)`：落地无体力条战斗（`FCombatHitSpec` 统一结算、`GuardPoise` 跨双手切盾保残、14 武器 Q 固有战技与按 `SkillId` 持久冷却、`LeftAlt` 真实闪避与三档负重、出血/冻伤/猩红腐败与苔药涂油）、8 槽装备（头/胸/手/腿/主/副/双护符）、77 件物品与 78/78 高精 Dark PNG 图标导入、+1~+5 强化与厚重/锋利/鲜血/寒冷四大质变、永久砥石与首领追忆图纸事务、以及 `v1/v2 → v3` 原子存档迁移（含旧封匣 `TableVersion==1` 分表兼容）；经 Astra 审计修补 3 项 P1 后通过 0 错误编译、13/13 UE 自动化测试及 M1/M2/M4 隔离桌面实机回归。
- `2026-11-30 | M7 PASS (m7-monsters-3d)`：导入 5 把精选 `.obj` 武器（41–155 cm 规范尺度、刃面扫掠拟合误差 `< 3.5 cm`）并构建 Heavy/Keen/Blood/Frost 四大质变 PBR 材质实例；扩展 `FMonsterDefinition` 与 `DarkerMonsterPlacement` 落地四图 20 种怪物与 4 位双阶段区域首领（墓穴骑士长/血誓牧首/失魂王/2200HP 洞穴巨魔）及统一 `FindEngagedBoss` 血条绑定；通过 0 错误编译、15/15 UE 自动化测试、四图 Boss 实机双阶段交战+部分拾取+进程重启持久验证及 M1/M2/M4 全量回归（注：未从商业 Pak 提取新增版权角色，除洞穴巨魔外沿用模块化人形骨架，随时可 1 行替换独立 Boss 模型）。
- `2026-11-30 | M8 PASS (m8-elden-ui-complete)`：UE5 全部 UMG 界面 1:1 对齐新版 `UIPreview` 艾尔登法环极简黑金视觉与交互体系：左上红血条+金色扣血残影+护符徽记（彻底无体力条）、中下条件式出血/冻伤/猩红腐败累积条、左下 4 格 Q 战技实时倒计时十字框、底部区域 Boss 残影血条、8 槽法环纸娃娃行囊与 6 项面板、四页签秘铸锻造台（永久升级/装备锻造/+5强化与四大质变/首领追忆神兵献祭重铸）、四图首领出征板与全新 20 怪高清立绘 `UDarkerBestiaryWidget`；同步调优鲜血质变刀刃自发光防过曝，通过 0 错误编译、15/15 UE 自动化测试、M8 全套 6×1080p 真实 Slate 实机验收与 M1/M2/M4 全量回归。
