# Phase 15 商业级战斗打击音效体系重构（真实分层采样、UE5 音频架构与六耳布料微修）规范

> **文档定位**：本规范用于彻底替换 [Assemble10E.py](../../Scripts/Assemble10E.py) 中使用 15 行 Python 正弦波+白噪合成的廉价蜂鸣音（`S10_*`），搭建符合 UE 5.9 商用标准的游戏纯音效体系（**方案 A**），使每一位英雄的每一次挥击、投掷、穿透、砸地、空投和爆裂都具备高度贴合武器材质与打击重量的听觉质感。
>
> **明确边界（严格遵守用户选定范围）**：
> - **专注纯器物 / 技能 / 打击 / 环境交互 / UI 音效（方案 A）**；
> - **不需要背景音乐 BGM、不需要中文/英文播报语音、不需要任何英雄人声或发力/受击气声**。
>
> **增量保留声明**：严格保留 Phase 11~14 已验证的对称英雄架构、一技能一 GA 子类、`MobaPlayerController.cpp` 零英雄硬编码解耦、`2A1A3A` 连招输入缓冲/互消、水晶体防反击、小兵/仆从防卡死与全 3D 特效系统，**严禁**执行 `git reset --hard` 或 `git clean`。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **支柱一（15A UE5 音频管线架构与命中音按攻击类型分流） → 支柱二（15B CC0 真实分层音源获取与专业多轨 DSP 精修） → 支柱三（15C 三英雄与全局声音设计全面装配） → 支柱四（15D 六耳 W 立棍瞬间披风布料小尖刺微修） → 支柱五（15E 客观波形质检、编译审计与全量回归门禁）** 顺序全自动推进，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **UE 5.9 与 MOBA 架构红线（全部修改后 `python Scripts/AuditPhase.py 9` 必须保持 `Violations = 0`）**：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、已弃用的 `AbilityTags` / `DynamicAbilityTags`、裸指针 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`；
   - 严禁直接读写磁盘二进制 `.uasset` / `.umap` 文件（所有音频导入、`SoundCue` / `SoundClass` / `SoundMix` / `SoundAttenuation` / `SoundConcurrency` 创建与绑定必须通过 UE Python API 与 C++ 工具完成并保存）；
   - **音频软引用铁律**：C++ 类、DataAsset 与蓝图属性中所有音效引用**必须严格使用 `TSoftObjectPtr<USoundBase>`**（`AuditPhase.py` 会直接拦截硬指针 `TObjectPtr<USoundBase>`）；
   - **Dedicated Server 隔离**：Dedicated Server 严禁生成任何 `UAudioComponent` 或触发本地音频播放；
   - `MobaPlayerController.cpp` 严禁回退任何 `#include "Hero/..."` 具体英雄头文件或 `Cast<AMoba...>` / `IsA<AMoba...>()` 硬编码特判。

---

## 1. 支柱一 · UE5 商业级音频底层架构与按材质命中分流（Phase 15A）

### 1.1 建立完整 UE5 音频管线资产（`/Game/Assets/Audio/System/`）
通过 UE Python 脚本创建并规范配置以下底层系统资产：
1. **`USoundClass` 分层音轨**：
   - `SC_HeroCombat`：玩家自身及英雄级技能起手与核心爆发，最高清晰度（Volume `1.0`）；
   - `SC_CombatImpact`：命中受击与暴击质感层（Volume `0.95`）；
   - `SC_Structure`：防御塔与水晶锁定警示音、发射重炮与倒塌崩裂音（Volume `0.95`）；
   - `SC_MinionAmbient`：兵线小兵、米莱狄机械仆从、河蟹及进出草丛沙沙声（适度压低 Volume `0.62~0.70`，清晰可辨但绝不吵杂盖过英雄技能）；
   - `SC_UI`：2D 菜单、选人、买装金币、冷却提示（Volume `0.85`）。
