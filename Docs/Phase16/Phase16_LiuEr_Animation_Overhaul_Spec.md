# Phase 16 心魔六耳（Paragon 悟空）动作重塑、关键帧对拍与播放链路修复规范

> **文档定位**：本规范用于彻底解决当前心魔六耳（Paragon SunWukong）普攻与技能动作**观感凌乱、挥击感弱、像没做完整动作**的核心痛点。通过**客观骨骼轨迹扫描 → 招牌动作重选片与精准起止裁剪/单调变速对拍 → 低延迟 BlendIn 节奏重调 → 跃击本地预测与落地 `Airborne` 闪切修复 → 动作三连帧剪影验收画廊**，让六耳的每一次平 A、强化跃击、Q 劈砍、W 立棍跃砸、E 擎天金箍在俯视角下都具备一眼可读的霸气剪影与拳拳到肉的同帧打击感。
>
> **范围边界与增量保留声明**：
> - 本阶段聚焦 **心魔六耳（LiuEr）动作体系与通用 Montage/位移衔接底座**；**不修改**海诺与米莱狄的既有技能逻辑与动作分配（通用 `FitAction` 扩展参数须保持向后兼容）。
> - 严格保留 Phase 11~15 已验证的 12 GA 拆分架构、`MobaPlayerController.cpp` 零英雄硬编码、Phase 14 `2A1A3A` 连招节奏与伤害数值、水晶反击、小兵/仆从防卡死、全 3D 特效、Phase 15 纯 SFX 分层音效与六耳立棍披风修复（`AS13_RMB_Evade_Pose_C` + `RestorePoleCloth()`）；**严禁**执行 `git reset --hard` 或 `git clean`。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **16A（Paragon 悟空原库骨骼轨迹与剪影全量扫描） → 16B（六耳全套动作重选片、关键帧精准对拍与 BlendIn 节奏改造） → 16C（C++ 跃击客户端零延迟预测与落地 `Airborne` 闪切根治） → 16D（专项三连帧剪影验收、编译审计与全量回归门禁）** 顺序全自动推进，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **UE 5.9 与 MOBA 架构红线（全部修改后 `python Scripts/AuditPhase.py 9` 必须保持 `Violations = 0`）**：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、已弃用的 `AbilityTags` / `DynamicAbilityTags`、裸指针 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`；
   - 严禁直接读写磁盘二进制 `.uasset` / `.umap` 文件（所有动画序列复制、重映射、Montage 装配与蓝图绑定必须通过 UE Python API 与 `MobaTools` C++ 工具完成并保存）；
   - 运行时所有音频引用保持 `TSoftObjectPtr<USoundBase>`，Dedicated Server 保持零音频组件与零纯表现组件；
   - `MobaPlayerController.cpp` 严禁回退任何 `#include "Hero/..."` 具体英雄头文件或 `Cast<AMoba...>` / `IsA<AMoba...>()` 硬编码特判；
   - 严禁改动任何 Paragon 原始动画资产本体（`/Game/Assets/Heroes/ParagonSunWukong/...` 严格只读）；如需对单条序列做起止裁切或平滑单调时间重映射，**仅允许**在 `/Game/Blueprints/Character/LiuEr/` 下生成本地副本 `AS16_*`。

---

## 1. 现状根因汇总（必须逐项根除）

1. **选片失真**：
   - 强化普攻（`Leap`）当前用 `Primary_Melee_D_Slow`（平地横挥），飞在 145 cm 空中横拎棍子毫无“当头一棒”剪影；
   - Q（`Cleave`）当前用 `Primary_Melee_E_Slow`（小幅近战连击，棍距仅 182 cm），与普攻拉不开差异；
   - W（`Advance`）当前用 `Primary_Melee_Air`（空中蜷缩轻扫），立棍跃下砸地看不出抡棍砸下；
   - E（`Pillar`）当前用 `Cast`（Paragon 切换姿态的微幅胸前小手势），脚下巨棒与岩石阵炸开时角色几乎原地不动。
2. **整段匀速硬压缩 + 打击帧错拍**：
   - [Assemble12Anim.py](../../Scripts/Assemble12Anim.py) 将 1.23~1.33s 原片按 `(0, None, duration)` 整段 1.5~1.7× 匀速压缩，未裁掉开头废帧与结尾漫长收棍，导致 `StrikeTime`（`0.24s / 0.32s / 0.38s / 0.34s`）触发时棍子并未处于挥击最低/最前峰值帧。
