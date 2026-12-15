#include "Hero/Hainuo/Abilities/MobaGA_Hainuo_Attack.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/Hainuo/MobaHainuoBolt.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Economy/MobaRecovery.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
using namespace MobaTags;

UAnimMontage* UMobaGA_Hainuo_Attack::PrepareAttack(AActor* Source)
{
	if (Sweep && !Stages.IsEmpty() && GetAbilitySystemComponentFromActorInfo()->HasMatchingGameplayTag(State_Form_Melee))
	{
		auto* Hero = CastChecked<AMobaHainuo>(Source);
		Hero->ComboIndex = (Hero->ComboIndex + 1) % 2;
		return Hero->ComboIndex ? Sweep.Get() : Stages[0].Get();
	}
	return Super::PrepareAttack(Source);
}

float UMobaGA_Hainuo_Attack::GetCastRangeFor(const UAbilitySystemComponent& ASC) const
{
	return ASC.HasMatchingGameplayTag(State_Form_Melee) ? 260.f : GetCastRange();
}
void UMobaGA_Hainuo_Attack::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaHainuo>(Source);
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	bool Melee = ASC->HasMatchingGameplayTag(State_Form_Melee);
	auto* Stats = Hero->GetAttributeSet();
	const float AP = Stats->GetAbilityPower();
	if (Melee)
	{
		Impact(GameplayCue_Hainuo_Sweep, Hero->GetActorLocation(), 260.f);
		for (auto* Enemy : FindActorsInAimSphere(0, 260))
		{
			if (!CanHit(Hero, Enemy))
				continue;
			if (UMobaVisionSubsystem::CanSee(Hero, Enemy) && ApplyBasicAttackDamage(Enemy, Stats->GetAttackDamage()) &&
			    CanHit(Hero, Enemy))
				ApplyTaggedDamage(Enemy, 28 + .45f * AP, false, false, true);
		}
		return;
	}
	const auto Origin = Hero->GetActorLocation();
	if (auto* Target = PickTarget(Hero, GetCastRangeFor(*ASC)))
		if (auto* Bolt = Cast<AMobaHainuoBolt>(AMobaProjectileBase::Launch(
		        *Hero, Shot, Origin, GetAttackDirection(), Target, DamageEffectClass, Stats->GetAttackDamage())))
			Bolt->BonusMagic = 16 + .28f * AP;
}
