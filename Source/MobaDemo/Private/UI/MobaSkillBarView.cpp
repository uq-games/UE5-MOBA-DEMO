#include "UI/MobaSkillBarView.h"

#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilityQuery.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "GameFramework/GameStateBase.h"
#include "MobaGameplayTags.h"

MobaSkillBarView::FSlots MobaSkillBarView::Read(const UMobaAbilitySystemComponent* ASC, const AGameStateBase* Match,
                                                bool bRespawning, TConstArrayView<FGameplayTag> Inputs)
{
	// All slots in one refresh use the same server-time estimate, even if a BP observer changes the UI.
	const auto* Avatar = ASC ? ASC->GetAvatarActor() : nullptr;
	const auto* Charges = Avatar ? Avatar->FindComponentByClass<UMobaAbilityCharges>() : nullptr;
	const double ServerTime = Match ? Match->GetServerWorldTimeSeconds() : 0.;
	const bool bControlled = ASC && (ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun) ||
	                                 ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Airborne));
	FSlots Result;
	for (const FGameplayTag& Input : Inputs)
	{
		auto& Slot = Result.AddDefaulted_GetRef();
		Slot.InputTag = Input;
		Slot.bControlled = bControlled;
		if (!ASC)
			continue;
		const FMobaAbilityQuery Query(*ASC, Input);
		if (const auto* Ability = Query.Definition())
		{
			Slot.bGranted = true;
			Slot.bRecast = Ability->IsRecastAvailable(*ASC);
			Slot.bCanAffordCost = Query.CanAfford();
			Slot.bBlockedByOwnerState = !Ability->DoesAbilitySatisfyTagRequirements(*ASC);
			Slot.bIsOnCooldown = Query.Cooldown(Slot.CooldownRemaining, Slot.CooldownDuration);
			// Clamp only this view. Server GE duration and activation rules remain authoritative.
			if (Slot.CooldownDuration > 0.f)
				Slot.CooldownRemaining = FMath::Clamp(Slot.CooldownRemaining, 0.f, Slot.CooldownDuration);
			Slot.bIsReady = !bRespawning && Query.CanActivate();
		}
		if (Charges && Match && Charges->Input == Input)
		{
			Slot.CurrentCharges = Charges->State.Current;
			Slot.MaxCharges = Charges->Capacity;
			Slot.RechargePeriod = Charges->Period;
			Slot.RechargeRemaining = FMath::Clamp(Charges->State.NextCharge - ServerTime, 0., double(Charges->Period));
		}
	}
	return Result;
}
