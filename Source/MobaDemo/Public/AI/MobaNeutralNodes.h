#pragma once
#include "AI/MobaLaneNodes.h"
#include "MobaNeutralNodes.generated.h"

namespace MobaBB
{
inline const FName Home(TEXT("SpawnHome"));
inline const FName Patrol(TEXT("PatrolPoint"));
inline const FName Returning(TEXT("bReturningHome"));
inline const FName Patience(TEXT("Patience"));
}

UCLASS()
class MOBADEMO_API UMobaBTS_NeutralEvaluate : public UBTService
{
	GENERATED_BODY()
public:
	UMobaBTS_NeutralEvaluate();
	virtual void TickNode(UBehaviorTreeComponent& Tree, uint8* Memory, float Delta) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_NeutralReturnHome : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_NeutralReturnHome();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_NeutralAttack : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_NeutralAttack();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_ChaseTarget : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_ChaseTarget();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_PatrolOrIdle : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_PatrolOrIdle();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};
