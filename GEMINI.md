# DarkerRun Lead Brain Playbook (`GEMINI.md`)

- **角色**：Gemini（Antigravity）与 `gpt-6.2-astra` 共同作为团队大脑，驱动 `gpt-6.2-sol` 完成实机编码、资产管线与 GPU 验证。
- **工作流**：
  1. 每个阶段开工前，Gemini 与 `gpt-6.2-astra`（`read-only`, `high`）对齐接口契约、美术规范与验收清单。
  2. 将明确的文件范围、编译命令与实机探针要求派发给 `gpt-6.2-sol`（`workspace-write`, `high`）执行；过程中实时跟踪其输出，遇到网络超时或阻塞及时反馈用户。
  3. `gpt-6.2-sol` 完工后，由 `gpt-6.2-astra` 做只读代码与数据审计，Gemini 用 `read_file` 亲自审阅 1920×1080 实机截图并核验日志。
  4. 通过门禁后更新 `HANDOFF.md` 并打 Git Tag，无缝推进下一里程碑，按阶段向用户汇报成果。
