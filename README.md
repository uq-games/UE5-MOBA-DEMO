# MobaDemo (UE 5.9)

基于 **Unreal Engine 5.9** 的 1v1 联机 MOBA 示例工程（Dedicated Server + Gameplay Ability System + EnhancedInput）。

## 技术栈
- **引擎版本**：UE 5.9（`BuildSettingsVersion.Latest` / `EngineIncludeOrderVersion.Latest`）
- **核心模块**：`GameplayAbilities`、`GameplayTags`、`GameplayTasks`、`EnhancedInput`、`NavigationSystem`、`AIModule`、`UMG`、`NetCore`
- **网络架构**：Dedicated Server 权威校验 + 客户端移动预测

## 当前进度：Phase 0 已完成（含 Phase 1 待写骨架）
- **Phase 0（已完成并验收）**：
  - `AMobaPlayerState`：承载 `UMobaAbilitySystemComponent`（`Mixed` 复制模式、`SetNetUpdateFrequency(100.0f)`）与 `UMobaAttributeSet`，同步阵营属性 `TeamTag`。
  - `AMobaHeroCharacter`：在 `PossessedBy`（服务端）与 `OnRep_PlayerState`（客户端）完成双端 `InitAbilityActorInfo(PS, this)`。
  - `UMobaAttributeSet`：核心属性（`Health`、`MaxHealth`、`Mana`、`MaxMana`、`AttackDamage`、`Armor`、`MoveSpeed`）的 `REPNOTIFY_Always` 同步、`PreAttributeChange` 边界 Clamp、非同步 Meta Attribute `IncomingDamage` 伤害结算闭环。
  - `AMobaGameMode`：Dedicated Server 1v1 均衡分队（`Team.Blue` / `Team.Red`）与对应 `PlayerStart` 出生点匹配。
  - `L_Mojia1v1` / `L_Mojia1v1_Skybridge` 1v1 地图与 `Scripts/` 下的地图构建、材质及校验 Python 脚本。
- **Phase 1（骨架已就绪，核心函数预留 `// TODO(USER)`）**：
  - `AMobaHeroCharacter` 俯视角相机与朝向控制已实现，属性初始化及 `MoveSpeed` 双端联动留待手写。
  - `AMobaPlayerController` EnhancedInput 与客户端预测式右键寻路框架已搭建，核心逻辑留待按 [Docs/Phase1_Guide.md](Docs/Phase1_Guide.md) 分关实现。

## 仓库资产说明
由于第三方美术素材包（Paragon 英雄/小兵、KiteDemo、ParagonProps、SampleMap 等，约 40 GB）体积过大，已通过 `.gitignore` 排除在 Git 仓库之外；仓库仅保留核心 C++ 源码、配置、文档、脚本、核心蓝图（`Content/Blueprints/`）及自建地图资产（`L_Mojia1v1.umap`、`L_Mojia1v1_Skybridge.umap` 等）。拉取工程后如需完整场景与英雄模型，将对应 UE 资产包导入 `Content/Assets/` 即可。

## 文档与协作规范
- 工程规范与代码分工约束：[AGENTS.md](AGENTS.md)
- Phase 0 架构指南：[Docs/Phase0_Guide.md](Docs/Phase0_Guide.md)
- Phase 1 架构指南：[Docs/Phase1_Guide.md](Docs/Phase1_Guide.md)
- 墨家机关道地图搭建说明：[Docs/Mojia1v1_Map_Handoff.md](Docs/Mojia1v1_Map_Handoff.md)
