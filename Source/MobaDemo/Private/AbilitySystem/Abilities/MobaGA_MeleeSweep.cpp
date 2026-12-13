#include "AbilitySystem/Abilities/MobaGA_MeleeSweep.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/OverlapResult.h"
#include "Vision/MobaVision.h"

void UMobaGA_MeleeSweep::ResolveHit_Implementation(AActor* Source)
{
	if (!IsActive() || !HasAuthority(&CurrentActivationInfo) || !IsValid(Source))
	{
		return;
	}
	const AActor& SourceCharacter = *Source;
	TArray<FOverlapResult> Overlaps;
	FindPawnOverlaps(SourceCharacter, AttackForwardOffset, AttackRadius, Overlaps);

	double ClosestDistance = AttackRange;
	AActor* ClosestEnemy = nullptr;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if ((RequestedTarget.IsValid() && Candidate != RequestedTarget.Get()) || !CanHit(Source, Candidate) || !UMobaVisionSubsystem::CanSee(Source,Candidate))
		{
			continue;
		}

		const double Distance = IMobaCombatUnitInterface::EdgeDistance(*Source, *Candidate);
		if (Distance <= ClosestDistance)
		{
			ClosestDistance = Distance;
			ClosestEnemy = Candidate;
		}
	}

	if (ClosestEnemy)
	{
		ApplyDamageToTarget(ClosestEnemy, CalculateSkillDamage());
	}
}
