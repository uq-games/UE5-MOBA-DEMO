#include "Hero/Milady/Abilities/MobaGA_MiladyBase.h"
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

bool UMobaGA_MiladyBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                            const FGameplayAbilityActorInfo* Info,
                                            const FGameplayTagContainer* SourceTags,
                                            const FGameplayTagContainer* TargetTags,
                                            FGameplayTagContainer* OptionalRelevantTags) const
{
	auto* Hero = Info ? Cast<AMobaMilady>(Info->AvatarActor.Get()) : nullptr;
	return Hero && Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, OptionalRelevantTags);
}
