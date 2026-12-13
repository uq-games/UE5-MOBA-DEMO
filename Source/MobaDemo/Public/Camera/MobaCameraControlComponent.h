#pragma once

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "MobaCameraControlComponent.generated.h"

class AMobaCameraRig;
class UEnhancedInputComponent;
class UInputAction;
struct FInputActionValue;

UCLASS()
class MOBADEMO_API UMobaCameraControlComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void FocusGround(FVector Point);
	void BindInput(UEnhancedInputComponent& Input, const UInputAction* ZoomAction);
	void UpdateView(const APawn* LivingTarget, float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	TSubclassOf<AMobaCameraRig> CameraRigClass;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ToggleCameraLockAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> RecenterCameraAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CameraPanAction;

private:
	const APawn* GetLivingTarget() const;
	void ToggleCameraLock();
	void RecenterCamera();
	void OnZoom(const FInputActionValue& Value);
	void OnPan(const FInputActionValue& Value);
	void ClearPan();

	UPROPERTY(Transient)
	TObjectPtr<AMobaCameraRig> CameraRig;

	FVector2D PanInputDirection = FVector2D::ZeroVector;
	FGameplayTag AppliedTeam;
	bool bLockCameraToHero = true;
};
