#include "AbilitySystem/Abilities/MobaGA_BasicAttack.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/OverlapResult.h"
#include "MobaGameplayTags.h"

UMobaGA_BasicAttack::UMobaGA_BasicAttack()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	StartupInputTag = MobaTags::Ability_Attack_Basic;
	HitEventTag = MobaTags::Event_Combat_BasicAttackHit;
	ActivationOwnedTags.AddTag(MobaTags::State_Combat_Casting);
	ActivationBlockedTags.AddTag(MobaTags::State_Combat_Casting);
	BaseDamage = 0.0f;
	AttackDamageScale = 1.0f;

	FGameplayTagContainer AssetTagContainer;
	AssetTagContainer.AddTag(MobaTags::Ability_Attack_Basic);
	AssetTagContainer.AddTag(MobaTags::Ability_Combat_Interruptible);
	SetAssetTags(AssetTagContainer);
}

void UMobaGA_BasicAttack::ResolveHit(AMobaCharacterBase& SourceCharacter)
{
	TArray<FOverlapResult> Overlaps;
	FindPawnOverlaps(SourceCharacter, AttackForwardOffset, AttackRadius, Overlaps);

	const FVector SourceLocation = SourceCharacter.GetActorLocation();
	double ClosestDistanceSquared = FMath::Square(AttackRange);
	AMobaCharacterBase* ClosestEnemy = nullptr;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AMobaCharacterBase* Candidate = Cast<AMobaCharacterBase>(Overlap.GetActor());
		if (!SourceCharacter.IsHostileTo(Candidate) || Candidate->IsDead())
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquared2D(SourceLocation, Candidate->GetActorLocation());
		if (DistanceSquared <= ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ClosestEnemy = Candidate;
		}
	}

	if (ClosestEnemy)
	{
		ApplyDamageToTarget(ClosestEnemy, CalculateSkillDamage());
	}
}
