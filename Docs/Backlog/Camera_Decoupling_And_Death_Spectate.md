# 相机与英雄解耦

## 所有权与切换

- `AMobaPlayerController` 为本地玩家生成一个 `AMobaCameraRig`，通过 `SetViewTarget()` 将其设为相机目标。Rig 由 Controller 持有，只在本机存在，在 Controller `EndPlay()` 时销毁。
- `AMobaCameraRig` 持有相机与弹簧臂，负责平滑跟随、屏幕相对平移和缩放。首次跟随、换 Pawn、当前焦点与英雄距离超过 `1200 cm` 或按空格回锁时，相机立即对准英雄。俯视角 `Pitch=-55°`、`Yaw=-90°`，臂长范围 `800–2000 cm`，每格滚轮 `120 cm`。自由平移速度 `1800 cm/s`。
- `AMobaHeroCharacter` 提供位置和当前 `State.Dead` 查询。Controller 在 `UpdateCameraManager()` 中按照当前 Pawn 与玩家的锁定偏好驱动 Rig。`State.Dead` 生效、Pawn 被销毁或尚未分配时，Rig 保留当前观察位置，进入自由观察。锁定玩家获得存活的新 Pawn 后自动回锁，主动解锁的玩家保持自由视角。

## 操作

| 输入 | 行为 |
|---|---|
| `Y` | 有存活英雄时切换锁定与自由视角 |
| `Space` | 有存活英雄时立即回锁并对准英雄 |
| 方向键 | 在自由视角中按屏幕方向平移 |
| 滚轮 | 两种视角均可缩放 |

移动和急停继续使用现有 Enhanced Input。`Y` 和空格由 Controller 创建本地运行时 Enhanced Input 映射，滚轮复用 `ZoomAction`。死亡观战读取现有 GAS 状态和 Pawn 生命周期。边缘卷屏及小地图跳转可在未来驱动同一 Rig。

## 编译与双客户端 PIE 验证

2026-12-06 用 UE 5.9 编译 `MobaDemoEditor Win64 Development` 成功，更新了 `Binaries/Win64/UnrealEditor-MobaDemo.dll`。通过 Unreal MCP 在 `L_Mojia1v1` 启动专用服务器和两个渲染客户端。

| 场景 | 实测结果 |
|---|---|
| 进图与镜头隔离 | 专用服务器有 0 个 Rig，每个客户端有 1 个 Rig。各自锁定本地英雄，操作 Client 1 时 Client 2 的镜头位置和缩放保持原值。 |
| 跟随、自由观察与回锁 | 右键点地时，锁定镜头跟随英雄；按 `Y` 解锁后，方向键可平移，英雄继续响应右键，镜头留在自由观察位置。按空格立即对准英雄。 |
| 死亡且仍持有 Pawn | 服务端施加临时 `State.Dead`，客户端接收该标签，相机停在原处。方向键与滚轮有效，按空格不拉回已死亡英雄。 |
| 解除占有与换 Pawn | 销毁旧 Pawn 后相机留在原处，仍可平移与缩放。服务端 `RestartPlayer()` 生成新 Pawn 后，原来锁定的玩家自动跟随，缩放沿用此前的 `1230 cm`。第二次换 Pawn 前主动解锁，换 Pawn 后仍保持自由视角，按空格可回锁。 |

死亡与换 Pawn 由 PIE 注入标签及显式重生触发，用于验证相机在各阶段的行为。
