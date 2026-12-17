#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "MobaCharacterMovementComponent.generated.h"

UCLASS()
class MOBADEMO_API UMobaCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

protected:
	virtual void CalcAvoidanceVelocity(float DeltaTime) override;
	virtual FVector ConstrainInputAcceleration(const FVector& InputAcceleration) const override;
};
