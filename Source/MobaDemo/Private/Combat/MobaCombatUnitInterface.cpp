#include "Combat/MobaCombatUnitInterface.h"
#include "Combat/MobaCollision.h"
#include "Vision/MobaVision.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MobaGameplayTags.h"

bool IMobaCombatUnitInterface::CanAttack(const AActor *Source, const AActor *Target)
{
	const auto *Unit = Cast<IMobaCombatUnitInterface>(Target);
	return IsValid(Target) && Unit && Unit->IsTargetableForCombat() && IMobaTeamAgentInterface::AreHostile(Source, Target);
}

bool IMobaCombatUnitInterface::CanAcquire(const AActor* Source, const AActor* Target)
{
	return UMobaVisionSubsystem::CanSee(Source, Target) && CanAttack(Source, Target);
}

float IMobaCombatUnitInterface::EdgeDistance(const AActor &Source, const AActor &Target)
{
	const auto *Unit = Cast<IMobaCombatUnitInterface>(&Target);
	return FMath::Max(0.0, FVector::Dist2D(Source.GetActorLocation(), Target.GetActorLocation()) -
							   (Unit ? Unit->GetCombatRadius() : 0.0f));
}

AActor *IMobaCombatUnitInterface::FindTarget(AActor &Source, float Range, bool bTower)
{
	TArray<FOverlapResult> Hits;
	const auto Objects = MobaCollision::CombatUnitObjects();
	Source.GetWorld()->OverlapMultiByObjectType(Hits, Source.GetActorLocation(), FQuat::Identity, Objects,
												FCollisionShape::MakeSphere(Range),
												FCollisionQueryParams(SCENE_QUERY_STAT(MobaAcquire), false, &Source));
	AActor *Best = nullptr;
	int32 BestPriority = MAX_int32;
	float Nearest = Range;
	for (const FOverlapResult &Hit : Hits)
	{
		AActor *Candidate = Hit.GetActor();
		if (!CanAcquire(&Source, Candidate))
			continue;
		const FGameplayTag Type = CastChecked<IMobaCombatUnitInterface>(Candidate)->GetUnitTypeTag();
		const bool bBuilding = Type.MatchesTag(MobaTags::Unit_Structure);
		if ((bTower && bBuilding) || Type.MatchesTag(MobaTags::Unit_Neutral))
			continue;
		const int32 Priority = Type.MatchesTag(MobaTags::Unit_Hero) ? 2 : (bBuilding ? 1 : 0);
		const float Distance = EdgeDistance(Source, *Candidate);
		if (Distance <= Range && (Priority < BestPriority || (Priority == BestPriority && Distance < Nearest)))
		{
			Best = Candidate;
			Nearest = Distance;
			BestPriority = Priority;
		}
	}
	return Best;
}
