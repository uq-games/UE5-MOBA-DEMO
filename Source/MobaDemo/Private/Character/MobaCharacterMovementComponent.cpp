#include "Character/MobaCharacterMovementComponent.h"
#include "Character/MobaCharacterBase.h"

FVector UMobaCharacterMovementComponent::ConstrainInputAcceleration(const FVector& InputAcceleration) const
{
	const AMobaCharacterBase* Character = Cast<AMobaCharacterBase>(CharacterOwner);
	// CharacterMovement uses this path for local input and for acceleration received in ServerMove.
	if (Character && Character->IsHardMovementBlocked())
	{
		return FVector::ZeroVector;
	}
	return Super::ConstrainInputAcceleration(InputAcceleration);
}
