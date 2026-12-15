#include "Hero/Milady/MobaSignalDevice.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaSummonManagerComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimMontage.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "NavigationSystem.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;
void AMobaSignalDevice::OnServerHit(AActor& Target, float Damage)
{
	auto* Hero = Cast<AMobaMilady>(GetOwner());
	if (!HasAuthority() || !Hero || !Hero->GetAbilitySystemComponent() ||
	    Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(State_Match_Ended))
		return;
	Hero->Mark(&Target, FMath::RoundToInt(Damage), Frenzy);
	const auto* Unit = Cast<IMobaCombatUnitInterface>(&Target);
	const bool Tower = Unit && Unit->GetUnitTypeTag() == Unit_Structure_Tower;
	if (!Tower && !UMobaGameplayAbility::CanApplyCrowdControl(&Target))
		return;
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Target);
	for (const auto& Control : {StunEffect, Slow})
		if (Control && (!Tower || Control == StunEffect))
			To->ApplyGameplayEffectToSelf(Control.GetDefaultObject(), 1,
			                              Hero->GetAbilitySystemComponent()->MakeEffectContext());
}
