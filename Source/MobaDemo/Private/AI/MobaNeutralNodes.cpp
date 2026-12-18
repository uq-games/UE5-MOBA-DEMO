#include "AI/MobaNeutralNodes.h"
#include "AI/MobaNeutralAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

UMobaBTS_NeutralEvaluate::UMobaBTS_NeutralEvaluate()
{
	INIT_SERVICE_NODE_NOTIFY_FLAGS();
	NodeName = TEXT("Evaluate territory and patience");
	Interval = .1f;
	RandomDeviation = 0;
}
void UMobaBTS_NeutralEvaluate::TickNode(UBehaviorTreeComponent& Tree, uint8* Memory, float Delta)
{
	Super::TickNode(Tree, Memory, Delta);
	if (auto* AI = Cast<AMobaNeutralAIController>(Tree.GetAIOwner()))
		AI->EvaluateCamp();
}
UMobaBTT_NeutralReturnHome::UMobaBTT_NeutralReturnHome()
{
	NodeName = TEXT("NeutralReturnHome");
	WaitTime = .1f;
}
EBTNodeResult::Type UMobaBTT_NeutralReturnHome::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaNeutralAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->NeutralReturnHome();
	return Super::ExecuteTask(Tree, Memory);
}
UMobaBTT_NeutralAttack::UMobaBTT_NeutralAttack()
{
	NodeName = TEXT("NeutralAttack");
	WaitTime = .1f;
}
EBTNodeResult::Type UMobaBTT_NeutralAttack::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaNeutralAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->NeutralAttack();
	return Super::ExecuteTask(Tree, Memory);
}
UMobaBTT_ChaseTarget::UMobaBTT_ChaseTarget()
{
	NodeName = TEXT("ChaseTarget");
	WaitTime = .1f;
}
EBTNodeResult::Type UMobaBTT_ChaseTarget::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaNeutralAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->ChaseTarget();
	return Super::ExecuteTask(Tree, Memory);
}
UMobaBTT_PatrolOrIdle::UMobaBTT_PatrolOrIdle()
{
	NodeName = TEXT("PatrolOrIdle");
	WaitTime = .1f;
}
EBTNodeResult::Type UMobaBTT_PatrolOrIdle::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaNeutralAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->PatrolOrIdle();
	return Super::ExecuteTask(Tree, Memory);
}
