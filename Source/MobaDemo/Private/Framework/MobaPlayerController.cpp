#include "Framework/MobaPlayerController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Character/MobaHeroCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "MobaGameplayTags.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

AMobaPlayerController::AMobaPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void AMobaPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// TODO(USER): 仅主控客户端初始化 MOBA 输入模式与 EnhancedInput 映射上下文
	// [执行环境] Server 与对应主控 Client 均会调用 BeginPlay，但输入模式与 LocalPlayer 子系统仅存在于本地主控客户端
	// [实现步骤]
	// 1. 使用 if (!IsLocalController()) { return; } 隔离服务端执行。
	// 2. 配置 MOBA 鼠标模式：构造 FInputModeGameAndUI，设置 SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock) 与 SetHideCursorDuringCapture(false)，再调用 SetInputMode(...)。
	// 3. 获取 ULocalPlayer* -> UEnhancedInputLocalPlayerSubsystem*（GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()）。
	// 4. 若 DefaultMappingContext 有效，调用 InputSubsystem->AddMappingContext(DefaultMappingContext, 0)。
}

void AMobaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// TODO(USER): 绑定 EnhancedInput 的右键移动、滚轮缩放与 S 键急停
	// [执行环境] 主控 Client（SetupInputComponent 在创建本地 InputComponent 时触发）
	// [实现步骤]
	// 1. 将 InputComponent 转型为 UEnhancedInputComponent* 并检查 IsValid()。
	// 2. 若 MoveAction 有效：分别绑定 ETriggerEvent::Started 到 OnMoveStarted（单击立即寻路），以及 ETriggerEvent::Triggered 到 OnMoveTriggered（按住右键持续跟手寻路）。
	// 3. 若 ZoomAction 有效：绑定 ETriggerEvent::Triggered 到 OnZoomTriggered。
	// 4. 若 StopMoveAction 有效：绑定 ETriggerEvent::Started 到 OnStopMoveStarted。
}

void AMobaPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	// TODO(USER): 在主控客户端逐帧推进客户端寻路移动
	// [执行环境] Server 与主控 Client（服务端也会 Tick PlayerController）
	// [实现步骤]
	// 1. 仅在 IsLocalController() 下调用 FollowCachedPath()。
	// 2. 注意：严禁在 PlayerTick 中调用 Reliable RPC；客户端直接驱动 AddMovementInput 即可复用 CharacterMovement 的预测同步管线。
}

void AMobaPlayerController::StopAutoMove()
{
	// TODO(USER): 清空缓存路径并复位当前路点索引
	// [执行环境] 主控 Client
	// [实现步骤]
	// 1. 调用 CachedPathPoints.Reset()，并将 CurrentPathIndex 重置为 INDEX_NONE。
}

void AMobaPlayerController::OnMoveStarted()
{
	// TODO(USER): 右键按下瞬间立即强制重新计算一次路径
	// [执行环境] 主控 Client
	// [实现步骤] 调用 IssueMoveToCursor(true)。
}

void AMobaPlayerController::OnMoveTriggered()
{
	// TODO(USER): 右键按住持续拖动时按节流间隔重算路径
	// [执行环境] 主控 Client
	// [实现步骤] 调用 IssueMoveToCursor(false)。
}

void AMobaPlayerController::OnStopMoveStarted()
{
	// TODO(USER): S 键急停，中止当前自动寻路
	// [执行环境] 主控 Client
	// [实现步骤] 调用 StopAutoMove()。
}

void AMobaPlayerController::OnZoomTriggered(const FInputActionValue& Value)
{
	// TODO(USER): 响应鼠标滚轮输入并调用英雄俯视角镜头缩放
	// [执行环境] 主控 Client
	// [实现步骤]
	// 1. 检查 IsLocalController()。
	// 2. 将 GetPawn() 转型为 AMobaHeroCharacter*，校验有效后调用 Hero->AdjustCameraZoom(Value.Get<float>())。
}

void AMobaPlayerController::IssueMoveToCursor(bool bForceRepath)
{
	// TODO(USER): 发射鼠标射线获取点击落点，并基于客户端 NavMesh 生成移动路径
	// [执行环境] 仅主控 Client（Autonomous Proxy 本地发起寻路，由 CharacterMovement 预测同步到服务端）
	// [实现步骤]
	// 1. 校验 IsLocalController()、CanIssueMoveCommand()，以及 GetWorld() / GetPawn() 有效。
	// 2. 节流判断：若 !bForceRepath 且 LastRepathTime >= 0.0f，且 (CurrentTime - LastRepathTime) < ContinuousMoveRepathInterval，直接 return。
	// 3. 调用 GetHitResultUnderCursor(ECC_Visibility, false, HitResult) 获取地面落点；检查返回值为 true 且 HitResult.bBlockingHit。
	// 4. 更新 LastRepathTime = CurrentTime，调用 UNavigationSystemV1::FindPathToLocationSynchronously(this, PawnLocation, HitResult.ImpactPoint) 算路：
	//    - 若 NavPath 有效且 PathPoints.Num() >= 2：保存 CachedPathPoints = NavPath->PathPoints，并将 CurrentPathIndex 设为 1（0 号点是角色当前位置）。
	//    - 若 NavPath 有效且 PathPoints.Num() == 1：说明已在终点附近，调用 StopAutoMove()。
	//    - 若客户端 NavMesh 不可用（例如尚未勾选 Project Settings -> Navigation System -> Allow Client Side Navigation）：可在 GetNetMode() == NM_Client 时用 bLoggedMissingClientNavMesh 打印一次 Warning 提示，并退化为两点直线路径 { PawnLocation, TargetLocation } 兜底。
}

void AMobaPlayerController::FollowCachedPath()
{
	// TODO(USER): 逐帧沿 CachedPathPoints 推进路点并驱动 AddMovementInput
	// [执行环境] 仅主控 Client（由 PlayerTick 在 IsLocalController() 下调用）
	// [实现步骤]
	// 1. 检查 CurrentPathIndex != INDEX_NONE 且 CachedPathPoints.IsValidIndex(CurrentPathIndex)，无效直接 return。
	// 2. 检查 CanIssueMoveCommand() 与 GetPawn() 有效；若角色死亡或被控，立即调用 StopAutoMove() 并 return。
	// 3. 使用 while 循环推进已到达的路点：当 CachedPathPoints.IsValidIndex(CurrentPathIndex) 且 FVector::Dist2D(PawnLocation, CachedPathPoints[CurrentPathIndex]) <= PathAcceptanceRadius 时递增 CurrentPathIndex。
	// 4. 若所有路点已走完（!IsValidIndex），调用 StopAutoMove() 并 return。
	// 5. 计算当前位置指向目标路点的水平方向向量（MoveDirection.Z = 0.0f），非零时调用 ControlledPawn->AddMovementInput(MoveDirection.GetSafeNormal(), 1.0f)。
}

bool AMobaPlayerController::CanIssueMoveCommand() const
{
	// TODO(USER): 检查当前英雄是否允许执行移动指令（接入 GAS 控制状态 Tag 校验）
	// [执行环境] 主控 Client
	// [实现步骤]
	// 1. 获取 GetPawn()，若无效返回 false。
	// 2. 将 Pawn 转型为 IAbilitySystemInterface* 并获取 UAbilitySystemComponent*。
	// 3. 若 ASC 有效，检查 ASC->HasMatchingGameplayTag(MobaTags::State_Dead) || ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun)；命中任意一项返回 false。
	// 4. 其余情况返回 true。

	return true;
}
