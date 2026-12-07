#include "Character/MobaCharacterMovementComponent.h"
#include "AbilitySystemComponent.h"
#include "Character/MobaCharacterBase.h"
#include "MobaGameplayTags.h"

FVector UMobaCharacterMovementComponent::ConstrainInputAcceleration(const FVector& InputAcceleration) const
{
	const AMobaCharacterBase* Character = Cast<AMobaCharacterBase>(CharacterOwner);
	const UAbilitySystemComponent* ASC = Character ? Character->GetAbilitySystemComponent() : nullptr;
	// CharacterMovement uses this path for local input and for acceleration received in ServerMove.
	if (ASC && (ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun)
		|| ASC->HasMatchingGameplayTag(MobaTags::State_Dead)))
	{
		return FVector::ZeroVector;
	}
	return Super::ConstrainInputAcceleration(InputAcceleration);
}
