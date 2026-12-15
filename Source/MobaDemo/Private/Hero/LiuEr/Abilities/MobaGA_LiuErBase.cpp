#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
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

UMobaGA_LiuErBase::UMobaGA_LiuErBase()
{
	ActivationOwnedTags.RemoveTag(State_Combat_Casting);
}
float UMobaGA_LiuErBase::GetCastRangeFor(const UAbilitySystemComponent& ASC) const
{
	const auto* Hero = Cast<AMobaLiuErCharacter>(ASC.GetAvatarActor());
	return GetCastRange() * (Hero ? Hero->GetEnergyRangeScale() : 1.f);
}
bool UMobaGA_LiuErBase::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	if (!Super::PreviewFor(ASC, Out))
		return false;
	float Scale = GetCastRangeFor(ASC) / FMath::Max(1.f, GetCastRange());
	Out.Radius *= Scale;
	Out.Width *= Scale;
	Out.ForwardOffset *= Scale;
	Out.CastRange *= Scale;
	return true;
}
UAnimMontage* UMobaGA_LiuErBase::PrepareAttack(AActor* Source)
{
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (HasAuthority(&CurrentActivationInfo))
	{

		Consume(*ASC, State_Buff_LiuErEnhancedAttack);

		Status(Source, EnhancedEffect);
	}
	return NextAttack(Source);
}
void UMobaGA_LiuErBase::Slash(AMobaLiuErCharacter& Hero, bool bVault)
{
	float Scale = Hero.GetEnergyRangeScale();
	float Distance = bVault ? 0 : Preview.ForwardOffset * Scale;
	float Radius = Preview.Radius * Scale;
	Impact(bVault ? GameplayCue_LiuEr_Slam : GameplayCue_LiuEr_Cleave, GetAttackCenter(Hero, Distance), Radius);
	const float AD = Hero.GetAttributeSet()->GetAttackDamage();
	const float Damage = bVault ? 170 + 34 * (Rank() - 1) + 1.5f * AD : CalculateSkillDamage() + 25 * (Rank() - 1);
	float Heal = 0;
	bool Hit = false;
	for (auto* Target : FindActorsInAimSphere(Distance, Radius))
	{
		if (!CanHit(&Hero, Target))
			continue;
		auto Type = CastChecked<IMobaCombatUnitInterface>(Target)->GetUnitTypeTag();
		if (!ApplyBasicAttackDamage(Target, Damage))
			continue;
		Hit = true;
		if (Type.MatchesTag(Unit_Structure))
			continue;
		if (!bVault)
			Heal += (60 + 10 * (Rank() - 1) + .35f * AD) * (Type.MatchesTag(Unit_Hero) ? 1.f : .5f);
		if (CanHit(&Hero, Target) && CanApplyCrowdControl(Target))
		{
			Status(Target, StunEffect);
			Status(Target, SunkEffect);
		}
	}
	if (Hit || bVault)
		Hero.AddEnergy(15);
	if (Heal > 0)
		UMobaRecoveryEffect::Restore(Hero.GetAbilitySystemComponent(), UMobaRecoveryEffect::StaticClass(), Heal, 0);
}
void UMobaGA_LiuErBase::Complete(bool Cancelled)
{
	if (IsActive())
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, Cancelled);
}
void UMobaGA_LiuErBase::EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                   FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled)
{
	if (auto* World = GetWorld())
		World->GetTimerManager().ClearTimer(SequenceTimer);
	auto Old = Phase;
	Phase = EPhase::Idle;
	if (auto* ASC = Cast<UMobaAbilitySystemComponent>(Info->AbilitySystemComponent.Get());
	    ASC && HasAuthority(&Activation))
	{
		if (PhaseEffect.IsValid())
			ASC->RemoveActiveGameplayEffect(PhaseEffect);
		PhaseEffect.Invalidate();
		if (Cancelled && Old == EPhase::Charging)
			ASC->RefundCooldownFraction(Cooldown_Skill_W, .2f);
		if (Cancelled && Old == EPhase::Channel)
			ASC->RefundCooldownFraction(Cooldown_Skill_E, .3f);
	}
	Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}
