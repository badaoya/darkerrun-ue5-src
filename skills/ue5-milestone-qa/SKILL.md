---
name: "ue5-milestone-qa"
description: "当 DarkerRun 需要执行 UE 5.5.4 原生 UBT 编译、无头自动化测试、隔离桌面 RTX 5070 实机 GPU 截图/录屏验收，或完成里程碑双审放行时使用。不要用于纯文档修改或只读静态调研。"
---

# DarkerRun UE 5.5 编译与隔离桌面实机 QA 技能

> **渐进式披露**：仅在进入编译、自动化测试或实机 QA 阶段时加载本技能；契约细节按需参阅 `docs/agent-contracts.md`。

## 1. 前置检查
1. 确认未改动任何外部只读母本目录（`TavernDungeon`、`MiaoquTraining10817`、`Dark原版玩家动作_10817`、`UE_5.5` 等）。
2. 确认没有其他 `DarkerRun` QA 互斥锁或残留 `UnrealEditor.exe` 占用资产。
3. 确认单向依赖未被破坏：`Plugins/VillagePlayer` 不包含任何 `DarkerRun` 头文件。

## 2. 标准执行流程（由低成本到高成本）

### Step 1：原生 UBT 编译（必须带 `-NoUBA -NoUbaLocal`）
```powershell
& "E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat" DarkerRunEditor Win64 Development "-Project=E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoHotReloadFromIDE -NoUBA -NoUbaLocal
```
- 门禁：`exit_code == 0` 且 0 Error。失败后最多修复 3 轮，同类错连续 2 次即熔断上报。

### Step 2：无头自动化测试（快速逻辑门禁）
```powershell
python "E:\NEW Darker\DarkerRun\Scripts\run_qa_background.py" "E:\NEW Darker\DarkerRun\Scripts\verify_m8.ps1" -Phase automation
```
- 门禁：`DarkerRun.*` 全部 `Success`，用例总数 `>= 15`（不得少于当前基线），禁用日志命中数为 `0`。

### Step 3：隔离桌面 RTX 5070 实机 GPU 验收与核心回归
```powershell
# 调试期可拆跑 -Phase ui 或 -Phase combat；终验必须跑 -Phase all（含 M1/M2/M4 回归）
python "E:\NEW Darker\DarkerRun\Scripts\run_qa_background.py" "E:\NEW Darker\DarkerRun\Scripts\verify_m8.ps1" -Phase all
```
- 严禁直接裸跑 `verify_m*.ps1` 绕过 `run_qa_background.py` 私有桌面校验。
- 校验 `QA/M8/<run>/report.json`：`passed == true`、`isolatedDesktopVerified == true`、`gpu5070 == true`、所有截图为 `1920×1080`、`prohibited.Count == 0`。

### Step 4：独立双审与里程碑落盘
1. **Astra 独立只读审计**：按 `docs/agent-contracts.md` §3 启动 `gpt-6.2-astra`（`read-only`, `high`）审计 `git diff` 与日志，要求 `blocking_issues == 0`。
2. **Gemini 亲审视觉**：用 `read_file` 逐张审阅新产出的 `1920×1080` PNG 截图（战斗阶段加核验 MP4 与帧日志）。
3. **收口打标**：更新 `HANDOFF.md`（总行数 `<= 160`），提交 Git 并打里程碑 Tag。

## 3. 停止与熔断条件
- 达到 **3 轮修复上限** 或 **连续 2 次相同报错** 时立即停止，输出原始日志路径与报错摘要。
- 发现 `verify_m*.ps1` 被弱化、测试被跳过、或核心锁定设计被降级时，直接判定 `FAIL` 并阻断放行。
