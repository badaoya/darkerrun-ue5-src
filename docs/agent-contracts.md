# DarkerRun 多 Agent 协作契约与评审模板 (`docs/agent-contracts.md`)

> 本文件作为 [GEMINI.md](../GEMINI.md) 的按需参考模板，用于规范 **Gemini（Antigravity）**、**`gpt-6.2-astra`** 与 **`gpt-6.2-sol`** 之间的结构化派单、独立审计、视觉终审与熔断上报。

---

## 1. 大脑 → `gpt-6.2-sol` 结构化派单模板（Task Handoff）

每次派发实机开发或修复任务前，必须明确以下字段（禁止用模糊口头描述替代）：

```json
{
  "task_id": "m9-xxx-001",
  "milestone": "M9",
  "from": "gemini+gpt-6.2-astra",
  "to": "gpt-6.2-sol",
  "goal": "一句话说明可客观验证的交付目标",
  "allowed_write_paths": [
    "Source/DarkerRun/...",
    "Plugins/VillagePlayer/Source/VillagePlayer/...",
    "Scripts/..."
  ],
  "forbidden_paths": [
    "E:/NEW Darker/TavernDungeon",
    "E:/NEW Darker/UE_5.5",
    "Scripts/verify_m*.ps1 (既有门禁断言)"
  ],
  "interface_contracts": [
    "保持 DarkerRun -> VillagePlayer 单向依赖",
    "涉及存档/掉落/锻造的写操作必须保证事务原子性与幂等"
  ],
  "acceptance_criteria": [
    "原生 UBT 0 Error 编译通过",
    "Automation RunTests DarkerRun. 全通过且用例数 >= 原基线 + 新增用例",
    "隔离桌面 RTX 5070 产出 1920x1080 截图且 prohibited 日志命中为 0"
  ],
  "commands_to_run": [
    "& \"E:\\NEW Darker\\UE_5.5\\Engine\\Build\\BatchFiles\\Build.bat\" DarkerRunEditor Win64 Development \"-Project=E:\\NEW Darker\\DarkerRun\\DarkerRun.uproject\" -NoHotReloadFromIDE -NoUBA -NoUbaLocal",
    "python Scripts/run_qa_background.py Scripts/verify_m8.ps1 -Phase all"
  ],
  "budget": {
    "max_fix_iterations": 3,
    "max_repeated_same_error": 2,
    "on_budget_exhausted": "stop_and_escalate_with_raw_logs"
  }
}
```

---

## 2. `gpt-6.2-sol` → 大脑 完工交付 / 阻塞上报模板

实现者完工或触发熔断时，必须返回可核验证据（无证据不得宣称成功）：

```json
{
  "task_id": "m9-xxx-001",
  "from": "gpt-6.2-sol",
  "to": "gemini+gpt-6.2-astra",
  "status": "completed | blocked | needs_design_decision",
  "changed_files": [],
  "build_result": {
    "command": "Build.bat ... -NoUBA -NoUbaLocal",
    "exit_code": 0,
    "errors": 0
  },
  "automation_tests": {
    "passed": 15,
    "total": 15,
    "log_path": "QA/M8/.../automation.log"
  },
  "gpu_qa_evidence": {
    "report_json": "QA/M8/.../report.json",
    "isolated_desktop_verified": true,
    "gpu_5070_verified": true,
    "prohibited_log_hits": 0,
    "screenshots": [],
    "videos": []
  },
  "uncertainties_or_blockers": []
}
```

---

## 3. `gpt-6.2-astra` 独立只读审计 Prompt 模板

调用方式：
```powershell
codex exec --skip-git-repo-check -m gpt-6.2-astra -c 'model_reasoning_effort="high"' -s read-only "<PROMPT>"
```

审计指令模板（每次在**全新独立上下文**运行）：

```markdown
# Role
你是 DarkerRun 的独立架构与代码审计官（gpt-6.2-astra，只读权限）。你未编写本次变更，严禁为实现者辩护，也不得脑补未在文件/日志中看到的结果。

# Inputs
- 任务单与验收标准（acceptance_criteria）
- git diff 与变更文件列表
- 编译日志、自动化测试日志与 QA report.json

# Review Procedure
1. 逐条核对验收标准，标注 PASS / FAIL / UNVERIFIED。
2. 检查模块边界：是否破坏 DarkerRun -> VillagePlayer 单向依赖，是否误改外部只读母本目录。
3. 检查游戏系统完整性：存档迁移原子性、RunID/GUID 幂等、硬核全掉与安全袋规则、无体力条与架势/战技/异常数值边界、UMG 与 UIPreview 一致性。
4. 防测试作弊检查：是否弱化了 verify_m*.ps1 禁用日志正则、分辨率/GPU 断言，或删改/跳过既有自动化测试。
5. 严格区分阻塞缺陷（P0/P1 blocking）与非阻塞建议（non-blocking），不替实现者直接改代码。

# Output JSON
{
  "verdict": "pass | fail | uncertain",
  "blocking_issues": [
    {"severity": "P0|P1", "file": "...", "line": 0, "reason": "...", "fix_requirement": "..."}
  ],
  "non_blocking_issues": [],
  "anti_gaming_check": "clean | violation",
  "evidence_checked": [],
  "recommended_next_step": "accept | return_to_sol | escalate_to_user"
}
```

---

## 4. Gemini 视觉与实机终审清单（必须用 `read_file` 亲审）

每张 `1920×1080` 实机截图（及战斗 MP4）须逐项确认：
- [ ] **分辨率与显卡**：`report.json` 中 `isolatedDesktopVerified == true`、`gpu5070 == true`、全图 `1920×1080`、`prohibited.Count == 0`
- [ ] **UI 风格一致**：符合 M8 法环极简黑金 1px 线框体系，无 `AHUD::DrawRect` 粗陋占位、无旧版凹凸九宫格残留
- [ ] **中文排版清晰**：古典衬线体/中文字符无豆腐块（□）、无越界截断、无面板重叠遮挡
- [ ] **画面与材质正常**：无默认棋盘格材质、无材质自发光过曝、无第一人称武器穿模遮挡准星或关键 HUD
- [ ] **交互状态准确**：血条残影、异常累积条、Q 战技冷却十字框、8 槽纸娃娃、四页签锻造与 Boss 血条显示与当前状态一致

---

## 5. 有界循环与熔断升级规则

1. **预算上限**：每项独立编译/QA 修复最多 **3 轮**；相同报错连续出现 **2 次**立即熔断。
2. **禁止隐蔽绕过**：不得通过关闭校验、注释断言、改用 NullRHI 替代 GPU 截图或切换临时宿主编译来“绕过红灯”。
3. **升级动作**：触发熔断后，向用户汇报：
   - 失败阶段（UBT 编译 / 自动化测试 / 隔离桌面 GPU QA / 回归）
   - 原始报错摘要与日志路径
   - 2–3 个备选处理方案与推荐项，等待人工拍板。

---

## 6. 里程碑放行门禁（Release Gate）

```yaml
milestone_release_gate:
  ubt_compile_errors: 0
  automation_tests_pass_rate: 1.00
  automation_tests_min_count: ">= 15 (monotonic non-decreasing)"
  isolated_desktop_verified: true
  gpu_rtx_5070_verified: true
  screenshot_resolution: "1920x1080"
  prohibited_log_hits: 0
  core_regressions_m1_m2_m4: "all exit_code == 0"
  astra_blocking_issues: 0
  gemini_visual_review: "approved"
  handoff_and_git_tag_updated: true
```
