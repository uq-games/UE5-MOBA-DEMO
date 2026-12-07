#include "AbilitySystem/MobaRespawnRestoreEffect.h"
#include "AbilitySystem/MobaAttributeSet.h"

UMobaRespawnRestoreEffect::UMobaRespawnRestoreEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	const TPair<FGameplayAttribute, FGameplayAttribute> AttributesToRestore[] = {
		{ UMobaAttributeSet::GetHealthAttribute(), UMobaAttributeSet::GetMaxHealthAttribute() },
		{ UMobaAttributeSet::GetManaAttribute(), UMobaAttributeSet::GetMaxManaAttribute() }
	};
	for (const auto& Attributes : AttributesToRestore)
	{
		FAttributeBasedFloat Magnitude;
		Magnitude.BackingAttribute = FGameplayEffectAttributeCaptureDefinition(
			Attributes.Value, EGameplayEffectAttributeCaptureSource::Target, false);
		FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attributes.Key;
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
	}
}
