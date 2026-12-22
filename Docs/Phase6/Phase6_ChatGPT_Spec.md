# MobaDemo Phase 6 — ChatGPT 全量开发任务书（小地图、再来一局闭环、音效插槽、调试命令与完整 Demo 总验收）

> **用途**：交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 6** 收官完善与全流程端到端总验收。
> **前置必读**：[AGENTS.md](../../AGENTS.md)、[总路线图](../Master_Roadmap_Phase3B_to_6.md)、[Progress_Ledger.md](../Progress_Ledger.md)（确认 Phase 3B ~ Phase 5C 已全部 `[PASSED]`）。
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. Phase 6 目标

把已具备完整玩法系统的 `MobaDemo` 打磨成**可随时开局、重玩、录制简历演示视频、经得起面试现场打开运行**的完整 MOBA Demo：
1. **实时小地图（Minimap）**：对接 Phase 4 真断流视野，支持点击/拖动跳转自由相机视野。
2. **完整对局循环（再来一局 / 返回选人）**：摧毁水晶结算后一键重开选人并无缝开启第二局，零残留定时器/委托/GE。
3. **音效与战况播报插槽（资产驱动）**：击杀、推塔、商店交易、技能命中预留可配音效与播报横幅事件。
4. **演示调试控制台命令（`#if !UE_BUILD_SHIPPING`）**：方便快速加钱、满级、清 CD、刷兵以录屏或现场演示。

---

## 2. 模块 1：实时小地图（`UMobaMinimapWidget`）

1. **纯客户端 ViewModel + UMG 蓝图驱动**（仅 `IsLocalController()` 且在 `WBP_BattleHUD` 内挂载，**严禁在 C++ 使用 `SNew` 手写布局**）：
   - 暴露配置：`FVector2D WorldMin = FVector2D(-6500.0, -2600.0)`、`FVector2D WorldMax = FVector2D(6500.0, 2600.0)`（对齐 Phase 4 战争迷雾世界范围）；可选小地图底图与相机视口框引用；
   - **蓝红双阵营朝向对齐（非常关键）**：
     - 参考 Phase 3A 的相机镜像设计：蓝方相机偏航 `-45°`、红方偏航 `+135°`（双方均感觉从左下推向右上）。小地图坐标映射函数 `WorldToMinimapUV(const FVector& WorldPos, FGameplayTag LocalTeamTag)` 需支持按 `LocalTeamTag` 自动旋转/镜像，保证“左下是自己泉水、右上是敌方基地”，或固定全局方位并在相机框清晰标明，推荐与屏幕视角保持一致的镜像映射！
2. **动态单位数据采集与视野天然对齐**：
   - 定时（如 `10 Hz`，`0.1s`）在客户端安全遍历存活的 `AMobaCharacterBase`（英雄、小兵、野怪、召唤物）与 `AMobaStructureBase`（外塔、水晶），输出精简图标数据数组（`FMobaMinimapMarker`：类型 Tag、阵营关系、归一化 UV 位置、存活状态）交给 `WBP_BattleHUD` / `WBP_Minimap` 的 `BlueprintImplementableEvent OnMinimapMarkersUpdated(...)` 渲染；
   - **零透视安全保障**：因为 Phase 4 的 `IsNetRelevantFor` 已经让草丛里或视野外的敌方英雄/小兵在当前客户端不存在，所以客户端小地图天然**不会画出任何没有视野的敌方单位**！同时可接收 Phase 4 的战争迷雾 `CanvasRenderTarget2D` 叠加作为小地图底图遮罩。
3. **点击小地图移动镜头**：
   - 提供 `UFUNCTION(BlueprintCallable) void PanCameraToMinimapUV(const FVector2D& NormalizedUV)`：反算世界坐标后通知 `UMobaCameraControlComponent` 解锁并聚焦到目标点，松开或按 `Space` 一键回锁英雄。

---

## 3. 模块 2：完整对局循环（「再来一局 / 返回选人」）

