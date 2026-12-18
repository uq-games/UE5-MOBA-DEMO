#include "Hero/Common/MobaGA_Recovery.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "AbilitySystem/Effects/MobaRecoveryEffect.h"
#include "Framework/MobaGameState.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

namespace
{
constexpr int32 PulseCount = 4;
constexpr float HealthFraction = .07f;
constexpr float ManaFraction = .05f;
}

UMobaGA_Recovery::UMobaGA_Recovery()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	StartupInputTag = MobaTags::Ability_Utility_Recovery;
	SetAssetTags(FGameplayTagContainer(StartupInputTag));
	ActivationBlockedTags.Reset();
	ActivationBlockedTags.AddTag(MobaTags::State_Dead);
	ActivationBlockedTags.AddTag(MobaTags::State_Match_Ended);
	ActivationBlockedTags.AddTag(MobaTags::State_Ability_Recovery);
}

void UMobaGA_Recovery::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
                                       FGameplayAbilityActivationInfo Activation, const FGameplayEventData*)
{
	auto* Hero = Cast<AMobaHeroCharacter>(Info->AvatarActor.Get());
	auto* ASC = Info->AbilitySystemComponent.Get();
	const auto* Match = Hero ? Hero->GetWorld()->GetGameState<AMobaGameState>() : nullptr;
	if (!Hero || !Hero->HasAuthority() || Hero->IsDead() || !Hero->GetAttributeSet() || !ASC ||
	    !Match || Match->MatchResult.Phase != EMobaMatchPhase::InProgress || !ActiveEffect ||
	    !CommitAbility(Handle, Info, Activation))
	{
		EndAbility(Handle, Info, Activation, true, true);
		return;
	}
	ActiveState = ASC->ApplyGameplayEffectToSelf(ActiveEffect.GetDefaultObject(), 1.f, ASC->MakeEffectContext());
	if (!ActiveState.IsValid())
	{
		EndAbility(Handle, Info, Activation, true, true);
		return;
	}
	Recipient = Hero;
	Remaining = PulseCount;
	for (const auto& Attribute : {UMobaAttributeSet::GetHealthAttribute(), UMobaAttributeSet::GetMaxHealthAttribute()})
		ASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, &UMobaGA_Recovery::OnVitalsChanged);
	RefreshPreview();
	Hero->GetWorldTimerManager().SetTimer(PulseHandle, this, &UMobaGA_Recovery::RestorePulse, 1.f, true);
}

void UMobaGA_Recovery::OnVitalsChanged(const FOnAttributeChangeData&)
{
	RefreshPreview();
}

void UMobaGA_Recovery::RefreshPreview()
{
	auto* Hero = Recipient.Get();
	const auto* Stats = Hero ? Hero->GetAttributeSet() : nullptr;
	if (Stats)
	{
		// Even at full health the four mana pulses still run. A form change can alter MaxHealth.
		const bool bMissingHealth = Stats->GetHealth() > 0.f && Stats->GetHealth() < Stats->GetMaxHealth();
		Hero->SetPendingHealAmount(bMissingHealth ? Remaining * HealthFraction * Stats->GetMaxHealth() : 0.f);
	}
}

void UMobaGA_Recovery::RestorePulse()
{
	auto* Hero = Recipient.Get();
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Stats = Hero ? Hero->GetAttributeSet() : nullptr;
	if (!Hero || Hero->IsDead() || !Stats || !ASC || ASC->GetAvatarActor() != Hero ||
	    !ASC->GetActiveGameplayEffect(ActiveState) || Remaining <= 0)
	{
		K2_CancelAbility();
		return;
	}
	--Remaining;
	if (!UMobaRecoveryEffect::Restore(ASC, UMobaRecoveryEffect::StaticClass(),
	        Stats->GetMaxHealth() * HealthFraction, Stats->GetMaxMana() * ManaFraction))
	{
		K2_CancelAbility();
		return;
	}
	RefreshPreview();
	if (Remaining == 0)
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UMobaGA_Recovery::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
                                  FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
	if (UWorld* World = GetWorld())
		World->GetTimerManager().ClearTimer(PulseHandle);
	if (auto* ASC = Info ? Info->AbilitySystemComponent.Get() : nullptr)
	{
		for (const auto& Attribute : {UMobaAttributeSet::GetHealthAttribute(), UMobaAttributeSet::GetMaxHealthAttribute()})
			ASC->GetGameplayAttributeValueChangeDelegate(Attribute).RemoveAll(this);
		if (ActiveState.IsValid())
			ASC->RemoveActiveGameplayEffect(ActiveState);
	}
	ActiveState.Invalidate();
	Remaining = 0;
	if (auto* Hero = Recipient.Get())
		Hero->SetPendingHealAmount(0.f);
	Recipient.Reset();
	Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}
