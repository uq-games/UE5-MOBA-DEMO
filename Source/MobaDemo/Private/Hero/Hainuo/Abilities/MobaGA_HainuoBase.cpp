#include "Hero/Hainuo/Abilities/MobaGA_HainuoBase.h"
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

bool UMobaGA_HainuoBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                            const FGameplayAbilityActorInfo* Info,
                                            const FGameplayTagContainer* SourceTags,
                                            const FGameplayTagContainer* TargetTags,
                                            FGameplayTagContainer* OptionalRelevantTags) const
{
	auto* Hero = Info ? Cast<AMobaHainuo>(Info->AvatarActor.Get()) : nullptr;
	return Hero && Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, OptionalRelevantTags);
}
UAnimMontage* UMobaGA_HainuoBase::PrepareAttack(AActor* Source)
{
	return Sweep && GetAbilitySystemComponentFromActorInfo()->HasMatchingGameplayTag(State_Form_Melee)
	           ? Sweep.Get()
			   : NextAttack(Source);
}
