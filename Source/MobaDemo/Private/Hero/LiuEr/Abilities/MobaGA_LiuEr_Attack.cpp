#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_Attack.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Economy/MobaRecovery.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

UAnimMontage* UMobaGA_LiuEr_Attack::PrepareAttack(AActor* Source)
{
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	bEnhanced = ASC->HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack);

	if (bEnhanced && HasAuthority(&CurrentActivationInfo))
		Consume(*ASC, State_Buff_LiuErEnhancedAttack);
	return bEnhanced && HeavyMontage ? HeavyMontage.Get() : NextAttack(Source);
}
bool UMobaGA_LiuEr_Attack::BeginSequence(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	Step = 0;
	if (bEnhanced)
	{
		ComboTarget = PickTarget(Hero, GetCastRangeFor(*ASC));
		if (!ComboTarget.IsValid())
		{
			Complete();
			return true;
		}
		bComboCrit = ASC->RollCrit();
		bAwarded = false;
		Phase = EPhase::Combo;
	}
	else
		return false;
	PhaseEffect = Status(Hero, SequenceEffect);
	const bool Charging = Phase == EPhase::Charging;
	Hero->GetWorldTimerManager().SetTimer(SequenceTimer, this, &UMobaGA_LiuEr_Attack::Advance,
	                                      Charging ? .05f : (bEnhanced ? .11f : .15f), true, Charging ? .05f : .01f);
	return true;
}
void UMobaGA_LiuEr_Attack::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	if (!bEnhanced)
		if (auto* Target = PickTarget(Source, GetCastRangeFor(*Hero->GetAbilitySystemComponent())))
			if (ApplyBasicAttackDamage(Target, CalculateSkillDamage()))
			{
				Impact(GameplayCue_LiuEr_Strike, Target->GetActorLocation(), 80);
				Hero->AddEnergy(2);
			}
}
void UMobaGA_LiuEr_Attack::Advance()
{
	auto* Hero = Cast<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
	if (!IsActive())
		return;
	if (!IsValid(Hero) || Hero->IsDead())
	{
		Complete(true);
		return;
	}
	auto* ASC = Hero->GetAbilitySystemComponent();
	++Step;
	if (Phase == EPhase::Combo)
	{
		auto* Target = ComboTarget.Get();
		if (!Target || !CanHit(Hero, Target) || !UMobaVisionSubsystem::CanSee(Hero, Target))
		{
			Complete(true);
			return;
		}
		double Distance = IMobaCombatUnitInterface::EdgeDistance(*Hero, *Target);
		if (Step == 4)
		{
			const FVector Dir = (Target->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
			const FVector Before = Hero->GetActorLocation();
			Hero->GetWorldTimerManager().ClearTimer(SequenceTimer);
			const auto Goal = SafeDash(*Hero, FMath::Clamp<double>(Distance - 5., 0., 210.), Dir);
			Impact(GameplayCue_LiuEr_Finisher, (Before + Target->GetActorLocation()) * .5,
			       FVector::Dist2D(Before, Target->GetActorLocation()) * .5f + 55.f);
			Travel(*Hero, Goal, .14f, 0, [this, Hero, ASC]() {
				auto* Victim = ComboTarget.Get();
				if (Victim && CanHit(Hero, Victim) && UMobaVisionSubsystem::CanSee(Hero, Victim) &&
				    IMobaCombatUnitInterface::EdgeDistance(*Hero, *Victim) <= GetCastRangeFor(*ASC) &&
				    ApplyBasicAttackDamage(Victim, 1.25f * CalculateSkillDamage()))
					Hero->AddEnergy(2);
			});
		}
		else if (Distance <= GetCastRangeFor(*ASC) &&
		         ApplyBasicAttackDamageWithCrit(Target, CalculateSkillDamage() / 3.f, bComboCrit))
		{
			Impact(GameplayCue_LiuEr_Strike, Target->GetActorLocation(), 70);
			if (!bAwarded)
			{
				Hero->AddEnergy(2);
				bAwarded = true;
			}
		}
		return;
	}
}
