#include "Character/MobaCharacterBase.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"

AMobaCharacterBase::AMobaCharacterBase()
{
}

UAbilitySystemComponent* AMobaCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

UMobaAttributeSet* AMobaCharacterBase::GetAttributeSet() const
{
	return AttributeSet.Get();
}