2. **`USoundMix` 动态压低混音（Ducking）**：
   - `SM_BigImpactDuck`：当英雄释放大招或发生英雄重击暴击/击杀瞬间，短暂激活约 `0.6~0.9s` 的 `SoundMix`，柔和压低 `SC_MinionAmbient` 约 `4 dB`，瞬间凸显主角重击声场的“炸裂与通透感”。
3. **`USoundAttenuation` 3D 空间衰减**：
   - `ATT_HeroCombat`：针对 MOBA `2100 cm` 俯视角镜距标定的舒适 3D 空间衰减曲线（内圈半径 `900 cm`，最大听距 `2800 cm`，镜头内饱满清晰、屏幕外顺滑衰减）；
   - `ATT_MinionSoft`：较短听距（内圈 `550 cm`，最大听距 `1750 cm`），防止对线另一头小兵清兵吵耳朵；
   - `ATT_StructureHeavy`：中远距离建筑声场（内圈 `1000 cm`，最大听距 `3200 cm`）。
4. **`USoundConcurrency` 并发防爆音控制**：
   - `CON_BasicHits`：常规命中最大并发 `4~5`（`StopLowestPriority` / `PreventNew` 保护，防止叠加破音）；
   - `CON_MinionSwarm`：专门限制兵线与米莱狄 5 只机械仆从同时围攻塔时的齐射音效（最大并发 `3`、最小重触发间隔保护），彻底根除群殴爆音削波。

### 1.2 多变体防重复 `USoundCue` 装配管线
- 废除此前直接播放单条 `SoundWave` 的做法！
- 所有高频动作（三英雄普攻、各类命中、暴击、海诺标枪穿透、米莱狄仆从/小兵攻击）必须各自准备 **2 ~ 4 份真实存在声音差异的变体 WAV**，通过 UE Python 装配为标准 **`USoundCue`**：
  - 内部链接 `Random` 变体选择节点 → `Modulator` 节点（微幅随机 `Pitch ∈ [0.94, 1.06]`、`Volume ∈ [0.92, 1.04]`）→ 绑定对应的 `SoundClass`、`SoundAttenuation` 与 `SoundConcurrency`；
  - 每次挥棍、每次掷矛不再像电子打字机一样机械一模一样，而是像真实动作游戏般富有自然起伏。

### 1.3 精细化命中音分流（彻底告别全游戏共用 1 个 `S10_Hit`）
核查与升级战斗命中表现层（`MobaGCN_CombatHit`、`UMobaGameplayAbility`、`AMobaProjectileBase`、各英雄技能 Cue）：
- 不再让所有英雄与技能一律回调到单一 `S10_Hit`；
- 按**攻击材质 / 英雄风格 + 受击目标材质（肉体 vs 建筑石材金属）**精确分流播发对应 `USoundCue`（统一保持 `TSoftObjectPtr<USoundBase>` + 与 `AnimNotify` / 碰撞帧同步）：
  - 六耳普通/重击棍砸肉体 vs 六耳重击暴击金鸣 vs 六耳碎石技能命中；
  - 海诺远程标枪穿透脆扎命中 vs 海诺近战利刃切肉；
  - 米莱狄脉冲弹命中 vs 脉冲激光灼击 vs 电磁震击；
  - 任意单位攻击**防御塔 / 水晶**时追加/切为厚重沉闷的“石材金属撞击护盾”质感音！

---

## 2. 支柱二 · 高质量真实分层音源获取与专业 DSP 精修（Phase 15B）

1. **彻底淘汰单薄合成蜂鸣音**：
   - 严禁继续用纯正弦波扫频凑数！
   - 优先从正规开源免版税 / **CC0 许可**游戏音效库（如 Kenney Audio、OpenGameArt CC0、Freesound CC0 精选素材）获取真实高质量底材录音（真实长棍破风、铁棒撞击、岩石碎裂塌落、金属刃击、清脆晶石/琉璃穿刺、脉冲激光/电弧伺服、重物空投砸地、真实金属硬币撞击、石钟/玉磬轻鸣等）；
   - 将下载或使用的 CC0 素材来源与许可记录清晰写入 **`Docs/Audio_Licenses.md`** 留档，保证开源合规。
