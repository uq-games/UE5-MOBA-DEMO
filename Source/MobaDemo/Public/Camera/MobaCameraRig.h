#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MobaCameraRig.generated.h"

class APawn;
class UCameraComponent;
class USpringArmComponent;

UCLASS(Blueprintable)
class MOBADEMO_API AMobaCameraRig : public AActor
{
	GENERATED_BODY()

  public:
	AMobaCameraRig();

	virtual void BeginPlay() override;
	UPROPERTY(Transient, BlueprintReadOnly)
	FVector ImpactOffset = FVector::ZeroVector;
	UPROPERTY(Transient, BlueprintReadOnly) float ImpactFOV = 0;
	void ImpactKick(bool bHeavy = true);
	float KickSize = 0, KickDuration = .14f;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	double KickStart = -1;
	void ApplyTeamView(bool bRedTeam);
	void FollowPawn(const APawn* Target, float DeltaSeconds, bool bSnap = false);
	void Pan(FVector2D ScreenDirection, float DeltaSeconds);
	void AdjustZoom(float AxisValue);

  protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Team View")
	float BlueViewYaw = -45.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Team View")
	float OppositeTeamYawOffset = 180.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> TopDownCamera;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float FollowResponse = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float FollowCutDistance = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float PanSpeed = 1800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float MinZoomLength = 800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float MaxZoomLength = 2100.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float ZoomStep = 120.0f;

  private:
	float ZoomGoal = 0;
	bool bZooming = false;
	TWeakObjectPtr<const APawn> FollowedPawn;
};
