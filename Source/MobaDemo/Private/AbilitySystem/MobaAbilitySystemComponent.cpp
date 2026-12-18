#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Engine/World.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"
#include "GameplayTagContainer.h"

UMobaAbilitySystemComponent::UMobaAbilitySystemComponent()
{
}

void UMobaAbilitySystemComponent::GrantStartupAbilities(const TArray<TSubclassOf<UGameplayAbility>>& StartupAbilities)
{
	if (!IsOwnerActorAuthoritative())
	{
		return;
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : StartupAbilities)
	{
		if (!IsValid(AbilityClass) || AbilityClass->HasAnyClassFlags(CLASS_Abstract) || FindAbilitySpecFromClass(AbilityClass))
		{
			continue;
		}

		FGameplayAbilitySpec AbilitySpec(AbilityClass, 1);
		const UMobaGameplayAbility* MobaAbility = Cast<UMobaGameplayAbility>(AbilitySpec.Ability);
		if (MobaAbility && MobaAbility->StartupInputTag.IsValid())
		{
			AbilitySpec.GetDynamicSpecSourceTags().AddTag(MobaAbility->StartupInputTag);
		}
		GiveAbility(AbilitySpec);
	}
}

bool UMobaAbilitySystemComponent::TryActivateAbilityByInputTag(const FGameplayTag& InputTag)
{
	FScopedAbilityListLock ActiveScopeLock(*this);
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec && !Spec->IsActive() && TryActivateAbility(Spec->Handle);
}

const UMobaGameplayAbility* UMobaAbilitySystemComponent::GetAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec ? Cast<UMobaGameplayAbility>(Spec->Ability.Get()) : nullptr;
}

bool UMobaAbilitySystemComponent::CanAffordAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec && Spec->Ability && AbilityActorInfo.IsValid()
		&& Spec->Ability->CheckCost(Spec->Handle, AbilityActorInfo.Get());
}

bool UMobaAbilitySystemComponent::CanActivateAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	const UGameplayAbility* Ability = Spec ? Spec->GetPrimaryInstance() : nullptr;
	if (!Ability && Spec)
	{
		Ability = Spec->Ability.Get();
	}
	return Ability && !Spec->IsActive() && AbilityActorInfo.IsValid() && AbilityActorInfo->AvatarActor.IsValid()
		&& Ability->CanActivateAbility(Spec->Handle, AbilityActorInfo.Get());
}

bool UMobaAbilitySystemComponent::GetAbilityCooldown(const FGameplayTag& InputTag, float& OutRemaining, float& OutDuration) const
{
	OutRemaining = 0.0f;
	OutDuration = 0.0f;
	const UMobaGameplayAbility* Ability = GetAbilityByInputTag(InputTag);
	const FGameplayTagContainer* CooldownTags = Ability ? Ability->GetCooldownTags() : nullptr;
	if (!CooldownTags || !HasAnyMatchingGameplayTags(*CooldownTags))
	{
		return false;
	}

	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(*CooldownTags);
	for (const TPair<float, float>& Timing : GetActiveEffectsTimeRemainingAndDuration(Query))
	{
		if (Timing.Key > OutRemaining)
		{
			OutRemaining = Timing.Key;
			OutDuration = Timing.Value;
		}
	}
	return true;
}

const FGameplayAbilitySpec* UMobaAbilitySystemComponent::FindAbilityByInputTag(const FGameplayTag& InputTag) const
{
	if (!InputTag.IsValid())
	{
		return nullptr;
	}
	return GetActivatableAbilities().FindByPredicate([&InputTag](const FGameplayAbilitySpec& Spec)
	{
		return Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag)
			|| (Spec.Ability && Spec.Ability->GetAssetTags().HasTagExact(InputTag));
	});
}

UMobaGameplayAbility *UMobaAbilitySystemComponent::ActiveInput(FGameplayTag Tag) const
{
	const auto *Spec = FindAbilityByInputTag(Tag);
	return Spec && Spec->IsActive() ? Cast<UMobaGameplayAbility>(Spec->GetPrimaryInstance()) : nullptr;
}
bool UMobaAbilitySystemComponent::RollCrit() const
{
	if (!IsOwnerActorAuthoritative())
		return false;
#if !UE_BUILD_SHIPPING
	if (CritOverride != ECritOverride::None)
		return CritOverride == ECritOverride::ForceCrit;
#endif
	const float Chance = GetNumericAttribute(UMobaAttributeSet::GetCritChanceAttribute());
	return Chance >= 1.f || FMath::FRand() < Chance;
}
void UMobaAbilitySystemComponent::ModifyCooldownByTag(FGameplayTag Tag, float Seconds)
{
	if (!IsOwnerActorAuthoritative() || !Tag.IsValid() || !FMath::IsFinite(Seconds) || FMath::IsNearlyZero(Seconds) ||
	    !GetWorld())
		return;
	const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
	for (auto Handle : GetActiveEffects(Query))
	{
		const auto *Effect = GetActiveGameplayEffect(Handle);
		if (!Effect || Effect->GetDuration() <= 0)
			continue;
		if (Effect->GetTimeRemaining(GetWorld()->GetTimeSeconds()) + Seconds <= KINDA_SMALL_NUMBER)
			RemoveActiveGameplayEffect(Handle);
		else
			// GAS updates both clocks, checks expiry, notifies listeners and dirties the fast array.
			ModifyActiveEffectStartTime(Handle, Seconds);
	}
	ForceReplication();
}
void UMobaAbilitySystemComponent::RefundCooldownFraction(FGameplayTag Tag, float Fraction)
{
	if (!IsOwnerActorAuthoritative() || !Tag.IsValid())
		return;
	for (auto Handle : GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		if (const auto *Effect = GetActiveGameplayEffect(Handle); Effect && Effect->GetDuration() > 0)
		{
			ModifyCooldownByTag(Tag, -Effect->GetDuration() * FMath::Clamp(Fraction, 0.f, 1.f));
			break;
		}
}

UMobaGameplayAbility* UMobaAbilitySystemComponent::ActiveCombatInput() const
{
	using namespace MobaTags;
	for (const auto& Tag : {Ability_Attack_Basic.GetTag(), Ability_Skill_Q.GetTag(),
	                        Ability_Skill_W.GetTag(), Ability_Skill_E.GetTag()})
		if (auto* Active = ActiveInput(Tag))
			return Active;
	return nullptr;
}

bool UMobaAbilitySystemComponent::CombatBusy() const
{
	return HasMatchingGameplayTag(MobaTags::State_Combat_Casting) || ActiveCombatInput();
}

void UMobaAbilitySystemComponent::ReserveFollowUp()
{
	FollowUpAvatar = GetAvatarActor();
	FollowUpUntil = GetWorld()->GetTimeSeconds() + .45;
}

bool UMobaAbilitySystemComponent::WaitingForFollowUp() const
{
	return FollowUpAvatar.Get() == GetAvatarActor() && GetWorld()->GetTimeSeconds() < FollowUpUntil;
}
