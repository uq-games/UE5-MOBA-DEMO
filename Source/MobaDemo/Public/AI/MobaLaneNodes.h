#pragma once
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/Decorators/BTDecorator_Blackboard.h"
#include "BehaviorTree/Tasks/BTTask_Wait.h"
#include "MobaLaneNodes.generated.h"

namespace MobaBB
{
inline const FName Target(TEXT("CombatTarget"));
inline const FName Goal(TEXT("LaneGoalActor"));
inline const FName Destination(TEXT("MoveDestination"));
inline const FName Blocked(TEXT("bBlocked"));
inline const FName InRange(TEXT("bInAttackRange"));
}

UCLASS()
class MOBADEMO_API UMobaBTS_MinionEvaluate : public UBTService
{
	GENERATED_BODY()
public:
	UMobaBTS_MinionEvaluate();
	virtual void TickNode(UBehaviorTreeComponent& Tree, uint8* Memory, float Delta) override;
};

UCLASS()
class MOBADEMO_API UMobaBTD_BlackboardBool : public UBTDecorator_Blackboard
{
	GENERATED_BODY()
public:
	void Observe(FName Key);
};

UCLASS()
class MOBADEMO_API UMobaBTD_HasGoal : public UBTDecorator
{
	GENERATED_BODY()
public:
	UMobaBTD_HasGoal();
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& Tree, uint8* Memory) const override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_Blocked : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_Blocked();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_MinionAttack : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_MinionAttack();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_MinionAdvance : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_MinionAdvance();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};
