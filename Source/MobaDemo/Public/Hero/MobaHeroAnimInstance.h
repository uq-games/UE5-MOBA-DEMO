#pragma once

#include "Animation/AnimInstance.h"
#include "MobaHeroAnimInstance.generated.h"

UCLASS(Transient, Blueprintable)
class MOBADEMO_API UMobaHeroAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
  public:
	UPROPERTY(BlueprintReadOnly, Transient) bool bMoving = false;
	UPROPERTY(BlueprintReadOnly, Transient) float Speed = 0;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStarting = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStopping = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStunned = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bAirborne = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bDead = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bRangedForm = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bIdlePose = true;
	UPROPERTY(BlueprintReadOnly, Transient) bool bRunPose = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStunEntry = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStunLoop = false;
	UPROPERTY(BlueprintReadOnly, Transient) FRotator ArmMotion = FRotator::ZeroRotator;
	UPROPERTY(BlueprintReadOnly, Transient) FRotator TailMotion = FRotator::ZeroRotator;
	UPROPERTY(BlueprintReadOnly, Transient) FRotator ShoulderMotion = FRotator::ZeroRotator;
	virtual void NativeUninitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
  private:
	float GroundTime = 0;
	float StunTime = 0;
	float Phase = 0;
	float Extension = 0;
	FVector PreviousLocation = FVector::ZeroVector;
	bool bTracked = false;
	bool bWasDashing = false;
	bool bPausedForAction = false;
	void UpdateActionCloth(bool bInAction);
};
