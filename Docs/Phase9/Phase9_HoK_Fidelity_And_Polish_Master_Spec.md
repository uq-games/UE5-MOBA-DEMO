# Phase 9 全自动实施总规范：三英雄动作与技能演出深度还原 · 商业级 MOBA HUD · 1v1 智能人机 · 原版音效与细节收尾

> **文档定位**：本规范为面向执行端（GPT / Codex）的 **一站式全自动总规范（`9A → 9B → 9C → 9D → 9E`）**，构建在已完成且全量验收通过的 **Phase 8 基线（`d8c7100`）** 之上。核心目标：在 **100% 保留 Phase 7 ~ 8 已验证玩法逻辑、数值公式与 Dedicated Server 真联机底座** 的前提下，彻底消除目前 Demo“动作违和 / 1 帧瞬移 / 纯文字丑 UI / 缺乏单人可玩性 / 静音缺反馈”的短板，把整套作品打磨成**第一眼即成品、单人能爽玩、双人能真联机**的硬核 MOBA Demo。

---

## 1. 全自动零确认授权、视频参考基准与工程红线

### 1.1 常驻全自动执行授权（Zero-Confirmation）
- 本文档授予执行 Agent **全程全自动执行权**：按 **`9A → 9B → 9C → 9D → 9E`** 顺序一轮全量推进，**全程无需暂停向用户确认**。
- 覆盖范围：C++ 源码重构与扩展、UE 5.9 Win64 Development Editor 编译、`Scripts/AuditPhase.py` 静态审计、22 张 2D 图标资产一键导入、Editor Python 资产装配、1v1 AI 实机跑测、12 张全屏演示截图、`Scripts/PIE7.py` + `Scripts/Test8VFX.py` 全量零回归、更新 [Progress_Ledger.md](../Progress_Ledger.md) 与分阶段本地 Git 提交。
- **唯一禁止项**：**严禁执行 `git push`**；严禁直接编辑磁盘二进制 `.uasset` / `.umap` 字节。

### 1.2 三英雄官方资料与演示视频参考（必读说明）
以下是三名英雄在《王者荣耀》中的官方详情页与 B 站演示/实战视频基准链接：
- **心魔六耳（ID: `549`）**
  - 官网原文页：https://pvp.qq.com/web201605/herodetail/m/xinmoliuer.html
  - B 站演示视频：https://www.bilibili.com/video/BV1KC736sEcQ
- **海诺（ID: `563`）**
  - 官网原文页：https://pvp.qq.com/web201605/herodetail/m/563.html
  - B 站演示视频：https://www.bilibili.com/video/BV1kc411z7x6/ ｜ https://www.bilibili.com/video/BV1d84y1f7DB/
- **米莱狄（ID: `504`）**
  - 官网原文页：https://pvp.qq.com/web201605/herodetail/m/504.html
  - B 站演示视频：https://www.bilibili.com/video/BV1KKNSeDE4h/

> **执行说明**：若命令行编码环境无法直接流式解码在线视频帧，**必须严格按本文档第 2 节拆解好的「帧级动作 / 动力学位移 / 实体模型 / 粒子与残影演出规范」逐条落实**，文中所有指定的动画、网格与音频路径均已在当前仓库 `Content/` 磁盘核验存在。

### 1.3 已冻结契约保护（严禁回退）
1. **GAS & 网络权威红线**：英雄 ASC/AttributeSet 挂载于 `AMobaPlayerState`（`Mixed`），非玩家单位与召唤物/飞行器/锚点挂载于自身 Actor（`Minimal`）；伤害严格走 `Data.Damage` `SetByCaller` → `IncomingDamage` Meta Attribute → `PostGameplayEffectExecute`。
2. **真视野隔离红线**：`IsNetRelevantFor` 真实通道裁决、草丛隐身（`State.InBush` / `State.Revealed`）与战争迷雾不得破坏；**9C 新增的 1v1 英雄 AI 在服务端索敌时必须严格调用 `UMobaVisionSubsystem::CanSee`，严禁无视野草丛透视作弊**。
3. **2P Dedicated Server 联机零破坏**：现有 2P 真人选人双锁、`B` 键商店、`T` 键回城（含六耳二次 `T` 筋斗云）、`ServerTravel` 再来一局必须保持 100% 兼容。

---

## 2. 子阶段 9A：三英雄动作、平滑动力学位移与技能演出深度还原

### 2.0 现状违和硬伤诊断（全部必须在本子阶段根治）
- `MobaHeroArt.py` / `MobaAssemble5B.py` / `MobaAssemble5C.py` 给三英雄绑错了大量动作（六耳 Q 播 `Cast`、W 蓄力 0.46s 后切回站立 `Idle`、米莱狄普攻回退成 `Cast`、米莱狄大招 E 播换弹 `Ability_Reload`、海诺大招播 `Recall`）。
- 所有位移类技能（六耳强化 4 击突进、W 冲霄撼岳跃砸、E 终结冲刺、海诺 W 命途行游）目前均使用 **1 帧 `SetActorLocation` 瞬移**，毫无击飞抛物线或高速冲刺手感。
- 海诺远程 Q 神杖使用的是压扁的 `/Engine/BasicShapes/Sphere`，而工程里已有真正的高精法杖模型 `Hainuo_PrototypeStaff`；海诺近战 Q 没有实体回旋刃往返飞行；六耳大招第一段没有金猴分身挥棍残影。

