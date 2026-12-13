# 海诺与米莱狄资产接入计划

## 参考与取舍

- **海诺**盯住长柄环首神杖、蓝金色远程投掷、近身环扫，以及能在俯视角认出的回溯记录点。以工程已有的 Gideon 做法师本体，沿用其施法动作和传送表现作参考。法杖独立装配，后续再换成蓝金色环首武器和近战刃。 [腾讯英雄页](https://pvp.qq.com/web201605/herodetail/563.shtml) · [Fab · Gideon](https://www.fab.com/listings/51935254-f70f-400a-8ca5-91a3e1b83e3b)
- **米莱狄**盯住机械臂、飞行器与地面仆从三个能从高处区分的轮廓。用带机械臂和施法动作的 Gadget 做本体。飞行器用高悬浮的圆形机体和扫射尾迹，地面仆从用矮小双足轮廓，落地点与大招标记各用一种形状。 [腾讯英雄页](https://pvp.qq.com/web201605/herodetail/504.shtml) · [Fab · Gadget](https://www.fab.com/listings/52a621fd-28bb-4898-a2e7-93229a40e3f4)

## 资产与来源

Fab 的 Gadget 整包已加到 `/Game/ParagonGadget`。安装选取 Fab 提供的 UE 5.8 包，目标工程为 UE 5.9。英雄网格是 `Characters/Heroes/Gadget/Meshes/Gadget`，候选施法片段为同级 `Animations/Cast` 和 `Animations/Ability_Q`。`Meshes/gadget_bot` 可优先试作同风格飞行器，`FX/Abilities/VisionBot` 和 `FX/Abilities/StickyBomb` 可取爆炸与目标附着表现。按工程已有做法，整包留在本地并加入 `.gitignore`。在新工作副本通过 Fab 库的「虚幻争霸：盖姬」添加到工程即可补齐。

新导入的开放素材位于 `/Game/Assets/HeroPrototypes`，重导入源文件位于 `ArtSource/HeroPrototypes`。下表路径省略了 `/Game/Assets/HeroPrototypes/` 前缀。

| 用途 | UE 里从哪里打开 | 来源 |
| --- | --- | --- |
| 海诺法杖 | `Hainuo/Staff/Hainuo_PrototypeStaff/StaticMeshes/Hainuo_PrototypeStaff`，同目录树包含材质和三张贴图 | TCCDev，CC0。[Stylized Wizard Staff](https://opengameart.org/content/stylized-wizard-staff) |
| 地面机械仆从 | `Milady/GroundRobot/OriginalFBX/Quaternius_GroundAttendant`，同目录有 Idle、Running、Punch、Death 等 14 段动画。`GroundRobot/Quaternius_AnimatedRobot` 为可参考或取零件的拆件版 | Quaternius，CC0。[作者包](https://quaternius.com/packs/animatedrobot) · [原始 FBX 下载页](https://opengameart.org/node/89467) · [GLB 下载页](https://poly.pizza/m/QCm7qe9uNJ) |
| 空中飞行器备选 | `Milady/Drone/Quaternius_RobotEnemyFlying/SkeletalMeshes`，机体分成 `Sphere_001`、`Cube_000`，带 Idle、Shoot、Dead 等 6 段动画 | Quaternius，CC0。[Robot Enemy Flying](https://poly.pizza/m/lF3jeRJwiH) |

Gideon 本体用 `/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Meshes/Gideon`，可以从同级 `Animations/Cast` 开始筛动作。优先在项目自有的表现层装配商店资源。保留 Fab 包的原始路径和内部引用，遵守 Paragon 资产的 Unreal Engine 使用范围及商标限制。

## 后续进入工程的顺序

1. **先做纯表现预览。** 在独立预览中按实际 MOBA 镜头高度比较两名英雄、仆从和飞行器的尺寸。海诺试持杖手骨插槽、法杖朝向、远近姿势和记录点。米莱狄试施法动作、仆从的跑动与攻击、飞行器悬浮和射击。地面仆从用 FBX 整体网格，飞行器首选 Gadget 自带机体。采用 Quaternius 备选时，先核对两个网格的相对位置、绑定姿势和 Shoot 的变形。验证俯视角轮廓后再做角色材质配色和特效定稿。
2. **先接能在当前 1v1 里验证的机制。** 海诺先做远程直线投掷与命中印记，再做近战环扫和位移切形态，最后做只针对自身的位置回溯。米莱狄先验证地面召唤、仆从索敌、攻击与到期清理，再验证飞行器扫射、分裂和大招集火标记。第一轮用简单的预警环、拖尾、命中闪光和爆炸组织表现，所需 Niagara 可从 [Epic Niagara Examples Pack](https://www.fab.com/listings/0e188eca-4e54-4fb2-a9ed-d8b8a565e600) 挑选。
3. **随对线系统接入建筑互动。** 防御塔具备服务端权威血量、死亡状态和目标筛选后，再验证米莱狄标塔和仆从集火。海诺的塔回溯排在塔状态记录之后。需要同时测试目标销毁、重生、仆从到期和双方客户端的表现。

### 未来与现有 GAS 的接点

- 英雄共用 MobaDemo 的 `AMobaHeroCharacter` 路径，ASC 与 AttributeSet 继续由 `AMobaPlayerState` 持有。后续用角色自己的 Mesh、AnimBP、Montage 和动画通知接施法帧，按角色授予各自的 Ability。当前 `GA_SkillQ` 的圆形范围判定可作链路参考，直线投掷、位移、地面召唤和单目标标记各自使用合适的目标数据。
- 记录点、形态、召唤数量、仆从生成和伤害由服务端裁定。持续标记、记录点与领域表现通过 GameplayCue 同步。能被选中和打死的仆从在自己的 Actor 上持有 ASC 与 AttributeSet，伤害沿用 `IncomingDamage` 的结算链路。飞行器按技能载体处理，独立 Actor 上的服务端命中与客户端网格/FX 分开验证。
- 将新增的预览蓝图和随后实现的英雄蓝图放在项目自有目录。先验证原型的玩家输入、切形态或召唤，再决定何时接英雄选择、阵营出生与默认 GameMode。

## 验证状态

- UE 5.9 的 `LoadPackage` 命令验证了法杖、地面仆从及其 Punch 片段、飞行器机体及其 Shoot 片段可以重新加载。Gideon 模型和 Cast 片段也能加载，旧 `Gideon_SkeletonRig` 引用仍有 UE4 `Rig` 类加载警告。
- Gadget 的本体网格、Cast、Ability_Q、`gadget_bot` 以及爆炸和附着特效通过了独立加载，仅报旧 `Paragon_Proto_Retarget` 的 `Rig` 类警告。另查 `Gadget_AnimBlueprint` 时，它引用的示例 `GadgetPlayerCharacter` 带有旧 XRBase 节点和旧输入映射，触发了蓝图编译错误。接入时以已验证的源网格和动画序列为素材，在 MobaDemo 下建立独立 AnimBP。
- 飞行器 GLB 导入有多蒙皮绑定矩阵及绑定姿势警告，仆从原始 FBX 有 UV 与绑定姿势警告。比例、运动和材质在俯视视角的表现待做预览验收。
