#pragma once

#include "AI/MobaLaneNodes.h"
#include "MobaHeroBotNodes.generated.h"

namespace MobaBB
{
inline const FName Pack(TEXT("HealPackActor"));
inline const FName Mode(TEXT("ActionMode"));
inline const FName Recovery(TEXT("bShouldRecover"));
inline const FName Recall(TEXT("bShouldRecall"));
inline const FName Health(TEXT("HealthRatio"));
inline const FName Emergency(TEXT("bEmergencyRetreat"));
inline const FName Sustain(TEXT("bNeedsSustain"));
}

enum class EMobaBotAction : int32 { Idle, Retreat, HealPack, Recall, Combat, Push, Recover, Rewind };

UCLASS()
class MOBADEMO_API UMobaBTS_HeroBotEvaluate : public UBTService
{
	GENERATED_BODY()
public:
	UMobaBTS_HeroBotEvaluate();
	virtual void TickNode(UBehaviorTreeComponent& Tree, uint8* Memory, float Delta) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_HeroBotRetreat : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_HeroBotRetreat();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_HeroBotSustain : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_HeroBotSustain();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};

UCLASS()
class MOBADEMO_API UMobaBTT_HeroBotCombat : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	UMobaBTT_HeroBotCombat();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};