### 2.1 通用服务端平滑动力学位移器（告别 1 帧瞬移）
文件：[MobaHeroCharacter.h](../../Source/MobaDemo/Public/Character/MobaHeroCharacter.h) / [MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)、[MobaHeroSkill.h](../../Source/MobaDemo/Public/Hero/MobaHeroSkill.h) / [MobaHeroSkill.cpp](../../Source/MobaDemo/Private/Hero/MobaHeroSkill.cpp)

在 `AMobaHeroCharacter`（仅服务端权威步进，利用 `SetReplicateMovement(true)` + 高频 `ForceNetUpdate()` 与胶囊体 NavMesh 安全推进）实现统一动力学位移组件/方法，保留既有 `SafeDash` 路径安全采样算法并替换为分帧插值运动：
1. **`StartKineticDash(FVector StartLoc, FVector TargetLoc, float DurationSeconds, TFunction<void()> OnComplete, TFunction<void()> OnInterrupted)`**：
   - 用于直线高速突进（六耳强化普攻第 4 击 `0.14s`、六耳 E 蓄势冲刺 `0.18s`、海诺 W 命途行游 `0.18s`）。
   - 每帧按 `Alpha = FMath::Clamp(Elapsed / Duration, 0.f, 1.f)`（平滑曲线 `FMath::InterpEaseOut(0.f, 1.f, Alpha, 1.8f)`）沿 NavMesh 预检合法终点推进；途中遇到墙体或触发 `Root` / `Stun` / `Airborne` / `Dead` 立即中止并调用 `OnInterrupted`。
2. **`StartKineticArcLeap(FVector StartLoc, FVector TargetLoc, float DurationSeconds, float ApexHeight, TFunction<void()> OnLanded, TFunction<void()> OnInterrupted)`**：
   - 用于抛物线腾空跃砸（六耳 W 冲霄撼岳 `0.24s`，`ApexHeight = 190.0f`）。
   - 水平 XY 平滑插值至 NavMesh 合法落点，Z 轴叠加正弦抛物线偏移 `FMath::Sin(Alpha * PI) * ApexHeight`（客户端视觉 Mesh 或角色安全抬升同步），抵达 `Alpha >= 1.0f` 落地瞬间触发 `OnLanded()` 完成砸地伤害、0.5s 晕眩、陷地减速与地面冲击特效！

### 2.2 Hero 1「心魔六耳」帧级动作与演出还原
> 已核验资产根目录：`/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/Animations/`

1. **三段轮播普攻**：
   - 普通攻击 `GA_LiuEr_Attack` 不再固定播 `Primary_Melee_A_Slow`，改为维护 `ComboIndex = (ComboIndex + 1) % 3`（服务端与预测客户端同步），依次轮播：`Primary_Melee_A_Slow` → `Primary_Melee_B_Slow` → `Primary_Melee_C_Slow`，让连续平 A 真正打出左劈、右扫、反撩的三段武术连招。
2. **被动 · 强化普攻四连击动作同步**：
   - 四连击共 `0.48s`，第 1/2/3 击按节奏切换播放 `Primary_Melee_A_Slow`、`B`、`C` 高速片段（加速至匹配击打帧），第 4 击切换为 `Primary_Melee_D_Slow`（或 `RMB_Push` 重刺）并触发 **`StartKineticDash(..., 0.14f)`** 平滑前冲突进，配合棍端炽金长尾迹粒子。
3. **一技能 · 前尘断灭（`Ability.Skill.Q`）**：
   - 将攻击蒙太奇从 `Cast` 替换为原生力劈动作 **`Q_Slam`**（或 **`RMB_Hit_Down`**），调节速率使挥棍前摇约 `0.15s` 后重重劈地；
   - **打击点对齐**：`StrikeTime = 0.15f`，不再在 `0.00s` 刚起手就瞬间出伤，而是严格在金箍棒砸下地面的一瞬间出伤、0.5s 晕眩、1s 陷地并迸发 `GameplayCue.LiuEr.Cleave` 裂地火花。
4. **二技能 · 冲霄撼岳（`Ability.Skill.W`）**：
   - **蓄力立棍循环**：开始蓄力瞬间进入原生立棍瞄准序列 **`RMB_Targeting_Start` → `RMB_Targeting_Loop`**（设置 Looping Section），在蓄力全过程保持稳健“双手持棍立桩蓄势”姿态（彻底修复旧版 0.46s 后变回站立 `Idle` 发呆的问题！）；
   - **释放抛物线跃击**：松手或满蓄力后立刻执行 `StartKineticArcLeap(..., 0.24f, 190.0f)`，同时先播翻腾腾空片段 **`Q_Flip_Fwd`**，在落地一刹那切换为 **`Q_Slam`** 重砸地面并触发裂地波纹与轻微相机震动。