2. **多轨后期 DSP 精修与标准响度控制（`48 kHz / 16-bit WAV`）**：
   - 利用 Python 音频处理脚本（如 `scipy` / `numpy` / `pydub` / `ffmpeg` 或多轨混音管线）对真实底材按角色物理特性做分层加工、多段 EQ 塑形、瞬态增强（Transient Shaping）、短厅堂空间卷积混响及 40~60Hz Sub-Bass 低频加厚（如把单次“挥风”与“实心击肉/裂岩声”叠层并精确对齐起振与峰值）；
   - 如个别极特殊魔法/脉冲高频层缺乏完美现成录音，可做细微物理建模辅助层叠加于真实采样之上，但主角质感必须来自真实复杂频谱与瞬间冲击动态；
   - 统一响度归一化与防削波安全限制：所有输出 WAV 严格保证 **Peak `<= -1.0 dBFS`**、有效 RMS/LUFS 均衡一致，无直流偏移、无首尾切音“咔哒”爆音（起止加 `3~5 ms` 淡入淡出）。

---

## 3. 支柱三 · 三英雄与全局声音设计规格（深度适配打击感 · Phase 15C）

### 3.1 心魔六耳（主题：厚重、铁棒破风、砸地裂岩、拳拳到肉的钝重打击感）
1. **普攻 A/B/C（3 变体 `SoundCue`）**：
   - 起手挥击：低中频浑厚的长棍破空呼啸（Heavy Stick Whoosh）；
   - 命中受击（3 变体）：沉闷扎实的钝重击肉声（Heavy Thud）+ 极轻的铁棍微震泛音，每棍都能听出“打在肉上、带着分量”。
2. **强化普攻（悟空式跃击一棒）**：
   - 跃起：干脆利落的高速破风升空声；
   - 落棍重砸（与 `0.055s` 顿帧 + XY/FOV 震屏同帧触发！）：**极其厚重的重棍砸地低频重炮（Sub-Thump）+ 金属暴击清脆裂响（Metallic Crit Crack）+ 细碎泥石震落尾音**。
3. **Q（定向长方形劈砍）**：
   - 大开大合的重棍横扫破风 → 命中瞬间带出**沉重打击 + 地面小碎石迸裂声**。
4. **W（立棍蓄力 + 偏移长方形跃击砸地）**：
   - 立棍蓄力：上棍瞬间一声实心铁棒稳稳顿地“咚” → 蓄力悬停期轻柔收敛的金色气流微风声；
   - 跃下砸地：重磅落地砸击 + 碎石飞溅 + 施加眩晕瞬间带一记低沉震慑余震。
5. **E 大招（原地立起巨型金箍棒 + 3D 环形掀翻岩石阵）**：
   - 前摇蓄势：短暂急速凝聚的空气抽吸风压；
   - 巨棒轰然砸地拔起瞬间：**天降重铁巨柱撞击声 + 40~60Hz 低频重炮震波 + 真实 3D 巨岩翻起与大批碎石翻滚滚落声（1.0~1.5s 立体石块余韵） + 金箍金属钟鸣颤音**，成为全场压迫感最强的一声！

### 3.2 海诺（主题：清脆、通透、锐利穿刺、时空星晶鸣响）
1. **远程 Q（水平穿透光矛，核心重点！）**：
   - 掷出瞬间：清冽高速的星芒破空锐啸；
   - **标枪扎中每个敌人时（逐目标独立触发）**：极其清脆、紧致、带玻璃/星晶高频穿透感的 **“铮/叮——脆扎”** 声（高瞬态 3~6kHz 清脆穿刺音头 + 极短优雅晶石裂响，穿透 2~3 个小兵/英雄时如连珠脆响，绝不沉闷发糊！）；
   - 触发命运印记回响追击（`BP_HainuoEcho`）命中时，叠加灵动清脆的高音星铃余韵。
