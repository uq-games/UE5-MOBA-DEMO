#include "AbilitySystem/Effects/MobaRecoveryEffect.h"

#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "MobaGameplayTags.h"

UMobaRecoveryEffect::UMobaRecoveryEffect()
{
	auto Add = [this](FGameplayAttribute Attribute, FGameplayTag Tag)
	{
		auto& Mod = Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = Attribute;
		Mod.ModifierOp = EGameplayModOp::Additive;
		FSetByCallerFloat Data;
		Data.DataTag = Tag;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Data);
	};
	Add(UMobaAttributeSet::GetHealthAttribute(), MobaTags::Data_Heal);
	Add(UMobaAttributeSet::GetManaAttribute(), MobaTags::Data_Mana);
}

bool UMobaRecoveryEffect::Restore(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> Effect, float Health,
                                  float Mana)
{
	if (!ASC || !ASC->IsOwnerActorAuthoritative() || !Effect || ASC->HasMatchingGameplayTag(MobaTags::State_Dead))
		return false;
	auto Spec = ASC->MakeOutgoingSpec(Effect, 1, ASC->MakeEffectContext());
	if (!Spec.IsValid())
		return false;
	Spec.Data->SetSetByCallerMagnitude(MobaTags::Data_Heal, FMath::Max(0.f, Health));
	Spec.Data->SetSetByCallerMagnitude(MobaTags::Data_Mana, FMath::Max(0.f, Mana));
	return ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data).WasSuccessfullyApplied();
}