1. **结算端交互与服务端重置**：
   - 在 `UMobaHUDWidget` 增加 `UFUNCTION(BlueprintCallable) void RequestRematch();`（绑定到 `WBP_BattleHUD` 结算界面的“再来一局”按钮），转发给 `AMobaPlayerController::Server_RequestRematch()`（`Reliable` RPC）；
   - `AMobaGameMode` 收到后（任意一方点击或双方确认后短暂倒计时，如 `1.5s`，可配置为单人测试直接触发）：
     - 调用安全的无缝切换或重载当前地图 `GetWorld()->ServerTravel(TEXT("/Game/Assets/Maps/L_Mojia1v1?listen") /* 或保持当前 DedicatedServer 地图路径重启 */)`，重新进入纯净的 `EMobaMatchPhase::HeroSelect`！
     - **注意 PIE `ServerTravel` 兼容性**：在 PIE 单进程 Dedicated Server 测试环境下验证 `ServerTravel`（需确认 `GameMode` 支持平滑/非平滑重连且不会让 PIE 断开双客户端连接）；如果 PIE `ServerTravel` 存在引擎限制，应实现干净的 `ResetLevel` / 状态重置兜底（清除所有旧定时器、召唤物、投射物、野怪/小兵、重置塔与水晶血量与 `State.Structure.Protected`、清除双方 `PlayerState` 上装备 GE / 等级 / 金币 / K-D / 技能并回到 `HeroSelect`）。无论采用哪种方式，**必须在 2P PIE 中连续跑完第 1 局 → 点击再来一局 → 选不同英雄完整开始第 2 局**。

---

## 4. 模块 3：音效插槽、战况横幅与调试命令

1. **资产驱动音效与战况播报**：
   - 在 `UMobaGameplayAbility`（激活/命中音效）、`AMobaStructureBase`（摧毁音效）、`UMobaGCN_CombatHit`（受击音效）、`AMobaPlayerState`/商店反馈（购买成功音效）预留可选 `UPROPERTY(EditDefaultsOnly) TObjectPtr<USoundBase>` 插槽（空指针时安全跳过，无 `ConstructorHelpers`）；
   - 在 `AMobaGameState` / `UMobaHUDWidget` 增加轻量战况播报（如多播/通知 `OnMatchAnnouncement(FGameplayTag EventType, FGameplayTag TeamTag, ...)`：一血/击杀、外塔被摧毁、精英野怪击杀）。
2. **演示调试控制台命令（`UMobaCheatManager : public UCheatManager`，仅 `#if !UE_BUILD_SHIPPING`）**：
   - 挂载到 `AMobaPlayerController::CheatClass = UMobaCheatManager::StaticClass();`（仅非 Shipping 包生效，且关键状态修改必须在服务端执行或通过开发用 `Server` Cheat 路由到权威端）：
     - `MobaAddGold(int32 Amount)`：加金币测出装；
     - `MobaSetLevel(int32 TargetLevel)`：跳级测成长与属性；
     - `MobaResetCooldowns()`：清技能冷却与回满蓝；
     - `MobaSpawnWave()`：立即刷一波兵；
     - `MobaToggleGod()`：无敌开关（测拆塔/演示走位）。

---

## 5. 最终完整 Demo 2P Dedicated Server PIE 总验收清单（必过门禁）

完成 Phase 6 后，请执行一次**完整的双局端到端总验收**（保存结果至 `Saved/Phase6_Verification/` 并更新 [Progress_Ledger.md](../Progress_Ledger.md)）：

| 验收项 | 操作与预期结果 | 实测状态 |
| :--- | :--- | :--- |
| **编译与全量静态红线审计** | `MobaDemoEditor Win64 Development` 0 Error、0 UE 5.9 弃用警告；全工程无 `ConstructorHelpers`、无 `SNew`、无 `Tick` `Reliable` RPC、无 `NetMulticast` 持续状态特效 | `[ ]` |
| **第 1 局全系统贯通（例：猴子 vs 机械师）** | 1. 选人锁定生成对应英雄；2. 吃塔后血包、打中立河蟹/魔眼拿 Buff、补兵买 6 件套/卖装备；3. 进草隐身 `IsNetRelevantFor` 断流、出草/出手显形、迷雾贴图实时变化；4. 双方 3 技能 + 大招 + 召唤物拆外塔、解锁水晶、摧毁水晶弹出胜负结算 | `[ ]` |
| **小地图实时性与视野隔离** | 小地图与主视角朝向一致，仅显示己方与有视野的敌方图标，点击小地图可跳转自由视角观察，按 `Space` 回锁 | `[ ]` |
| **再来一局无缝重开（第 2 局：法师 vs 猴子）** | 第 1 局结算界面点击“再来一局”，双客户端安全回到 `HeroSelect`，改选 `Hainuo` vs `LiuEr` 锁定进入第 2 局：金币/等级/装备/塔防保护锁/小兵波次/野怪/技能冷却全部干净重置，无旧局定时器残留或崩溃 | `[ ]` |
| **调试作弊命令** | `MobaAddGold`、`MobaSetLevel`、`MobaResetCooldowns`、`MobaSpawnWave` 在 PIE 2P 环境下均由服务端权威生效并正常同步到客户端 | `[ ]` |

> 全部通过后，在 [Progress_Ledger.md](../Progress_Ledger.md) 将 Phase 6 标记为 `[PASSED]`，至此 `MobaDemo` 完整可玩 1v1 MOBA Demo 开发闭环全部达成。