2. **远程普攻 / 近战普攻 & 近战 Q**：
   - 远程普攻：清亮轻快的星能法球弹射与小脆响受击；
   - 近战双刃（普攻 & 近战 Q 环斩）：冷冽锋锐的**双刃划破空气刃风声（Crisp Blade Slash）+ 利刃锐切受击脆响**，和六耳的重棍钝击形成鲜明听觉区分。
3. **W（位移 + 切态 + 立锚点）**：
   - 短促空灵的时空折跃风铃滑音；切远程/近战附带细微清雅的星杖/双刃切换微响；原地降下青金星盘锚点时发出柔和清澈的时空定锚微鸣。
4. **E 大招（展开 3D 穹顶领域 + 回溯）**：
   - 展开瞬间：一道透明空灵的时空谐振铺开声 + 持续期轻柔微弱的流沙星晶环绕声；
   - 领域结束完成时间回溯：短促干脆的时间倒流收束轻响。

### 3.3 米莱狄（主题：精准机械、伺服驱动、脉冲激光、电磁内爆）
1. **普攻**：轻快精准的能量脉冲发射音（微弱科技“咻”感但不刺耳）+ 清爽的微型能量击中灼音。
2. **Q（空中力量飞行器）**：
   - 1 段起飞：小型无人机螺旋/离子推进掠空声；
   - 2 段分裂与重新合并：分裂瞬间清脆的机械双翼解锁声 + 飞行中高频但克制的紫色激光“滋滋”扫射脉冲 + 合并聚能光环微嗡。
3. **W（空投机械仆从）**：
   - 落地前 3D 空投光束降落的短促呼啸 + 砸地稳稳停住的**清脆金属着陆“咔嚓”声 + 机械伺服起身展开微响**；
   - 仆从攻击（走 `CON_MinionSwarm` 限流）：极轻巧、克制、不吵耳的微型机械小拳锤击声；仆从自爆发出短促干脆的微型爆破声。
4. **E 大招（浩劫磁场）**：
   - 发射与命中眩晕：高频锐利的电磁脉冲锁止“滋啪！”震击声；
   - 3 秒头顶悬浮磁场核心累积期间：随着累计伤害不断升高、电弧变密，声音呈微弱渐强升频（Ticking Charge Hum），预示大爆发即将引爆；
   - 3 秒到期内爆瞬间：触发**厚实有力的 3D 球形电磁内爆重响（Electromagnetic Implosion Boom）**！

### 3.4 防御塔 / 水晶 / 兵线 / 野怪 / 环境 & 纯交互 UI（零人声、零 BGM）
1. **防御塔 & 水晶**：
   - 锁定敌方英雄警告音（`TurretLockAlert`）：高辨识度但不刺耳的警示双音脉冲（明确提醒玩家被塔/水晶盯上了）；
   - 塔/水晶发弹：沉稳有力的能源蓄能炮弹发射音；建筑受击：厚重石材金属沉响；摧毁倒塌：宏大真实的巨石坍塌轰鸣。
2. **小兵 & 河蟹 & 草丛进出**：
   - 小兵普攻与河蟹（`ATT_MinionSoft` + `CON_MinionSwarm`）：短促柔和的刀剑/远程轻响，绝不淹没英雄；
   - **草丛进出沙沙声**：本地玩家英雄进入/离开草丛瞬间播放极轻柔真实的草叶摩挲沙沙声（`BushRustle`），沉浸感极佳。
3. **纯交互 UI 与状态提示（零任何语音播报）**：
   - 选人点击（温润玉石轻叩）、锁定英雄（厚重国风金钟/青铜器鸣）、买装（清脆真实金属金币落袋声）、升级（干净柔和金属和弦上扬）、冷却中/缺蓝（极克制的低沉木石微叩）、回城引导（平稳能量汇聚音）、击杀/首杀/推塔/胜负（大气凝练的纯器乐/打击乐定音收尾）。

