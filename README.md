# MobaDemo (UE 5.9)

基于 **Unreal Engine 5.9** 的 1v1 联机 MOBA 示例工程（Dedicated Server + Gameplay Ability System + EnhancedInput）。

## 技术栈
- **引擎版本**：UE 5.9（`BuildSettingsVersion.Latest` / `EngineIncludeOrderVersion.Latest`）
- **核心模块**：`GameplayAbilities`、`GameplayTags`、`GameplayTasks`、`EnhancedInput`、`NavigationSystem`、`AIModule`、`UMG`、`NetCore`
- **网络架构**：Dedicated Server 权威校验 + 客户端移动预测

## 当前进度
- **Phase 0（已完成并验收）**：
  - `AMobaPlayerState`：承载 `UMobaAbilitySystemComponent`（`Mixed` 复制模式、`SetNetUpdateFrequency(100.0f)`）与 `UMobaAttributeSet`，同步阵营属性 `TeamTag`。
  - `AMobaHeroCharacter`：在 `PossessedBy`（服务端）与 `OnRep_PlayerState`（客户端）完成双端 `InitAbilityActorInfo(PS, this)`。
  - `UMobaAttributeSet`：核心属性（`Health`、`MaxHealth`、`Mana`、`MaxMana`、`AttackDamage`、`Armor`、`MoveSpeed`）的 `REPNOTIFY_Always` 同步、`PreAttributeChange` 边界 Clamp、非同步 Meta Attribute `IncomingDamage` 伤害结算闭环。
  - `AMobaGameMode`：Dedicated Server 1v1 均衡分队（`Team.Blue` / `Team.Red`）与对应 `PlayerStart` 出生点匹配。
  - `L_Mojia1v1` / `L_Mojia1v1_Skybridge` 1v1 地图与 `Scripts/` 下的地图构建、材质及校验 Python 脚本。
- **Phase 1（编译与双客户端 Dedicated Server PIE 通过）**：
  - `AMobaPlayerController` 接入 Enhanced Input、本地 NavMesh 算路、客户端路点追踪和 `S` 键停止指令。
  - `AMobaCameraRig` 为本地 Controller 提供锁定跟随、自由平移和死亡观战。`AMobaHeroCharacter` 将 GAS 移速同步到双端的 `CharacterMovement`。
  - `AMobaPlayerState` 在服务端为每个玩家状态应用一次初始属性 GE。
  - `L_Basic` 与 `L_Mojia1v1` 已实测双客户端移动。动画过渡、长按转向和本地地面指令反馈已配置并验证。
- **Phase 2A**：左键普攻，GAS 同步瞄准与蒙太奇命中帧。Q 提交蓝耗和冷却，在范围内造成伤害并施加眩晕。服务器结算护甲与击杀，双方可看到头顶血蓝条。
- **Phase 2B**：按住 Q 预瞄、松开施放。新增敌方右键追击、战斗 HUD、击杀比分、伤害飘字和泉水复活。UE 5.9 `MobaDemoEditor Win64 Development` 编译通过，`L_Mojia1v1` 的 Dedicated Server + 双客户端 PIE 共通过 35 项检查。

## 仓库资产说明
由于第三方美术素材包（Paragon 英雄/小兵、KiteDemo、ParagonProps、SampleMap 等，约 40 GB）体积过大，已通过 `.gitignore` 排除在 Git 仓库之外；仓库仅保留核心 C++ 源码、配置、文档、脚本、核心蓝图（`Content/Blueprints/`）及自建地图资产（`L_Mojia1v1.umap`、`L_Mojia1v1_Skybridge.umap` 等）。拉取工程后如需完整场景与英雄模型，将对应 UE 资产包导入 `Content/Assets/` 即可。

Phase 2 的角色蒙太奇和 Cascade 特效引用 `Content/Assets/Heroes/Greystone/` 与 `Content/Assets/Heroes/ParagonSunWukong/`。在新检出的工程中，按原目录放回对应资产后再运行完整战斗场景。头顶 UI 和状态贴图的源 PNG 位于 [ArtSource/Phase2A](ArtSource/Phase2A/)。

## 文档与协作规范
- 工程规范与代码分工约束：[AGENTS.md](AGENTS.md)
- Phase 0 架构指南：[Docs/Phase0_Guide.md](Docs/Phase0_Guide.md)
- Phase 1 原始分关练习与编辑器配置参考：[Docs/Phase1_Guide.md](Docs/Phase1_Guide.md)
- Phase 1 Code Review 修复与实测记录：[Docs/Backlog/AI_Phase1_CodeReview_Issues.md](Docs/Backlog/AI_Phase1_CodeReview_Issues.md)
- 相机解耦与死亡观战实测：[Docs/Backlog/Camera_Decoupling_And_Death_Spectate.md](Docs/Backlog/Camera_Decoupling_And_Death_Spectate.md)
- Phase 2A 审查记录：[Docs/Backlog/AI_Phase2A_CodeReview_Issues.md](Docs/Backlog/AI_Phase2A_CodeReview_Issues.md)
- Phase 2B 实测与学习交接：[Docs/Phase2/Phase2B_Study_Handoff.md](Docs/Phase2/Phase2B_Study_Handoff.md)
- 墨家机关道地图搭建说明：[Docs/Mojia1v1_Map_Handoff.md](Docs/Mojia1v1_Map_Handoff.md)