5. **三技能 · 十方俱焚（`Ability.Skill.E`）**：
   - **阶段 1（身外化身四连击 · 无法选中）**：
     - 4 次打击期间，客户端隐藏六耳本体（`GetMesh()->SetVisibility(false, true)`），并在每次打击时于当前受击目标的左/右/前/后四个方向各生成一个瞬态客户端骨骼残影 Actor/组件（`UPoseableMeshComponent` 或瞬态 `USkeletalMeshComponent`，加载 Wukong 网格并赋予炽金半透明发光材质，播放 `Primary_Melee_A/B/C/D_Slow` 挥棍定格/高速动作并叠加 `P_Wukong_GreatSage_ULT_CloneSpawn` 粒子，持续 `0.26s` 淡出销毁），真正做出“满屏金猴化身穿梭连打”的效果！
   - **阶段 2（蓄势冲刺）**：
     - 4 击结束显形本体并恢复可见性，立刻播 **`RMB_Targeting_Loop`** 蓄势 `0.45s`；不被打断则播 **`RMB_Push`** 并执行 **`StartKineticDash(..., 0.18s)`** 高速冲刺终结（60 能量满击飞时同步触发强化震屏）。
6. **筋斗云回城（`GA_Recall` 对六耳专属表现）**：
   - 常规回城播原生 **`Recall_GreatSageSkin`**；二次按键进入筋斗云阶段时切换为原生御风循环 **`RMB_Evade_Start_Loop_CC`**（解决站立硬滑与背部穿模），配合仙雾金白调祥云粒子高速飞回泉水。

### 2.3 Hero 2「海诺」帧级动作与演出还原
> 已核验动画目录：`/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Animations/`
> 已核验神杖网格：`/Game/Assets/HeroPrototypes/Hainuo/Staff/Hainuo_PrototypeStaff/StaticMeshes/Hainuo_PrototypeStaff`

1. **双形态普攻动作升级**：
   - 远程普攻轮播 `Primary_Attack_A_Medium` → `Primary_Attack_B_Medium`；
   - 近战普攻使用 `Primary_Attack_C_Medium` / `PortalBlast` 贴近挥刃。
2. **远程 Q（命运神杖 · 真神杖模型回归）**：
   - 播 `RMB_Cast` / `Cast`；
   - **彻底淘汰压扁的 `/Engine/BasicShapes/Sphere`**：修改 `BP_HainuoSpear` 与 `BP_HainuoEcho`，将 `Body` 静态网格改为 **`/Game/Assets/HeroPrototypes/Hainuo/Staff/Hainuo_PrototypeStaff/StaticMeshes/Hainuo_PrototypeStaff`**，调整前向朝向旋转与缩放（使其杖尖朝前如标枪高速飞驰），赋予发光青金能量材质并保留长拖尾粒子！
3. **近战 Q（命刃·旋击 · 真回旋飞行刃演出）**：
   - 播 `CosmicRift_Execute` / `PortalBlast`；
   - 客户端同时生成一枚**半月形青金光刃特效实体**（绕外圆飞出约 `320 cm` 环扫一圈后高速折返回海诺手心，总时长 `0.42s`），配清脆青金破空拖尾，使「掷出回旋飞行的命刃」有真回旋感。
4. **二技能 · 命途行游（`Ability.Skill.W`）**：
   - 播 **`Torn_Space`**（穿行前冲动作）配合 **`StartKineticDash(..., 0.18s)`** 平滑穿梭；起点与路径留下 2 个短暂半透明青蓝残影或时空折跃粒子。
5. **三技能 · 命运回溯（`Ability.Skill.E`）**：
   - 彻底淘汰普通 `Recall` 动画，改为播原生 Gideon 浮空张臂大招动作 **`Blackhole_Start` → `BlackHole_Loop`** 引导 1.5s 命运领域，回溯传送瞬间播 **`UnderTow_Recall`** 收招，霸气感立现。

### 2.4 Hero 3「米莱狄」帧级动作与演出还原
> 已核验动画目录：`/Game/ParagonGadget/Characters/Heroes/Gadget/Animations/`

1. **普攻动作修复**：
   - 将 `GA_Milady_Attack` 从报错回退的 `Cast` 修复为原生 **`LMB_Fire_A` / `LMB_Fire_B` / `LMB_Fire_C`** 轮播。