---

## 4. 支柱四 · 顺手修复六耳 W 立棍瞬间披风布料拉扯小尖刺（Phase 15D）

- **现状回顾**：在 Phase 14 验证截图 [P14_01_LiuEr_W_LandingRing_And_CobaltIndicators.png](../../Saved/Phase14_Verification/P14_01_LiuEr_W_LandingRing_And_CobaltIndicators.png) 中，六耳在瞬间抬升上棍时背后披风布料产生了一小角尖刺拉扯。
- **修法**：
  - 在 `AMobaLiuErCharacter` / `UMobaGA_LiuEr_W`（或立棍表现驱动回调中）进入与退出立棍垂直抬升的瞬间，显式对骨骼网格调用 `ForceClothNextUpdateTeleportAndReset()`（同步确保抬升位移在客户端表现平滑且不发生整秒级瞬移拉伸），消除立棍期间背后的布料尖刺穿模，让披风自然垂落。

---

## 5. 支柱五 · 波形质检、编译审计与全量回归门禁（Phase 15E）

全部改动完成后，按顺序执行以下完整校验并在 `Saved/Phase15_Verification/` 输出校验报告与视觉截图：

1. **客观音频波形与结构体检（自动化硬门禁）**：
   - 编写并执行波形校验脚本，遍历全部导入的新音效 WAV，硬断言：**无空文件、统一 48kHz、峰值严格 `<= -0.5 dBFS`（无削波爆音）、非单音纯正弦波（验证瞬态变化率与多频段频谱丰富度，彻底防止退化回蜂鸣音）**，输出 `Saved/Phase15_Verification/AudioReport.json`；
   - 生成并更新规范的 `Docs/Audio_Licenses.md` 记录全部素材来源与 CC0/自制说明；
2. **资产装配、编译与静态审计**：
   - 运行 Phase 15 音频脚本装配并保存全部 `SoundClass`、`SoundMix`、`SoundAttenuation`、`SoundConcurrency`、`USoundCue` 及各蓝图/DataAsset 绑定；
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 15 Build` → **0 Error、0 弃用警告**；
   - `python Scripts\AuditPhase.py 9` → **`Violations = 0`**（重点核查全部新增音效引用均为 `TSoftObjectPtr<USoundBase>`、Dedicated Server 零音频调用、`MobaPlayerController.cpp` 零英雄硬编码）；
   - `Scripts/TestEditorStartup.py` 全通过；
3. **Phase 15 专项验收（`Scripts/Test15AudioAndCloth.py`）**：
   - 验证所有 `USoundCue` 均已绑定正确的 `SoundClass`、`SoundAttenuation`、`SoundConcurrency` 及多个差异 `SoundWave` 变体；
   - 验证海诺 Q 标枪穿透多目标、六耳大招/强化普攻、米莱狄空投/电磁爆、防御塔/水晶锁敌警告、买装金币、进出草丛均绑定并触发各自专属的差异化 `SoundCue`（不再全共享旧版 `S10_Hit`）；
   - 验证客户端音效触发、5 仆从齐射并发限流不溢出，且 Dedicated Server 严格触发 `0` 个音频组件；
   - 截取并肉眼复核 `P15_01_LiuEr_PoleStand_CleanCloth.png`，确认六耳立棍蓄力时背后披风自然垂顺、**彻底无拉扯尖刺**；
4. **全量历史回归**：跑通 `Test14ComboAINexus.py`、`Test13FeelAndVFX.py`、`Test12Polish.py`、`Test11Overhaul.py`、`Test10Core.py`、`TestKeyboard.py`；
5. **进度台账与本地里程碑 Git 提交**：更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md)，按 `15A` → `15B` → `15C` → `15D` → `15E` 分段提交本地 Git Commit（**严禁 `git push`**），验收所有报告与截图无误后交付汇总。
