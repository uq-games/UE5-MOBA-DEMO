#include "AI/MobaHeroBotNodes.h"
#include "AI/MobaHeroAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

UMobaBTS_HeroBotEvaluate::UMobaBTS_HeroBotEvaluate()
{
	INIT_SERVICE_NODE_NOTIFY_FLAGS();
	NodeName = TEXT("Evaluate lane, defenses, economy and sustain");
	Interval = .18f;
	RandomDeviation = 0.f;
}

void UMobaBTS_HeroBotEvaluate::TickNode(UBehaviorTreeComponent& Tree, uint8* Memory, float Delta)
{
	Super::TickNode(Tree, Memory, Delta);
	if (auto* AI = Cast<AMobaHeroAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->EvaluateHero();
}

UMobaBTT_HeroBotRetreat::UMobaBTT_HeroBotRetreat()
{
	NodeName = TEXT("EmergencyRetreat");
	WaitTime = .12f;
}

EBTNodeResult::Type UMobaBTT_HeroBotRetreat::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaHeroAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->EmergencyRetreat();
	return Super::ExecuteTask(Tree, Memory);
}

UMobaBTT_HeroBotSustain::UMobaBTT_HeroBotSustain()
{
	NodeName = TEXT("UseRecoveryOrHealPack");
	WaitTime = .12f;
}

EBTNodeResult::Type UMobaBTT_HeroBotSustain::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaHeroAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->RecoverOrRecall();
	return Super::ExecuteTask(Tree, Memory);
}

UMobaBTT_HeroBotCombat::UMobaBTT_HeroBotCombat()
{
	NodeName = TEXT("CombatAndPush");
	WaitTime = .12f;
}

EBTNodeResult::Type UMobaBTT_HeroBotCombat::ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory)
{
	if (auto* AI = Cast<AMobaHeroAIController>(Tree.GetAIOwner()); AI && AI->HasAuthority())
		AI->CombatAndPush();
	return Super::ExecuteTask(Tree, Memory);
}
