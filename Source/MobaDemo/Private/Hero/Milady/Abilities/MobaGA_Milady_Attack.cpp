#include "Hero/Milady/Abilities/MobaGA_Milady_Attack.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Hero/Milady/MobaSignalDevice.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

void UMobaGA_Milady_Attack::ResolveHit_Implementation(AActor* Source)
{
	if (!Source || !Source->HasAuthority() || !IsActive())
		return;
	const APawn* Pawn = Cast<APawn>(Source);
	AActor* Target = RequestedTarget.Get();
	if (!Target && Pawn && Pawn->IsPlayerControlled())
	{
		const FVector Forward = Source->GetActorForwardVector().GetSafeNormal2D();
		float BestAlignment = 0.85f;
		for (AActor* Candidate : FindActorsInAimSphere(0.f, AttackRange))
		{
			if (!CanHit(Source, Candidate) || !UMobaVisionSubsystem::CanSee(Source, Candidate) ||
			    IMobaCombatUnitInterface::EdgeDistance(*Source, *Candidate) > AttackRange)
				continue;
			const float Alignment = FVector::DotProduct(
			    Forward, (Candidate->GetActorLocation() - Source->GetActorLocation()).GetSafeNormal2D());
			if (Alignment > BestAlignment)
			{
				Target = Candidate;
				BestAlignment = Alignment;
			}
		}
	}
	if (!CanHit(Source, Target) || !UMobaVisionSubsystem::CanSee(Source, Target) ||
	    IMobaCombatUnitInterface::EdgeDistance(*Source, *Target) > AttackRange)
		return;
	const FVector Start = Source->GetActorTransform().TransformPosition(MuzzleOffset);
	AMobaProjectileBase::Launch(*Source, ProjectileClass, Start, (Target->GetActorLocation() - Start).GetSafeNormal(),
	                            Target, DamageEffectClass, CalculateSkillDamage());
}
