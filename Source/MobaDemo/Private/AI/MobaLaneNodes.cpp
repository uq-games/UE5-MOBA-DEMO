#include "AI/MobaLaneNodes.h"
#include "AI/MobaMinionAIController.h"
#include "BehaviorTree/BlackboardComponent.h"

UMobaBTS_MinionEvaluate::UMobaBTS_MinionEvaluate()
{
	INIT_SERVICE_NODE_NOTIFY_FLAGS();
	NodeName = TEXT("Refresh target and lane");
	Interval = .15f;
	RandomDeviation = 0;
}
void UMobaBTS_MinionEvaluate::TickNode(UBehaviorTreeComponent& Tree, uint8* Memory, float Delta)
{
	Super::TickNode(Tree, Memory, Delta);
	if (auto* AI = Cast<AMobaMinionAIController>(Tree.GetAIOwner()))
		AI->EvaluateLane();
}
void UMobaBTD_BlackboardBool::Observe(FName Key)
{
	BlackboardKey.SelectedKeyName = Key;
	FlowAbortMode = EBTFlowAbortMode::Both;
	OperationType = EBasicKeyOperation::Set;
	NodeName = Key.ToString() + TEXT(" is set");
}
UMobaBTD_HasGoal::UMobaBTD_HasGoal()
{
	NodeName = TEXT("CombatTarget or LaneGoalActor");
}
bool UMobaBTD_HasGoal::CalculateRawConditionValue(UBehaviorTreeComponent& Tree, uint8* Memory) const
{
	const auto* BB = Tree.GetBlackboardComponent();
	return BB && (BB->GetValueAsObject(MobaBB::Target) || BB->GetValueAsObject(MobaBB::Goal));
}
UMobaBTT_Blocked::UMobaBTT_Blocked()
{
	NodeName = TEXT("Blocked - Stop and wait");
	WaitTime = .12f;
}
EBTNodeResult::Type UMobaBTT_Blocked::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Tree.GetAIOwner(); AI && AI->HasAuthority())
		AI->StopMovement();
	return Super::ExecuteTask(Tree, Memory);
}
UMobaBTT_MinionAttack::UMobaBTT_MinionAttack()
{
	NodeName = TEXT("CombatAttack");
	WaitTime = .12f;
}
EBTNodeResult::Type UMobaBTT_MinionAttack::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaMinionAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->AttackTarget();
	return Super::ExecuteTask(Tree, Memory);
}
UMobaBTT_MinionAdvance::UMobaBTT_MinionAdvance()
{
	NodeName = TEXT("ChaseOrPush");
	WaitTime = .12f;
}
EBTNodeResult::Type UMobaBTT_MinionAdvance::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaMinionAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->PushLane();
	return Super::ExecuteTask(Tree, Memory);
}
