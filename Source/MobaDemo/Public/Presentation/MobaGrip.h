#pragma once
#include "CoreMinimal.h"
#include "MobaGrip.generated.h"

// One right-hand frame shared by the offline pose baker and client socket attachment.
// +Z runs along the shaft towards the crown, +X points out through the knuckles.
USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaGrip
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FVector Center = FVector::ZeroVector;
	UPROPERTY(EditAnywhere) FVector Axis = FVector::UpVector;
	UPROPERTY(EditAnywhere) float Radius = 1.6f;

	FTransform LocalFrame() const
	{
		return FTransform(FRotationMatrix::MakeFromZX(Axis, -FVector::ForwardVector).ToQuat(), Center);
	}
};
