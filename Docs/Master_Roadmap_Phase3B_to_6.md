# MobaDemo 总路线图与跨阶段协作治理（Phase 3B → Phase 6）

> **用途**：本文件是交给 **ChatGPT（Codex / 桌面端）** 按序推进 `MobaDemo` 至完整可玩 MOBA Demo 的总纲领。
> **工程根目录**：`H:\UE5\Unreal Projects\MobaDemo`
> **引擎版本**：Unreal Engine 5.9（`BuildSettingsVersion.Latest`、`EngineIncludeOrderVersion.Latest`）
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`

---

## 1. 全阶段推进路线图（严格按依赖顺序串行推进）

| 阶段 | Spec 文档 | 核心交付物 | 关键前置依赖 |
| :--- | :--- | :--- | :--- |
| **Phase 3B** | [Phase3B_ChatGPT_Spec.md](./Phase3/Phase3B_ChatGPT_Spec.md) | `Shield` / `AbilityPower` 属性、泉水回血与塔后血包、补刀金币/等级经验/6 格装备商店 RPC、中立野怪（河蟹/精英怪）与 Buff | Phase 3A `OnCombatReward` / `OnUnitDamaged` |
| **Phase 4** | [Phase4_ChatGPT_Spec.md](./Phase4/Phase4_ChatGPT_Spec.md) | 中路 4 段草丛隐身与攻击显形、Dedicated Server `10 Hz` 视野系统 + `IsNetRelevantFor` 真断流防透视、客户端战争迷雾 RenderTarget | Phase 3A/3B 全部单位接通 `IMobaCombatUnitInterface` |
| **Phase 5A** | [Phase5A_ChatGPT_Spec.md](./Phase5/Phase5A_ChatGPT_Spec.md) | `UMobaHeroDefinition` 多英雄数据底座、1v1 选人阶段、通用召唤物基类 `AMobaSummonCharacter`、**英雄 1：心魔六耳（`Wukong_Infernal`）** | Phase 3B `Shield` 吸收钩子、Phase 4 视野注册 |
| **Phase 5B** | [Phase5B_ChatGPT_Spec.md](./Phase5/Phase5B_ChatGPT_Spec.md) | **英雄 2：海诺（`Gideon` + 法杖）**——远程/近战双形态切换、命运印记联动飞矛、时空锚点记录与命运回溯 | Phase 3B `AbilityPower`、Phase 5A 选人与技能预览扩展 |
| **Phase 5C** | [Phase5C_ChatGPT_Spec.md](./Phase5/Phase5C_ChatGPT_Spec.md) | **英雄 3：米莱狄（`Gadget` + 地面仆从 + 飞行器）**——5 只上限机械仆从军团、Q 二段分裂飞行器、W 3 层充能、E 锁人/锁塔累计引爆 | Phase 5A `AMobaSummonCharacter` 与上限管理器 |
| **Phase 6** | [Phase6_ChatGPT_Spec.md](./Phase6/Phase6_ChatGPT_Spec.md) | 实时小地图（对接 Phase 4 视野断流）、胜负后“再来一局/返回选人”闭环、音效插槽整理、调试作弊命令、全流程双局 2P PIE 总验收 | 全部系统完备 |

---

## 2. 跨阶段工程治理与容错规范（ChatGPT 必读）

### 2.1 `Docs/Progress_Ledger.md` 台账机制
1. **开工必读**：每开始一个 Phase 前，先读取 [Progress_Ledger.md](./Progress_Ledger.md)，以**台账中记录的最新实际类名、资产路径和契约变更**为准，不要盲目假设前序阶段未曾微调。
2. **收工必记**：每通过一个 Phase 的全部验收门禁后，必须立即更新 `Progress_Ledger.md` 对应章节，如实记录：
   - 新增/修改的 C++ 类与关键函数签名；
   - 创建或调整的蓝图/DataAsset/GE/UMG/Montage 资产路径；
   - 若对前序阶段接口做了增量扩展或重构（Contract Deltas），必须写明原因与影响面；
   - 编译结果与 2P PIE 验证日志/截图路径。

### 2.2 可拓展性与「允许小范围重构前序代码」原则（Extensibility & Scoped Refactor）
- 各份 Spec 中的类名、函数名、参数列表属于**推荐契约**；如在实际编码时发现更稳健的拆分方式（例如把商店背包拆成 `UMobaInventoryComponent` 挂在 `AMobaPlayerState` 上，或将 `AMobaGameMode` 的定时逻辑拆给子组件），**允许调整并在 `Progress_Ledger.md` 记明**。
- 当后续 Phase 发现前序代码需要联动升级时（典型案例：Phase 4 开启 `IsNetRelevantFor` 后，需补强 Phase 3A 小兵重进视野的幂等表现绑定；Phase 5A 加入 `HeroSelect` 后，需修改 `AMobaGameMode` 延后首帧 Pawn 生成），**允许小范围修改前序源码**，但必须满足：
  1. 最小改动原则，严禁推倒重写已通过验收的模块；
  2. 严守 `AGENTS.md` 红线（Hero ASC 必须在 `PlayerState`、非玩家单位挂自身、伤害必走 `IncomingDamage` Meta Attribute、无 `ConstructorHelpers`、无 `SNew`、无 `NetMulticast` 持续状态特效、无 `Tick` `Reliable` RPC）；
  3. 改完后**必须重跑被触及前序阶段的回归用例**，确保旧功能零退化。

### 2.3 资产与运行容错原则（Fault Tolerance）
1. **资产加载核查与回退**：接入 Paragon / MonsterForSurvivalGame / HeroPrototypes 等外部素材前，先通过只读检查或 UE 5.9 `LoadPackage` 验证其网格、骨架与动画片段可正常加载；若遇到旧版 UE4 `AnimBlueprint` 节点报错（如已知的 `Gadget_AnimBlueprint`），**一律在 `/Game/Blueprints/Character/` 自建干净的专属 `AnimBP` 与 `AnimMontage`**，绝不强行复用坏掉的示例蓝图。若某个特效/动画异常，切换同骨架已验证可用的替代资产并记入台账。
2. **空指针与缺省资产防死锁**：所有技能、蒙太奇、AnimNotify 事件、Projectile、GE 引用缺失时，必须安全降级或限时兜底结束（`EndAbility`），严禁让技能永远卡在 Active 状态、让服务端定时器泄露或让服务器 Crash。
3. **二进制资产操作与全自动前置授权（Phase 3B → Phase 6 常驻授权）**：
   - **严禁违反**：绝对禁止直接在磁盘上读写或修改二进制 `.uasset` / `.umap` 文件，禁止违反 `AGENTS.md` 架构红线，禁止未经允许执行 `git push`。
   - **已获得用户一次性前置常驻授权（全程无需弹窗或停下询问确认）**：
     - 全量编写 C++ 代码（不留 `TODO(USER)`）；
     - 关闭编辑器后执行 `MobaDemoEditor Win64 Development` 完整编译；
     - 通过 UE 5.9 内置 Unreal MCP 或编辑器 Python 脚本安全创建/修改所需的蓝图、DataAsset、GE、GCN、UMG、AnimBP、AnimMontage 以及 `/Game/Assets/Maps/L_Mojia1v1` 关卡摆位；
     - 在遇到资产兼容或设计细节抉择时自主按「最小影响 + 容错回退」原则决策并记入 `Progress_Ledger.md`；
     - 执行本地 Git 初始化（若尚未初始化）与基线/分阶段本地 `git commit` 留档。

---

## 3. 每个 Phase 必须通过的 4 道验收门禁（Mandatory Acceptance Gates）

只有全部 4 道门禁均通过，才允许在 `Progress_Ledger.md` 标记 `[PASSED]` 并自动进入下一阶段：

1. **门禁 1 — 编译与 UE 5.9 规范检查**：
   - 关闭编辑器后执行 `MobaDemoEditor Win64 Development` 编译，必须 **0 Error**、**0 UE 5.9 弃用 API 警告**（禁止 `AbilityTags`、`DynamicAbilityTags`、`NetUpdateFrequency` 直接赋值）。
2. **门禁 2 — 静态红线扫描**：
   - 运行时 C++ 代码中 **0 `ConstructorHelpers`**、**0 `SNew(...)` / `RebuildWidget` 手写控件树**、**0 `Tick` 内 `Reliable` RPC**、**0 `NetMulticast` 持续状态特效**；`MobaAttributeSet` / `MobaGameplayAbility` 无反向 `#include` 具体英雄/小兵/防御塔/Controller 类。
