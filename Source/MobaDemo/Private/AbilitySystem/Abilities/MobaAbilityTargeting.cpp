#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "CollisionQueryParams.h"
#include "Combat/MobaCollision.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Combat/MobaProjectileBase.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "MobaGameplayTags.h"
#include "Vision/MobaVision.h"

FVector UMobaTargetedMontageAbility::GetAttackCenter(const AActor& SourceCharacter, float ForwardOffset) const
{
	return SourceCharacter.GetActorLocation() + AimDirection * ForwardOffset;
}

void UMobaTargetedMontageAbility::FindPawnOverlaps(const AActor& SourceCharacter, float ForwardOffset, float Radius,
                                                   TArray<FOverlapResult>& OutOverlaps) const
{
	const FVector Center = GetAttackCenter(SourceCharacter, ForwardOffset);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MobaCombatOverlap), false, &SourceCharacter);
	if (const UWorld* World = SourceCharacter.GetWorld(); World && Radius > 0.0f)
	{
		const auto Objects = MobaCollision::CombatUnitObjects();
		World->OverlapMultiByObjectType(OutOverlaps, Center, FQuat::Identity, Objects,
		                                FCollisionShape::MakeSphere(Radius), QueryParams);
	}
}

TArray<AActor*> UMobaTargetedMontageAbility::FindActorsInAimSphere(float ForwardOffset, float Radius) const
{
	TArray<AActor*> Actors;
	const AActor* Source = GetAvatarActorFromActorInfo();
	if (!IsActive() || !HasAuthority(&CurrentActivationInfo) || !IsValid(Source) || !FMath::IsFinite(ForwardOffset) ||
	    !FMath::IsFinite(Radius))
	{
		return Actors;
	}

	TArray<FOverlapResult> Overlaps;
	FindPawnOverlaps(*Source, ForwardOffset, Radius, Overlaps);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (AActor* Actor = Overlap.GetActor(); IsValid(Actor))
		{
			Actors.AddUnique(Actor);
		}
	}
	return Actors;
}

bool UMobaTargetedMontageAbility::CanHit(const AActor* Source, const AActor* Candidate) const
{
	return IMobaCombatUnitInterface::CanAttack(Source, Candidate) &&
	       (bCanHitStructures ||
	        !CastChecked<IMobaCombatUnitInterface>(Candidate)->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure));
}

bool UMobaTargetedMontageAbility::CanSelect(const AActor* Source, const AActor* Candidate) const
{
	return UMobaVisionSubsystem::CanSee(Source, Candidate) && CanHit(Source, Candidate);
}

void UMobaTargetedMontageAbility::LaunchBasicProjectile(AActor* Source, TSubclassOf<AMobaProjectileBase> Class,
                                                        float Range, const FVector& Offset) const
{
	if (!IsValid(Source) || !Source->HasAuthority() || !IsActive())
		return;
	const auto InRange = [&](const AActor* Candidate)
	{
		return CanSelect(Source, Candidate) && IMobaCombatUnitInterface::EdgeDistance(*Source, *Candidate) <= Range;
	};
	AActor* Target = RequestedTarget.Get();
	if (const APawn* Pawn = Cast<APawn>(Source); !Target && Pawn && Pawn->IsPlayerControlled())
	{
		const FVector Forward = Source->GetActorForwardVector().GetSafeNormal2D();
		float BestAlignment = .85f;
		for (AActor* Candidate : FindActorsInAimSphere(0.f, Range))
		{
			if (!InRange(Candidate))
				continue;
			const FVector Toward = (Candidate->GetActorLocation() - Source->GetActorLocation()).GetSafeNormal2D();
			const float Alignment = FVector::DotProduct(Forward, Toward);
			if (Alignment > BestAlignment)
			{
				Target = Candidate;
				BestAlignment = Alignment;
			}
		}
	}
	if (!InRange(Target))
		return;
	const FVector Start = Source->GetActorTransform().TransformPosition(Offset);
	AMobaProjectileBase::Launch(*Source, Class, Start, (Target->GetActorLocation() - Start).GetSafeNormal(), Target,
	                            DamageEffectClass, CalculateSkillDamage());
}