2. **一技能 · 空中力量（`Ability.Skill.Q`）**：
   - 施法播 **`Ability_Q`**（指挥仪抬手出击动作）；
   - 将 `BP_MiladyDrone`（`gadget_bot`）模型缩放从当前偏小尺寸提升至 **`1.45x`**；
   - 每当主/子飞行器执行扫描脉冲伤害时，向被击中目标或地面正下方发射一道清晰可见的 **瞬态蓝紫激光扫射束（`0.12s`）** + 爆炸电弧，同时加大分裂双机后的蓝色电弧拖尾尺寸，使其在高俯视角下非常抢眼。
3. **二技能 · 强制入侵（`Ability.Skill.W`）**：
   - 施法播 **`Throw_Ready` → `Cast`**；
   - **高空空投砸地演出**：2 只 `BP_Summon_MiladyMech` 生成时，其视觉网格在客户端从相对地面 **`+420 cm` 高度执行 `0.20s` 加速俯冲坠落砸地**（落地一刹那触发 `P_Turret_Activation` 电弧冲击环），再进入 `1.0s` `State.Summon.Activating` 蓝圈展开准备状态，随后双眼/核心点亮并冲锋。
4. **三技能 · 浩劫磁场（`Ability.Skill.E`）**：
   - **彻底淘汰出戏的换弹动作 `Ability_Reload`**，改播原生锁定投掷动作 **`Ability_Q_Target` → `Cast`**；
   - `BP_MiladySignalDevice` 信号装置增大高亮能量核心尺寸；3 秒期间对目标施加明显电击脉冲束缚与红紫磁场圈，狂暴机械仆从高速冲锋集火。

---

## 3. 子阶段 9B：商业级 MOBA HUD 重做 + 一键导入 22 张真实 2D 美术图标 + 快捷推荐出装