3. **慢 BlendIn 与早截断导致动作碎裂**：
   - [MobaHeroGraph.cpp](../../Source/MobaTools/MobaHeroGraph.cpp) 硬编码所有 Montage 为 `BlendIn = 0.09s`、`BlendOut = 0.21s`；配合 `StrikeTime = 0.24s` 和 `ReleaseAtContact() == true`，连招或走 A 时动作刚淡入 `0.15s` 就被下一招或 `CancelRecovery()` 打断，角色全程停在混合过渡态。
4. **C++ 播放与移动状态机瑕疵**：
   - [MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp) `StopKinetic()` 结束位移时一律切换 `MOVE_Falling`，引发 [MobaHeroDefinition.cpp](../../Source/MobaDemo/Private/Hero/MobaHeroDefinition.cpp) `bAirborne` 闪切 `Jump_Apex` 抽搐；
   - [MobaTargetedMontageAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaTargetedMontageAbility.cpp) 对 `UsesStagedMotion() == true` 的强化普攻跳过本地预测，客户端要等服务端 `Stage()` 复制回来才起播 Montage，动画起手滞后于起跳。

---

## 2. 支柱一 · Paragon 悟空全库骨骼轨迹与剪影体检（Phase 16A）

在确定最终选片和裁剪窗之前，先编写并运行只读 UE Python 扫描脚本（如 `Scripts/Inspect16WukongAnims.py`），逐帧评估 `/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/Animations/` 下全部候选战斗与动作原片：
- 必扫清单：`Primary_Melee_A_Slow`、`Primary_Melee_B_Slow`、`Primary_Melee_C_Slow`、`Primary_Melee_D_Slow`、`Primary_Melee_E_Slow`、`Primary_Melee_Air`、`Q_Slam`、`Q_Flip_Fwd`、`RMB_Hit`、`RMB_Hit_Down`、`RMB_Hit_Up`、`RMB_Push`、`RMB_Push_Down`、`Bound`、`Jump_Start`、`LevelStart`、`Emote_StaffSpin`、`Cast`（以及无 `_MSA` 冲突的对应原片，同时核查 `Jog_Fwd` vs `Jog_Fwd_L_Combat`/`Jog_Fwd_R_Combat` 朝向，避免螃蟹步）。
- 对每条候选原片输出结构化数据到 `Saved/Phase16_Verification/WukongAnimProfile.json`：
  1. 原始长度 `play_length`、是否 Additive（`AAT_NONE`）、是否含 RootMotion；
  2. 沿时间轴逐帧（30 Hz）采样骨盆（`pelvis`）与棍身/棍端骨骼（`weapon_B_r`、`weapon_C_r`、`weapon_D_r`、`weapon_B_front_r`、`hand_r`、`hand_l`）的组件空间坐标：
     - `max_reach_cm`（棍端距原点的最大距离，硬校验用于后续筛选并确保最终装配 `< 400 cm`，不出现棒身戳出屏幕）；
     - `apex_time`（棍端/双手举至最高点或最大蓄势幅度的时刻）；
     - `impact_time`（棍端向下/向前挥速最大并抵达最低点或最前击打点的时刻）；
     - `swing_arc_deg`（发力阶段棍身在俯视 XY 平面或垂直 XZ 平面扫过的有效角度，过滤几乎不动的微幅动作）；
     - `follow_through_end`（完整挥过最低/最前点并展满随动弧线、进入漫长收棍发呆前的时刻）。

---

## 3. 支柱二 · 六耳全套动作重塑、关键帧精准对拍与节奏升级（Phase 16B）

### 3.1 扩展 `UMobaAnimTools`（`Source/MobaTools/MobaAnimTools.h` & `MobaHeroGraph.cpp`）
1. **支持精细 `BlendIn` / `BlendOut` 与保留单段顺滑**：
   - 扩展 `FitAction`（保持旧调用默认参数兼容，不破坏海诺/米莱狄），允许按动作指定 `BlendIn`、`BlendOut`：
     - 六耳所有近战挥击与重砸技能 `BlendIn` 压缩至 **`0.035f ~ 0.045f`**（消除 `0.09s` 粘滞起手，瞬间亮出清晰大剪影）；
     - `BlendOut` 设为 **`0.14f ~ 0.18f`**（惯性混出顺滑但不过度拖泥带水）。
