# 04 · 版本与验收记录（Versions & Acceptance Log）

> **核心原则**：**「代码已经写了（含自动测试/截图）」**与**「玩家体验已经成立（经你亲自评价认可）」**必须分列记录，严禁混为一谈。  
> **最后更新**：2026-12-01

---

## 一、如何回滚到任意历史基线

所有已打标版本均在 `E:\NEW Darker\DarkerRun` Git 仓库中可一键检出或比对：

```powershell
# 查看里程碑标签
git -C "E:\NEW Darker\DarkerRun" tag -l

# 对比当前改动与指定标签差异
git -C "E:\NEW Darker\DarkerRun" diff m8-elden-ui-complete --stat

# 切到安全回滚点（新建分支查看，不覆盖主线）
git -C "E:\NEW Darker\DarkerRun" checkout -b rollback-check <tag-name>
```

---

## 二、版本台账

| 版本 / 阶段 | Git Tag / Commit | 日期 | 代码与自动门禁状态（AI 核验） | 玩家体验认可状态（人类终审） | 证据路径与退步/遗留备注 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Legacy M0–M8** | `m8-elden-ui-complete` (`125e308`) | 2026-11-30 | ✅ UBT 0 错、`15/15` 自动化全绿、M1/M2/M4/M8 RTX 5070 1080p QA 0 报错 | ⚠️ **部分认可，需按五阶段收口**（UI 框架与幽暗地牢氛围较好；但无联网权威、无门交互、村民怪与现代监狱穿帮、营地不可建防线、无独立打包版） | [QA/M8/report.json](../../QA/M8/report.json)、[05_dungeon_umg.png](../../QA/M1/05_dungeon_umg.png)、[01_elden_hud_boss_status_skill.png](../../QA/M8/01_elden_hud_boss_status_skill.png) |
| **Stage 1（旧工程评估与四表建档）** | 待随本阶段收口提交 | 2026-12-01 | ✅ 已完成全仓资产/代码/截图拆解评估，锁定 PvPvE 联机权威 + 定点防御工事 + 幽暗地牢标准路线，落盘四份核心活文档 | ✅ **用户已拍板方向（A1 PvPvE / A2 定点防线+受控袭击 / A3 基于 DarkerRun 推进阶段 2）** | [01-project-goals-and-rules.md](01-project-goals-and-rules.md)、[02-assets-and-features-inventory.md](02-assets-and-features-inventory.md) |
| **Stage 2（画面/战斗/PvPvE 底座标准）** | 进行中 | 2026-12-01 | 🚧 开发中 | ⏳ 待交付固定机位截图、战斗视频与可重复短流程后由你评价 | 目标输出：`QA/Stage2/` |
| **Stage 3（真实冒险往返闭环）** | 未开始 | — | ⏳ | ⏳ | — |
| **Stage 4（营地防线受控袭击）** | 未开始 | — | ⏳ | ⏳ | — |
| **Stage 5（内容扩展与独立 PC 打包）** | 未开始 | — | ⏳ | ⏳ | — |

---

## 三、退步监控基线（后续每版必须逐项对比）

从阶段 2 定版起，每次新增内容都必须与以下基准对比，发现退步立即记入本表并优先修复：
1. **幽暗地牢固定机位画面**：材质 PBR 质感、光照层次、尺度与黑金 HUD 可读性不得低于阶段 2 基准图。
2. **第一人称手部/武器/战斗手感**：不出现盾牌遮眼、武器穿镜、荧光材质或受击无反馈。
3. **联网权威正确性**：新增交互/战斗/容器/建筑不得绕过 Server 权威或出现双端状态分叉。
4. **核心回归门禁**：UBT 0 Error、既有自动化测试零退步、隔离桌面 RTX 5070 1080p 0 禁用日志。
