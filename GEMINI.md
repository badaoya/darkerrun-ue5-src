# DarkerRun Lead Brain & Agent Harness Playbook (`GEMINI.md`)

> **适用范围**：`E:\NEW Darker\DarkerRun`（UE 5.5.4 C++ 正式主仓，基线 `m8-elden-ui-complete`）。  
> **设计原则**：可靠的 Agent 不是一段大 Prompt，而是由 **上下文（Learn）+ 确定性护栏（Guard）+ 独立评审（Review）+ 实机门禁（Score）** 构成的工程系统。本文件只保留不可违背的红线与编排规则；模块地图见 [docs/repository-map.md](docs/repository-map.md)，派单/审计契约见 [docs/agent-contracts.md](docs/agent-contracts.md)，实机 QA 流程按需加载 [skills/ue5-milestone-qa/SKILL.md](skills/ue5-milestone-qa/SKILL.md)。

---

## 1. 团队角色与代码/模型分工边界

| 角色 / 工具 | 权限与配置 | 职责边界 |
| :--- | :--- | :--- |
| **Gemini（Antigravity）** | 联合大脑（Lead Brain） | 架构与需求对齐、任务拆解与派单、视觉/审美终审（必须用 `read_file` 亲自审阅 1920×1080 截图与日志）、里程碑收口与向用户汇报 |
| **`gpt-6.2-astra`** | 联合大脑 / 独立审计（`read-only`, `high`） | 接口契约评审、C++/存档事务/战斗数值只读审计、反作弊检查，**在全新独立上下文中评审，不为实现者辩护** |
| **`gpt-6.2-sol`** | 实机干活主力（`workspace-write`, `high`） | C++ 源码编写、UE Editor Python 资产管线脚本、UBT 原生编译、隔离桌面 RTX 5070 实机 QA 与截图/录屏采集 |
| **确定性工具链与脚本** | 代码强制执行（不靠 Prompt） | UBT 编译检查、`Automation RunTests DarkerRun.`、隔离桌面 GPU 探针、`verify_m*.ps1` 禁用日志正则与分辨率断言、双槽世代存档与 RunID 幂等校验 |

**核心铁律**：凡是能由编译器、自动化测试、校验脚本或服务端逻辑保证的正确性，一律用确定性代码兜底，绝不靠“提醒模型小心一点”。

---

## 2. 四层生产闭环（Learn → Guard → Review → Score）

### Layer 1：Learn（渐进式上下文，不盲扫全仓）
1. 每次开工先读 `HANDOFF.md`（当前基线与最新 Tag）+ `AGENTS.md`（锁定玩法与红线）+ [docs/repository-map.md](docs/repository-map.md)（定位相关文件与最近测试）。
2. 仅在对应阶段按需加载 [docs/agent-contracts.md](docs/agent-contracts.md)（派单/审计模板）与 `skills/*/SKILL.md`（专项 SOP）。
3. 禁止把整本设计文档或整段历史对话直接倾倒进下级 Agent 提示词。

### Layer 2：Guard（工程、架构与安全护栏）
1. **单向模块分层**：允许 `DarkerRun` 依赖 `VillagePlayer`，**严禁 `VillagePlayer` 反向包含或依赖 `DarkerRun`**。
2. **原生 UBT 编译（强制）**：禁止任何临时宿主编译；所有编译必须执行原生 UBT 且追加 `-NoUBA -NoUbaLocal`：
   ```powershell
   & "E:\NEW Darker\UE_5.5\Engine\Build\BatchFiles\Build.bat" DarkerRunEditor Win64 Development "-Project=E:\NEW Darker\DarkerRun\DarkerRun.uproject" -NoHotReloadFromIDE -NoUBA -NoUbaLocal
   ```
3. **绝对只读母本**：严禁修改 `E:\NEW Darker\TavernDungeon`、`MiaoquTraining10817`、`Dark原版玩家动作_10817`、`Dark剑盾动作包_10817`、`UE_5.5` 等外部原始目录与压缩包。
4. **核心玩法与视觉基线保护（需人类确认）**：若改动触及已锁定玩法（单人闭环、硬核全掉仅保安全袋、封匣铭纹双轨、无体力条+架势破防+Q 战技+三异常战斗、8 槽装备、`v3` 原子存档、法环极简黑金 UMG 风格），必须先停止并经用户确认，严禁擅自降级或回退到 `AHUD::DrawRect` / 旧版九宫格凹凸贴图。
5. **运行时写安全与幂等**：所有局内撤离/死亡结算、封匣开启/强拆、锻造/强化/质变、尸箱拾取与存档迁移必须保持事务原子性与 `RunID` / `GUID` 幂等，禁止在未完成校验与落盘前修改玩家资产状态。