2. **可选平滑单调时间重映射（`AS16_*` 本地序列副本）**：
   - 当一条优秀原片（如 `Q_Slam` 或 `RMB_Hit_Down`）的天然“蓄势→砸下→随动”时间比例与技能 `StrikeTime`（`0.24s / 0.32s / 0.38s / 0.34s`）不完全一致时，**禁止**硬切两段不连贯动画制造跳帧，也**禁止**把整段连同漫长收棍匀速快放到 1.7× 变成抽搐；
   - 改为在 `UMobaAnimTools` 中实现平滑单调重采样工具（如 `RetargetTiming` / 扩展 `ShapePose`），在 `/Game/Blueprints/Character/LiuEr/` 生成 `AS16_*` 本地序列：
     - 严格裁剪掉开头无动作废帧与结尾冗长站桩收棍；
     - 用分段光滑单调曲线（C1 连续、绝无倒放或突变）将原片的 **`[TrimStart, ImpactTime, TrimEnd]`** 精确映射到目标 Montage 的 **`[0.0, StrikeTime, TargetDuration]`**：
       - 前段 `[0, StrikeTime]`：干脆利落地拉开高举/横抡蓄势剪影，并在 **`t == StrikeTime` 这一帧准确将棍砸到最低/最前发力点**；
       - 后段 `[StrikeTime, TargetDuration]`：保留清晰有力的随动展满（Follow-through）与自然收势，确保即使 `0.045s` 顿帧后也有完整收尾动作；
     - 若某些原片（如 `RMB_Push_Down` / `RMB_Hit_Down`）存在夸张的望远镜伸棍骨骼位移导致 `max_reach >= 390 cm`，则自动对该副本的 `weapon_B_r / weapon_C_r / weapon_D_r` 位移做平滑限幅（保持在 `<= 330 cm` 内），既保留挥劈魄力又不穿出屏幕。

### 3.2 六耳各槽位动作重新定案（严格依据 16A 实测数据拍板）
保持全部既有伤害判定时间与 Phase 14 `2A1A3A` 连招窗口不变，逐槽位重塑动作辨识度：

| 槽位 | Montage | 打击帧 `StrikeTime` | 总时长建议 | 目标动作选片与俯视角剪影要求 |
| :--- | :--- | :---: | :---: | :--- |
| **普攻 A** | `AM12_LiuEr_AttackA` | `0.24s` | `0.68~0.76s` | 基于 `Primary_Melee_A_Slow`，裁去首尾冗余、平滑对拍到 `0.24s` 横扫最前峰值，出棍干脆、收棍利落。 |
| **普攻 B** | `AM12_LiuEr_AttackB` | `0.24s` | `0.68~0.76s` | 基于 `Primary_Melee_B_Slow`，裁去首尾冗余、对拍到 `0.24s` 反手回扫峰值，与 A 形成清晰左右大弧线交替。 |
| **普攻 C** | `AM12_LiuEr_AttackC` | `0.24s` | `0.72~0.80s` | 基于 `Primary_Melee_C_Slow`，裁去首尾冗余、对拍到 `0.24s` 重斜劈峰值，第三击更有终结分量。 |
| **强化普攻（悟空跃击一棒）** | `AM12_LiuEr_Leap` | `0.32s` | `0.72~0.78s` | **淘汰 `Primary_Melee_D_Slow`！** 改用 **`Q_Slam`**（若 16A 实测有更好的过头重砸则择优），精准重映射到 `0.32s` 落地瞬间棍身双手过头顶当头劈砸至地面最低点！空中前半段高举金箍棒蓄势，落地 `0.32s` 劈中同帧触发震屏+顿帧+重击音效。 |
| **Q（定向长方形劈砍）** | `AM12_LiuEr_Cleave` | `0.24s` | `0.68~0.76s` | **淘汰平淡的 `Primary_Melee_E_Slow`！** 根据 16A 实测，从 **`RMB_Hit_Down` / `RMB_Hit` / `Q_Slam`（快劈裁剪） / 大挥幅重劈段** 中挑选俯视角**挥劈幅度最大、有明显纵向/斜向劈开地面感**的一段（严格保证 `max_reach < 360 cm`），`0.24s` 劈落瞬间与 3D 直线石脊同帧迸发。 |
| **W 立棍蓄力** | `AM12_LiuEr_Charge` | `0`（循环） | `0.74s` | **完整保留**已验证的 `AS13_RMB_Evade_Pose_C` 与 Phase 15D 披风修复，不破坏立棍双脚对齐和背部干净轮廓。 |
| **W 冲霄撼岳跃砸** | `AM12_LiuEr_Advance` | `0.38s` | `0.76~0.84s` | **淘汰蜷缩的 `Primary_Melee_Air`！** 从 16A 实测中选用 **`Q_Slam`**（或若 `Q_Flip_Fwd` 本身或平滑单调剪辑的空中翻劈在 `0.38s` 砸地剪影更炸裂，则择最优单段；确保从 138 cm 棍顶跃出后，空中姿态舒展高举、**`0.38s` 落地瞬间狠狠砸地**，与前劈长方形石脊+眩晕+落地重响 100% 同步）。 |
| **E 擎天金箍大招** | `AM12_LiuEr_Pillar` | `0.34s` | `0.88~0.96s` | **彻底淘汰毫无动作感的 `Cast`！** 从 16A 实测中选用最具“霸气重砸顿地拔起巨棒”气势的动作（优先评估 **`Q_Slam` 重砸变体 / `LevelStart` / `RMB_Hit_Down` 重顿地**，并与强化普攻/W 在节奏、举棍角度或起手剪影上有明确区分），确保 `0.34s` 棍身狠砸地面瞬间，巨型金箍棒破土冲天、3D 环形岩石阵轰然掀翻！ |

