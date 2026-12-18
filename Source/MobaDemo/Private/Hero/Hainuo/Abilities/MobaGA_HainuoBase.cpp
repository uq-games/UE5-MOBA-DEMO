#include "Hero/Hainuo/Abilities/MobaGA_HainuoBase.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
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
