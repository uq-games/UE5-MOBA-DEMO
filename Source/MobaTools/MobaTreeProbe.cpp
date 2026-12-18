#include "MobaTreeTools.h"
#include "Economy/MobaItemDefinition.h"
#include "Economy/MobaInventoryComponent.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "AIController.h"
#include "Components/SkeletalMeshComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Combat/MobaCollision.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"

bool UMobaTreeTools::SetupShopProbe(APawn* Buyer, int32 Grant)
{
	if (!IsValid(Buyer) || !Buyer->HasAuthority() || Buyer->GetWorld()->WorldType != EWorldType::PIE || Grant < 0)
		return false;
	auto* State = Buyer->GetWorld()->GetGameState<AMobaGameState>();
	auto* Player = Buyer->GetPlayerState<AMobaPlayerState>();
	if (!State || !State->Economy || !Player || !Player->Inventory)
		return false;
	if (State->Economy->GetOuter() != State)
		State->Economy = DuplicateObject<UMobaEconomyConfig>(State->Economy, State);
	State->Economy->PassiveGold = 0;
	Player->Inventory->Award(Grant, 0);
	return true;
}

bool UMobaTreeTools::RunningTree(APawn* Unit, FName Expected)
{
	const auto* AI = Unit ? Cast<AAIController>(Unit->GetController()) : nullptr;
	const auto* BT = AI ? Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()) : nullptr;
	const auto* Tree = BT ? BT->GetCurrentTree() : nullptr;
	return AI && AI->HasAuthority() && BT && BT->IsRunning() && Tree && Tree->GetFName() == Expected &&
	       AI->GetBlackboardComponent() && AI->GetBlackboardComponent()->GetBlackboardAsset() == Tree->BlackboardAsset;
}

bool UMobaTreeTools::LiveBody(ACharacter* Unit, bool bCreep, bool bDead)
{
	if (!Unit)
		return false;
	const auto* Body = Unit->GetCapsuleComponent();
	auto Response = [&](ECollisionChannel Channel) { return Body->GetCollisionResponseToChannel(Channel); };
	if (bDead)
	{
		for (const auto Channel : {ECC_Pawn, ECC_MobaCreep, ECC_Visibility})
			if (Response(Channel) != ECR_Ignore || Unit->GetMesh()->GetCollisionResponseToChannel(Channel) != ECR_Ignore)
				return false;
		return true;
	}
	return Body->IsQueryCollisionEnabled() && Body->GetCollisionObjectType() == (bCreep ? ECC_MobaCreep : ECC_Pawn) &&
	       Response(ECC_WorldStatic) == ECR_Block && Response(ECC_WorldDynamic) == ECR_Block &&
	       Response(ECC_Pawn) == ECR_Overlap && Response(ECC_MobaCreep) == (bCreep ? ECR_Block : ECR_Overlap);
}

bool UMobaTreeTools::BodySweep(ACharacter* Unit, FVector End, bool bExpectBlock)
{
	if (!Unit || !Unit->HasAuthority() || !Unit->GetWorld()->IsGameWorld())
		return false;
	FHitResult Hit;
	Unit->SetActorLocation(End, true, &Hit);
	return bExpectBlock ? Hit.bBlockingHit && !Hit.bStartPenetrating && !Cast<APawn>(Hit.GetActor()) :
	       !Hit.bBlockingHit && Unit->GetActorLocation().Equals(End, 1.);
}