### 3.1 一键导入全部 22 张已生成的 2D 美术资源
我已在 `h:\UE5\Unreal Projects\MobaDemo\Resources\UI_Icons\` 下备好全部 22 张统一美术风格的 PNG 图标，装配脚本必须自动将它们导入到 **`/Game/Blueprints/UI/Icons/`**（设置 `CompressionSettings = TC_EditorIcon` 或 `TC_Default` UI 无损压缩、`LODGroup = TEXTUREGROUP_UI`、`MipGenSettings = TMGS_NoMipmaps`、`SRGB = true`）并完成全部 DataAsset 绑定：

| 本地源文件（`Resources/UI_Icons/`） | UE 导入资产路径（`/Game/Blueprints/UI/Icons/`） | 绑定目标 |
| :--- | :--- | :--- |
| `Portrait_LiuEr.png` | `T_Portrait_LiuEr` | `DA_Hero_LiuEr.HeroPortrait` & HUD/选人/顶部头像 |
| `Portrait_Hainuo.png` | `T_Portrait_Hainuo` | `DA_Hero_Hainuo.HeroPortrait` & HUD/选人/顶部头像 |
| `Portrait_Milady.png` | `T_Portrait_Milady` | `DA_Hero_Milady.HeroPortrait` & HUD/选人/顶部头像 |
| `Skill_LiuEr_Q.png` | `T_Skill_LiuEr_Q` | `DA_Hero_LiuEr.AbilityDisplayMap[Ability.Skill.Q].Icon` |
| `Skill_LiuEr_W.png` | `T_Skill_LiuEr_W` | `DA_Hero_LiuEr.AbilityDisplayMap[Ability.Skill.W].Icon` |
| `Skill_LiuEr_E.png` | `T_Skill_LiuEr_E` | `DA_Hero_LiuEr.AbilityDisplayMap[Ability.Skill.E].Icon` |
| `Skill_Hainuo_Q.png` | `T_Skill_Hainuo_Q` | `DA_Hero_Hainuo.AbilityDisplayMap[Ability.Skill.Q].Icon` |
| `Skill_Hainuo_W.png` | `T_Skill_Hainuo_W` | `DA_Hero_Hainuo.AbilityDisplayMap[Ability.Skill.W].Icon` |
| `Skill_Hainuo_E.png` | `T_Skill_Hainuo_E` | `DA_Hero_Hainuo.AbilityDisplayMap[Ability.Skill.E].Icon` |
| `Skill_Milady_Q.png` | `T_Skill_Milady_Q` | `DA_Hero_Milady.AbilityDisplayMap[Ability.Skill.Q].Icon` |
| `Skill_Milady_W.png` | `T_Skill_Milady_W` | `DA_Hero_Milady.AbilityDisplayMap[Ability.Skill.W].Icon` |
| `Skill_Milady_E.png` | `T_Skill_Milady_E` | `DA_Hero_Milady.AbilityDisplayMap[Ability.Skill.E].Icon` |
| `Skill_Recall.png` | `T_Skill_Recall` | 全部 3 英雄 `Ability.Utility.Recall` 槽位图标 |
| `Item_IronSword.png` | `T_Item_IronSword` | `Item_IronSword.Icon` |
| `Item_ShadowBlade.png` | `T_Item_ShadowBlade` | `Item_ShadowBlade.Icon` |
| `Item_SpellBook.png` | `T_Item_SpellBook` | `Item_SpellBook.Icon` |
| `Item_ArcaneStaff.png` | `T_Item_ArcaneStaff` | `Item_ArcaneStaff.Icon` |
| `Item_ClothArmor.png` | `T_Item_ClothArmor` | `Item_ClothArmor.Icon` |
| `Item_VitalCrystal.png` | `T_Item_VitalCrystal` | `Item_VitalCrystal.Icon` |
| `Item_TitanPlate.png` | `T_Item_TitanPlate` | `Item_TitanPlate.Icon` |
| `Item_SwiftBoots.png` | `T_Item_SwiftBoots` | `Item_SwiftBoots.Icon` |
| `Item_ManaPendant.png` | `T_Item_ManaPendant` | `Item_ManaPendant.Icon` |

### 3.2 商业级 `WBP_BattleHUD` & `UMobaHUDWidget` 全面升级（零 `SNew`，纯 UMG）
彻底重排并美化游戏内 HUD（参考主流商业 MOBA 视觉密度与留白比例，所有静态文字黑框全部替换为深海曜石渐变底座 + 烫金描边 + 真实 2D 图标）：

1. **底部居中主操作台（Hero Dock）**：
   - 左侧：**大号英雄圆形头像**（使用遮罩材质或圆形框裁切 `HeroPortrait`）+ **金边圆形等级角标**（`Lv.1~15`）+ 环绕经验弧线/进度条；
   - 中上：**4 个方形技能图标槽（`Q` / `W` / `E` / `T`）**：显示真实技能图标；冷却中覆半透明暗幕并居中显示**大号白色加粗倒计时**（如 `6.8`）；右上角蓝耗提示（缺蓝变蓝红闪烁）；左下角键位角标（`Q/W/E/T`）；米莱狄 `W` 右下角额外亮出储备层数（`0~3`）与 `Q` 二段分裂激活金框；
   - 中下：**厚实双数值资源条**：绿色渐变 `HealthBar` 居中叠字 `600 / 600`；蓝色渐变 `ManaBar` 居中叠字 `300 / 300`；
   - 上方轻量英雄机制条：六耳展示 **金红分段心能条（`心能 45/60 · 范围 +18.8% · 强化普攻就绪`）**；海诺展示 **当前形态徽章（`远程·命运神杖` / `近战·命刃`）+ `锚点已记录`**；米莱狄展示 **`机械仆从 3/5`**。
2. **顶部居中对局记分板（Top Match Bar）**：
   - 左右对称显示**蓝方 / 红方英雄小头像 + 实时微缩血条 + 阵亡灰态复活倒计时**；
   - 中间为高对比度 **蓝方击杀数 `·` 比赛计时 `02:35` `·` 红方击杀数**。
3. **左上角个人战绩与野怪刷新计时（Combat Telemetry）**：
   - 紧凑单行/双行玻璃拟态小条：显示 **`击杀/死亡/助攻`（K/D/A）+ `补刀 CS` + `河蟹倒计时` + `精英野怪倒计时`**（直接读取 `AMobaNeutralCampSpawner` 状态）。
4. **右上角击杀播报 & 屏幕中上方大事横幅**：
   - 右上角滚动展示最近 3 条击杀播报（带双方英雄小头像）；
   - 屏幕中上方弹出高质感金色/绯红对撞横幅（如 `一血诞生`、`心魔六耳 击败 海诺`、`摧毁敌方防御塔`），持续 `2.4s` 自动淡出。
5. **左下角经济、6 格图标背包与「一键快捷推荐出装」**：
   - 保留 `B` 键打开完整 9 件套图标商店（每件均带真实 `Item_*` 图标、名字、价格与属性摘要）；
   - 6 格背包槽直接渲染已购装备的真实 `Item_*` 图标（点击背包格弹出/直接出售返 70%）；
   - **快捷推荐出装浮窗**：在商店旁/背包上方常驻最多 1 件**当前最优推荐可买装备卡片**（根据 Hero 预设推荐路线，例如六耳：`铁剑 → 疾行靴 → 影刃 → 泰坦甲 → 红晶 → 影刃`；海诺/米莱狄：`秘典 → 疾行靴 → 蓝坠 → 奥术杖 → 泰坦甲 → 奥术杖`），**金币一够立即亮起金边高亮并支持鼠标点击或按 `[G]` 键直接走 `Server_PurchaseItem` 一键购买**！
6. **右下角小地图（经典 MOBA 布局）**：
   - 将既有 `WBP_Minimap` 移至标准 **右下角** 经典 MOBA 位置（腾出左上角给 KDA 与野怪计时），保留 Phase 6 镜像投射与迷雾过滤。
7. **选人界面（`MobaHeroSelect`）商业化重排**：
   - 中央并排展示 3 张大号英雄立绘卡牌（带高清 `HeroPortrait`、定位徽章、Q/W/E 技能图标与简述）；
   - 底部提供两个清晰操作按钮：**「锁定（2P 联机）」** 与 **「单人 1v1 人机对战」**（一键进入本地 solo 对局）。

---

## 4. 子阶段 9C：1v1 智能人机 AI 对手（单人随时爽玩 + 100% 兼容 2P Dedicated Server）

### 4.1 架构与触发规则（零破坏 2P 专服测试）
文件：新增 `Public/AI/MobaHeroAIController.h` & `Private/AI/MobaHeroAIController.cpp`，并增量接入 [MobaGameMode.h](../../Source/MobaDemo/Public/Framework/MobaGameMode.h) / [MobaPlayerController.h](../../Source/MobaDemo/Public/Framework/MobaPlayerController.h)

1. **严格沿用既有 `AMobaPlayerState` + GAS 底座**：
   - `AMobaHeroAIController : public AAIController, public IMobaCombatAimInterface` 设置 `bWantsPlayerState = true`，由引擎/GameMode 复用标准 `AMobaPlayerState`（标记 `SetIsABot(true)`）持有 `UMobaAbilitySystemComponent`、`UMobaAttributeSet`、`UMobaInventoryComponent` 与 `UMobaSummonManagerComponent`，从而 **伤害结算、经验升级、击杀奖励、死亡 5 秒复活、防御塔仇恨与小地图显示全部天然统一，绝不双套代码**。
2. **触发模式判定（绝不干扰既有 2P 真联机回归）**：
   - **2P 真人联机**：依然沿用 `PostLogin` 两名人类双锁流程，**绝不生成 AI**；
   - **单人 1v1 人机**：满足以下任一条件且当前仅 1 名人类玩家时触发：
     1. 玩家在选人界面点击「单人 1v1 人机对战」（调用 `AMobaPlayerController::Server_StartSoloBotMatch(FName DesiredEnemyHeroId)`，可选默认或指定敌方英雄，默认挑选与玩家不同的另一名英雄，如玩家选六耳→AI 选海诺/米莱狄）；
     2. 启动地图 URL 带有 `?Bot=1`（或 `-SoloBot` 命令行参数），`AMobaGameMode` 自动锁定玩家所选或默认英雄，并在红方/另一方出生点生成 AI 对手直接开启 `InProgress`。

### 4.2 遵守真实视野的智能战斗状态机（每 `0.25s` 决策）
1. **严格守规的视野索敌**：
   - AI 扫描敌方单位时 **必须先调用 `UMobaVisionSubsystem::CanSee(AIPawn, Candidate)`**——人类玩家进草隐身且未显形时，AI 立刻丢失视野目标（可在最后目击位置巡查或撤回兵线，严禁草丛透视追踪！）。
2. **经济出装与状态机优先级**：
   - **状态 1（出装）**：金币足够己方英雄推荐表下一件装备且有空位时，直接通过服务端 `PS->Inventory->Purchase(NextRecommendedItem)` 自动出装；
   - **状态 2（血量危机撤退 & 回城）**：HP `< 28%` 时向己方血包或安全防御塔后方撤退；若周围 `1200 cm` 无可见敌人且 HP `< 40%`，触发 `Ability.Utility.Recall` 按 T 回城（海诺 AI 在有安全锚点且 HP `< 35%` 时优先开 E 命运回溯保命！）；
   - **状态 3（防越塔保护）**：若敌方防御塔攻击范围内无己方小兵扛塔（或己方仅 1 残血小兵且 AI HP `< 75%`），立即停步于塔射程（`880 cm`）外安全清线，不无脑越塔送头；
   - **状态 4（英雄专属技能连招与走位）**：
     - **心魔六耳 AI**：保持攻击距离；有目标进入 `Q` 射程先打 Q 晕眩 → 有强化普攻立刻连续平 A 打完四连击 → 敌方残血或远距离用 W 短蓄力（`0.4s`）跃击 → 心能 `>= 30` 且对拼开 E 十方俱焚；
     - **海诺 AI**：优先在安全远程距离用 Q 命刃·追芒挂印记与追加神杖；当自身血量 `> 60%` 且敌方英雄贴脸/低血时用 W 穿行进近战并打近战 Q 旋击回血；HP `< 35%` 触发 E 命运回溯；
     - **米莱狄 AI**：W 有储备层数优先空投 2 只仆从；沿着兵线/英雄方向放 Q 并于飞过前段后调用 `Server_SplitDrone` 分裂减速；场上存在己方仆从且目标为敌方英雄或敌方防御塔时优先交 E 浩劫磁场集火；
   - **状态 5（对线推塔）**：优先补刀残血小兵、其次消耗敌方英雄、兵线进塔后主动推塔并最终拆水晶结束胜负（支持胜利后点「再来一局」重新选人与 AI 交手）。

---

## 5. 子阶段 9D：原版 Paragon 音效接入 + 防御塔警戒范围圈 + 打击感 + Phase 8 细节精修 + 全屏启动脚本

### 5.1 接入仓库现成 Epic Paragon 原版高精度音频（纯客户端播放）
在 `UMobaGameplayAbility::ActivationSound` / `ImpactSound`、`AMobaHeroCharacter`、`AMobaStructureBase`、`AMobaPlayerController` 上通过装配脚本接入真实存在音频（加载前必须以 `does_asset_exist` 核验）：
- **心魔六耳**：
  - 普攻 / 技能：`Wukong_Ability_LMB_Engage`、`Wukong_Ability_Q_Engage`、`Wukong_Ability_RMB_Engage`、`Wukong_Ability_E_Engage`、`Wukong_Ability_Ultimate_Self`、`Wukong_Effort_Swing`、`Wukong_Ability_ScoredCrit`、`Wukong_Death`；
- **海诺**：
  - 普攻 / 技能：`Gideon_Ability_LMB_Engage`、`Gideon_Ability_Q_Engage`、`Gideon_Ability_RMB_Engage`、`Gideon_Ability_E_Engage`、`Gideon_Ability_Ultimate_Self`、`Gideon_Ability_ScoredCrit`、`Gideon_Death`；
- **米莱狄 & 公共战斗/推塔**：
  - 扫描 `Content/ParagonGadget/Audio/`、`Content/Assets/Heroes/ParagonGreystone/Audio/`、`Content/Assets/Heroes/ParagonSparrow/Audio/` 下存在的枪火/技能/爆炸/受击 SoundCue（如无 `ParagonGadget/Audio`，从已存在于磁盘的 `ParagonGreystone` / `ParagonGideon` / `ParagonSparrow` 或引擎通用音效库挑选最贴合的金属电击与爆破音效并打印核验清单），确保三英雄施法、命中、暴击、阵亡、推塔都有清晰反馈，且 **Dedicated Server 绝不加载或播放音效**。

### 5.2 防御塔王者荣耀式攻击警戒范围圈
- 在 [MobaTurretActor.h](../../Source/MobaDemo/Public/Structure/MobaTurretActor.h) / `.cpp` 客户端新增 `RangeRingDecal`（直径覆盖 `AttackRange = 850 cm`，使用三色高对比低内填贴花材质 `M_Turret_RangeRing`，内填透明度 `<= 0.04`）：
  - **常规状态**：己方防御塔呈现极克制的浅青蓝细边范围线；敌方防御塔平时呈现浅琥珀/暗红低扰细边；
  - **高危预警**：当本地玩家接近或进入存活敌方防御塔攻击范围，且塔当前没有锁定小兵或已经锁定本地玩家时，警戒圈瞬间切换为 **高亮绯红警戒态**（配合防御塔红色激光锁定线），做到跟《王者荣耀》一模一样的“越塔瞬间变红警示”。

### 5.3 打击感强化与 Phase 8 四处视觉细节精修
1. **立体飘字与克制震屏（纯客户端）**：
   - 暴击伤害飘字（读取 `Data.Damage.Crit`）放大 `1.35x` 并使用炽金带描边样式；回血显示翠绿 `+HP`；击杀小兵/野怪/英雄脚下弹出金色 `+45 G`；升级时英雄脚下触发升格光环提示。
   - 对**大招级重击**（六耳 W 跃砸、六耳 60 能 E 击飞、海诺防塔复活、米莱狄 E 终爆）增加极其克制的局部相机微震（持续 `0.14s`、瞬时偏移 `<= 8 cm`，绝不眩晕玩家）。
2. **收尾上一轮 Phase 8 核验指出的 4 处细节瑕疵**：
   - **修复 1（草丛染色）**：将 `L_Mojia1v1` 所有草丛静态网格实例或蓝图关闭 `bReceivesDecals = false`，确保技能指示器外圈只投影在地面而不给蕨草叶片染色；
   - **修复 2（海诺锚点贴脸遮挡）**：当 `AMobaHainuoAnchor` 距离当前客户端观看的海诺本体 `< 120 cm` 时，将其星环 `SM_Gideon_Ring_Outer` 平放至地面（Pitch `0`）、缩放降至 `0.45x` 并压低不透明度至 `0.30`；海诺走出 `120 cm` 或切换至近战后恢复正常高度、大小与旋转；
   - **修复 3（米莱狄 Q 分裂 Y 字指示器）**：调整 `M_Indicator_LineArrow` 的 `SecondaryAngleDeg` 算法，使两条分裂虚线从箭身中段中心向前以 `±18°` 分叉呈标准“Y”字形，并严格裁切于 `CastRange` 外圈之内（不再在箭身中交叉成“X”并超出外圈）；
   - **修复 4（米莱狄飞行器尺寸与六耳筋斗云调色）**：`BP_MiladyDrone` 实体尺寸提升至 `1.45x` 并加粗分裂电弧拖尾；六耳筋斗云粒子缩放调柔和并将材质偏色向清透白金青调整，消除过重黄色火团感。

### 5.4 纯全屏无边框单人演示一键启动脚本
- 新增 **`Scripts/PlayMobaSolo.ps1`**：使用已编译的 `UnrealEditor.exe` 以 Standalone 游戏模式（`-game -fullscreen -ResX=1920 -ResY=1080` 或无边框窗口模式参数，直接打开 `/Game/Assets/Maps/L_Mojia1v1?Bot=1`）一键拉起，无任何编辑器大纲/细节面板边框，打开即可直接选人、1v1 对战与录制商业级演示视频。

---

## 6. 子阶段 9E：4 道硬验收门禁、12 张全屏演示截图与零回归收尾

### 6.1 4 道验收门禁（缺一不可）
1. **门禁 1：UE 5.9 Win64 Development Editor 编译**
   - `0 Error`、零 UE 5.9 弃用 API 警告（归档至 `Saved/Phase9_Verification/EditorBuild.log`）。
2. **门禁 2：`Scripts/AuditPhase.py` 静态代码审计**
   - `Violations = 0`（确认 `TObjectPtr`、网络同步、无 `SNew`、无 `ConstructorHelpers`、无 `Tick -> Reliable`、AI 无透视作弊）。
3. **门禁 3：`Scripts/Test9.py` 专项验收 + 12 张高颜值演示截图（归档至 `Saved/Phase9_Verification/`）**
   - 程序化硬断言必须覆盖：
     - 22 张 PNG 图标全部导入 `/Game/Blueprints/UI/Icons/` 并正确写入 `DA_Hero_*` 与 `DA_Economy`；
     - `WBP_BattleHUD` 具备头像、等级、4 个真实图标技能槽、数值血蓝条、KDA/计时、6 格图标背包、一键推荐出装触发 `Server_PurchaseItem`；
     - 三英雄新动作蒙太奇与海诺真实 `Hainuo_PrototypeStaff` 网格已生效，`StartKineticDash` / `StartKineticArcLeap` 实测非单帧瞬移；
     - 4 处 Phase 8 细节瑕疵已修复（草丛 `bReceivesDecals == false` 等）；
     - 1v1 AI 实机跑测通过：单人进图生成 AI 英雄，AI 能正常购买推荐装、推进清兵、遵守草丛隐身视野不透视、并真实释放三英雄各自技能。
   - **必拍 12 张演示截图（重点检验“商业成品卖相 + 还原动作”）**：
     1. `UI_HeroSelect_Showcase.png`（新版三英雄立绘卡牌选人界面 + 单人/双人入口）；
     2. `UI_BattleHUD_FullLayout.png`（纯净无编辑器遮挡视角：完整展示头像、图标技能栏、血蓝数值、顶部比分计时、左上角 KDA/野怪计时、左下角一键推荐出装与右下角小地图）；
     3. `ACT_LiuEr_Combo_4Hit.png`（心魔六耳强化普攻 4 连击挥棍与平滑突进）；
     4. `ACT_LiuEr_W_PoleStanceAndLeap.png`（六耳 W 原生立棍蓄力循环与抛物线跃砸）；
     5. `ACT_LiuEr_E_GoldenClones.png`（六耳 E 化身期间真实炽金骨骼残影围绕挥棍）；
     6. `ACT_LiuEr_CloudRecall_Clean.png`（清透白金青筋斗云御风动作回城）；
     7. `ACT_Hainuo_RealStaff_And_SpinBlade.png`（海诺真实 `Hainuo_PrototypeStaff` 神杖飞行 + 近战青金回旋命刃）；
     8. `ACT_Hainuo_W_Dash_And_E_Float.png`（海诺 W 平滑穿行残影 + E `BlackHole_Loop` 浮空张臂命运领域）；
     9. `ACT_Milady_DroneBeam_And_Airdrop.png`（米莱狄放大飞行器激光扫射 + 机甲高空俯冲空投）；
     10. `ACT_Milady_E_Command_And_Frenzy.png`（米莱狄指敌投掷信号装置 + 狂暴电弧集火）；
     11. `IND_Y_Split_And_NoBushBleed.png`（修复草丛不染色 + 米莱狄 Q 标准 Y 字不越界分裂线）；
     12. `GAME_SoloBot_And_TurretRedRing.png`（1v1 AI 实战交火 + 越塔红圈警戒高亮 + 快捷推荐出装弹出）。
4. **门禁 4：完整零回归 + 台账更新 + 本地 Git 提交**
   - 重新运行 `Scripts/PIE7.py`（16 组 343 项）与 `Scripts/Test8VFX.py`（5 组 103 项），确认 2P Dedicated Server 全部机制、视野与特效 `100% PASS`；
   - 更新 [Progress_Ledger.md](../Progress_Ledger.md) 记录 Phase 9（`9A ~ 9E`）真实改动路径、图标导入表与验证结果；
   - 按里程碑本地提交（`feat(phase9a)`、`feat(phase9b)`、`feat(phase9c)`、`feat(phase9d)`、`docs(phase9)`），**严禁 `git push`**。