> **关键约束**：
> - 所有 Montage 名称与路径（`AM12_LiuEr_AttackA/B/C`、`AM12_LiuEr_Leap`、`AM12_LiuEr_Cleave`、`AM12_LiuEr_Charge`、`AM12_LiuEr_Advance`、`AM12_LiuEr_Pillar`）及 `AnimNotify_SendGameplayEvent`（`Event.Combat.BasicAttackHit / SkillQHit / SkillWHit / SkillEHit`）保持完全一致，确保 Phase 12~15 既有测试与服务端权威接触日志（`Authoritative montage contact AM12_...`）无缝兼容。
> - `MobaAnimTools` 校验每条重构后的六耳攻击/技能序列：在 `StrikeTime ± 0.03s` 内确实达到明显的挥击/下砸运动峰值，且全程 `max_reach < 380 cm`（严格满足 `Test12Scenes.py` `< 400 cm` 红线）。

---

## 4. 支柱三 · C++ 播放同步与状态机抽搐根治（Phase 16C）

### 4.1 强化普攻客户端零延迟预测起播（消除滞后半拍）
检查 [MobaTargetedMontageAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaTargetedMontageAbility.cpp#L215-L225) 与 [MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L169-L196)：
- 当主控客户端（`IsLocallyControlled() && !bAuthority`）激活 `UsesStagedMotion() == true` 且非蓄力型技能（如六耳强化普攻 `AM12_LiuEr_Leap`，`Montage != nullptr`）时：
  - 允许主控客户端立即本地播放 `Montage`（`Anim->Montage_Play(Montage)`），不再白白干等服务器 RTT 后才开始举棍；
  - 在 `AMobaHeroCharacter::OnRep_Stage(UAnimMontage* Previous)` 中加入去重保护：若 `IsLocallyControlled()` 且 `StageClip` 已经正在本地播放（`Anim->Montage_IsPlaying(StageClip)`），则**不重新从 0 重播**（防止二次起手抽搐）；模拟代理客户端（敌方视角）仍正常由 `OnRep_Stage` 驱动播放；
  - 若服务端拒绝或取消技能导致 `StageClip` 变为 `nullptr`，仍正常调用 `Montage_Stop` 清理，保证状态严格收敛。

### 4.2 根治跃击落地瞬间 `MOVE_Falling → Airborne` 状态机闪切抽搐
检查 [MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L252-L270) 与 [MobaHeroDefinition.cpp](../../Source/MobaDemo/Private/Hero/MobaHeroDefinition.cpp#L15-L31)：
- 在 `AMobaHeroCharacter::FinishKinetic(bool Success)` / `StopKinetic()` 中：
  - 当位移正常落地（`Success == true`）或通过 `GetCharacterMovement()->FindFloor(GetActorLocation(), FloorResult, false)` 检测到脚下极近距离内存在可行走地面（例如 `FloorResult.bWalkableFloor && FloorResult.FloorDist <= 18.f`）时，直接切回 **`MOVE_Walking`**（而非无脑切 `MOVE_Falling`）；
  - 仅在空中被打断（撞墙/被控且脚下悬空无地面）时才切入 `MOVE_Falling` 让重力自然下落；
- 在 `UMobaHeroAnimInstance::NativeUpdateAnimation` 中，确认落地瞬间 `bAirborne` 不会出现 1~2 帧误闪 `true`（切进 `Jump_Apex`），同时**严格保持**被击飞单位（持有 `State.CrowdControl.Airborne` 或真实高空下落 `IsFalling()`）正常进入 `Airborne` 状态（确保 Phase 12 击飞验收通过）。

### 4.3 连招顺滑与“挥满可见”平衡校验
- 检查 `AMobaHeroCharacter::CancelRecovery()`（[MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L314-L320)）与 `UMobaTargetedMontageAbility::ResolveHitOnce()`：
  - 在保持 Phase 14 `2A1A3A` 6 段连招总间隔 `max(gaps) < 0.50s` 完全通过的前提下，因为新 Montage 的 `BlendIn = 0.035~0.045s` 且在 `t == StrikeTime` 已经完整劈到最低/最前点，每一招在被下一招或走位取消前都已经完整展现了“清晰起手→最高蓄势→满幅劈砸→命中顿帧”，不再出现“刚抬手就被切掉”的凌乱感。
  - 若连招取消时 `Montage_Stop` 的混出时间过长导致两套挥棍姿态粘连打架，可将 `CancelRecovery()` 混出调至紧凑自然区间（`0.08~0.11s`），以实机三连帧观感为准。

---

## 5. 支柱四 · 三连帧剪影实机验收、编译审计与全量回归门禁（Phase 16D）

全部改动完成后，按顺序执行以下完整校验并在 `Saved/Phase16_Verification/` 输出报告与截图：

1. **原库体检与动作装配验证**：
   - 运行 `Scripts/Inspect16WukongAnims.py` 输出 `Saved/Phase16_Verification/WukongAnimProfile.json`；
   - 运行更新后的 `Scripts/Assemble12Anim.py` 重新装配并保存三英雄 ABP、全部 `AS16_*` 与 `AM12_*` Montage 及 GA 绑定（确保重启编辑器读回 0 错误）。
2. **编译、静态审计与中文启动冒烟**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 16 Build` → **0 Error、0 弃用警告**；
   - `python Scripts\AuditPhase.py 9` → **`Violations = 0`**；
   - `Scripts/TestEditorStartup.py` 全通过。
3. **Phase 16 六耳动作专项验收（`Scripts/Test16LiuErAnim.py`）**：
   - 在 `/Game/Assets/Maps/L_Mojia1v1` 双客户端 Dedicated Server PIE 中，对六耳全部 7 个动作（**普攻 A、普攻 B、普攻 C、强化普攻 Leap、Q 劈砍、W 立棍跃砸、E 擎天金箍**）逐一实测并断言：
     - **零落地 `Airborne` 闪切**：强化普攻与 W 落地后的 10 帧采样中，施法者 `bAirborne` 严格为 `False`；
     - **客户端零延迟起播**：主控端触发强化普攻后首帧（`< 0.06s`）即处于 `AM12_LiuEr_Leap` 播放态且无二次重播跳回；
     - **峰值对拍与棍长安全**：每招在 `StrikeTime` 附近实测棍身有效挥幅达标且全程 `max_reach < 380 cm`；
     - **三连帧剪影实机图（1920×1080）**：为 7 个动作分别抓取 **起手蓄势（Windup）/ 命中峰值（Impact）/ 随动收势（Follow-Through）** 三连帧（或拼成高分辨率三联图，同时保留原图），以及 1 张 W 立棍蓄力复核图（确认 Phase 15D 披风零尖刺未回退）；逐张肉眼检查每招剪影是否清晰霸气、绝不凌乱。
4. **全量历史回归（零回退硬门禁）**：
   - 完整跑通并全过：
     - `Test15AudioAndCloth.py`（+ `Verify15Voices.py`，确保 45 项与 50 音效客户端触发、DS 零音频组件全部保持通过）
     - `Test14ComboAINexus.py`（确保 `2A1A3A` 6 段连招 `max(gaps) < 0.50s`、W 落脚前劈、水晶反击、防卡死全部保持通过）
     - `Test13FeelAndVFX.py`（确保走 A、立棍双脚对齐、3D 岩石阵/石脊/穹顶/磁场核心全部通过）
     - `Test12Polish.py`（确保 `Authoritative montage contact AM12_*`、`bounded staff < 400`、受击者击飞 `Airborne` 等 121 项通过）
     - `Test11Overhaul.py`、`Test10Core.py`、`TestKeyboard.py`
5. **验收画廊、进度台账与本地里程碑 Git 提交**：
   - 运行 `python Scripts/Report16.py` 生成 `Saved/Phase16_Verification/index.html`（汇总 `WukongAnimProfile.json` 选片对比表、7 招三连帧剪影对比图、全部日志与回归计数）；
   - 更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md)；
   - 按 `16A` → `16B` → `16C` → `16D` 分段提交本地 Git Commit（**严禁 `git push`**），逐张肉眼检查全部截图无误后交付汇总。
