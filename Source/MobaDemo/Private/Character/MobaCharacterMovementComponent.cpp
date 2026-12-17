#include "Character/MobaCharacterMovementComponent.h"
#include "AI/MobaMinionAIController.h"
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

void UMobaCharacterMovementComponent::CalcAvoidanceVelocity(float DeltaTime)
{
	Super::CalcAvoidanceVelocity(DeltaTime);
	// RVO can lock a reversing velocity for several frames in a narrow formation.
	// Keep lateral clearance while marching, but allow a full turn when pursuing a unit.
	if (CharacterOwner && CharacterOwner->HasAuthority() && IsMovingOnGround())
		if (const auto* Lane = Cast<AMobaMinionAIController>(CharacterOwner->GetController()))
			if (Velocity.X * Lane->PushDirection() < 0.)
				Velocity.X = 0.;
}
