#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MobaCameraRig.generated.h"

class APawn;
class UCameraComponent;
class USpringArmComponent;

UCLASS()
class MOBADEMO_API AMobaCameraRig : public AActor
{
	GENERATED_BODY()

public:
	AMobaCameraRig();

	void FollowPawn(const APawn* Target, float DeltaSeconds, bool bSnap = false);
	void Pan(FVector2D ScreenDirection, float DeltaSeconds);
	void AdjustZoom(float AxisValue);

private:
	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> TopDownCamera;

	TWeakObjectPtr<const APawn> FollowedPawn;
};
