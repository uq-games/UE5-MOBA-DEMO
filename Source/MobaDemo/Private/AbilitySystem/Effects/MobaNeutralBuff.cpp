#include "AbilitySystem/Effects/MobaNeutralBuff.h"
#include "MobaGameplayTags.h"

UMobaNeutralBuff::UMobaNeutralBuff()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(45.f));
	GameplayCues.Emplace(MobaTags::GameplayCue_Buff_Neutral, 1.f, 1.f);
}