3. **门禁 3 — 2P Dedicated Server PIE 实测 + 前序回归**：
   - 在 `/Game/Assets/Maps/L_Mojia1v1` 以 **`Play As Client` + `Number of Players = 2` + `Run Under One Process`** 启动真实 PIE 会话，按每份 Spec 最后一节的**量化验收用例表**逐项验证通过，并重跑关键前序回归（移动/普攻/Q/兵线/塔仇恨/水晶胜负）。
   - 将逐项检查结果、PIE 日志和关键截图保存到 `Saved/PhaseXX_Verification/`。
4. **门禁 4 — 台账更新与 Git 本地留档**：
   - **开工前基线留档**（仅首次执行 Phase 3B 前运行）：检查工作区是否存在 `.git`；若不存在则运行 `git init`（如未配置本地提交身份，先设置仓库级 `git config user.name` / `user.email`）。确认 `.gitignore` 已生效（忽略 `Binaries/`、`Intermediate/`、`Saved/` 及第三方 Paragon/KiteDemo 大包），提交纯净基线：`chore(baseline): Phase 0-3A verified baseline before Phase 3B`。
   - **每阶段验收后**：更新 [Progress_Ledger.md](./Progress_Ledger.md)（写出所有实际变更、契约调整与注意项），执行 `git status` 确认无大包或临时产物误入，随后执行本地提交（如 `feat(phase3b): ...`、`feat(phase4): ...`），并将短 commit hash 记入 `Progress_Ledger.md` 后直接推进下一阶段。