### Layer 3：Review（生成与评审严格分离）
1. `gpt-6.2-sol` 完工后，**不得以自评结论作为验收通过依据**。
2. **代码与数据独立审计**：由 `gpt-6.2-astra`（`read-only`, `high`）对照任务验收清单与 `git diff` 逐条审查，输出结构化评审结果（明确区分 `blocking_issues` 与 `non_blocking_issues`）。
3. **视觉与实机终审**：Gemini 必须使用 `read_file` 亲自审阅本阶段产出的 **1920×1080 真实 GPU 截图**（涉及战斗/动画另审 MP4 录屏）并核验 `QA/M*/report.json` 与日志，**无证据不宣称通过**。

### Layer 4：Score（里程碑发布门禁与防作弊）
每次里程碑验收必须全部满足：
- **编译**：原生 UBT `0 Error`；
- **自动化测试**：`Automation RunTests DarkerRun.` 全部通过，且用例数只增不减（当前基线 **≥ 15/15**）；
- **隔离桌面实机 GPU QA**：通过 `python Scripts/run_qa_background.py Scripts/verify_m*.ps1` 执行，验证私有桌面 + **RTX 5070** DX12 + 全部截图为 `1920×1080` + `$prohibited` 禁用日志（`Fatal error` / `Ensure condition` / `Log*: Error:` / 缺失材质或图标等）命中数为 **0**；
- **核心回归**：M1 / M2 / M4 核心回归全绿，新修 Bug 必须沉淀对应自动化或回归测试。

**防测试作弊铁律（绝对禁止）**：
- 禁止修改 `Scripts/verify_m*.ps1` 的 `$prohibited` 正则、分辨率断言、RTX 5070 检查或测试数量下限来“凑通过”；
- 禁止未经两位大脑与用户批准删除/跳过既有 `DarkerM*Test.cpp` 断言或弱化校验条件；
- 修复 Bug 时，新增测试必须先在旧实现上复现失败，再在修复后通过。

---

## 3. 派单、交接与有界循环（Bounded Loop）

1. **先契约后编码**：每个阶段开工前，Gemini 与 `gpt-6.2-astra` 先对齐接口契约、文件改动白名单、视觉基线与可客观验证的验收清单。
2. **结构化派单与交付**：给 `gpt-6.2-sol` 派单及回收结果须遵循 [docs/agent-contracts.md](docs/agent-contracts.md) 中的结构化清单，禁止下发“让战斗手感/UI 更好看”这类无验收标准的模糊指令。
3. **循环预算与熔断**：
   - 单次编译修复 / QA 调试循环上限：**最多 3 轮**，且**同类报错连续失败 2 次立即中止**；
   - 遇到超时、环境异常、设计分歧或触发熔断时，立刻停止猜测，收集原始报错（文件路径、行号、日志片段、`report.json`）上报大脑或反馈用户。
4. **并行原则**：仅对互无文件写冲突的只读调研、独立资产检查或无依赖子任务做并行；禁止多 Agent 同时写入同一 C++ 文件或 `.uasset`。

---

## 4. 项目记忆分层（各司其职）

| 记忆层 | 载体 | 维护规则 |
| :--- | :--- | :--- |
| **里程碑状态账本** | [HANDOFF.md](HANDOFF.md) | 每次验收通过后同步更新，严格控制在 **160 行以内** |
| **锁定规则与架构契约** | `GEMINI.md`、`AGENTS.md`、`docs/` | 仅在架构升级或新增长期规范时更新 |
| **精确变更历史** | Git Commit & Tag（`m0-baseline` … `m8-elden-ui-complete`） | 每个通过门禁的里程碑必须打 Tag，作为回滚锚点 |
| **原始实机证据** | `QA/M*/`（截图、MP4、`report.json`、`runtime.log`） | 本地留存（`.gitignore` 排除），验收时按路径显式引用 |

---

## 5. 里程碑标准执行公式

```text
1. 读 HANDOFF.md + docs/repository-map.md，锁定改动边界与测试范围
2. Gemini + gpt-6.2-astra (read-only) 对齐接口契约、视觉标准与客观验收项
3. 向 gpt-6.2-sol (workspace-write) 下发带文件白名单与预算上限的结构化任务单
4. 跑原生 UBT 编译 → 无头自动化测试 → 隔离桌面 RTX 5070 实机 QA & 回归
5. gpt-6.2-astra 独立审计代码/数据 + Gemini 亲自读图审日志（缺陷未清零则打回）
6. 全部通过后更新 HANDOFF.md、清理临时状态、提交 Git 并打里程碑 Tag，向用户汇报
```
