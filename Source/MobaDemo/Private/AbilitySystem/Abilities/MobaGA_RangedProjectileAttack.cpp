#include "AbilitySystem/Abilities/MobaGA_RangedProjectileAttack.h"
#include "Vision/MobaVision.h"
#include "Character/MobaCharacterBase.h"
#include "Combat/MobaProjectileBase.h"

void UMobaGA_RangedProjectileAttack::ResolveHit_Implementation(AActor *Source)
{
	if (!Source || !Source->HasAuthority() || !IsActive())
		return;
	const APawn *Pawn = Cast<APawn>(Source);
	AActor *Target = RequestedTarget.Get();
	if (!Target && Pawn && Pawn->IsPlayerControlled())
	{
		const FVector Forward = Source->GetActorForwardVector().GetSafeNormal2D();
		float BestAlignment = 0.85f;
		for (AActor *Candidate : FindActorsInAimSphere(0.f, AttackRange))
		{
			if (!CanHit(Source, Candidate) || !UMobaVisionSubsystem::CanSee(Source,Candidate) || IMobaCombatUnitInterface::EdgeDistance(*Source, *Candidate) > AttackRange)
				continue;
			const float Alignment =
				FVector::DotProduct(Forward, (Candidate->GetActorLocation() - Source->GetActorLocation()).GetSafeNormal2D());
			if (Alignment > BestAlignment)
			{
				Target = Candidate;
				BestAlignment = Alignment;
			}
		}
	}
	if (!CanHit(Source, Target) || !UMobaVisionSubsystem::CanSee(Source,Target) || IMobaCombatUnitInterface::EdgeDistance(*Source, *Target) > AttackRange)
		return;
	const FVector Start = Source->GetActorTransform().TransformPosition(MuzzleOffset);
	AMobaProjectileBase::Launch(*Source, ProjectileClass, Start, (Target->GetActorLocation() - Start).GetSafeNormal(),
								Target, DamageEffectClass, CalculateSkillDamage());
}
