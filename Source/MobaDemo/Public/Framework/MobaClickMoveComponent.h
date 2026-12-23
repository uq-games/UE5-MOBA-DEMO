#pragma once

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "MobaClickMoveComponent.generated.h"

class AMobaCharacterBase;
class AMobaMoveFeedback;
class AMobaPlayerController;
class APawn;

UCLASS()
class MOBADEMO_API UMobaClickMoveComponent : public UActorComponent
{
	GENERATED_BODY()

  public:
	UMobaClickMoveComponent();

	void OnMoveStarted();
	void StartAttackMove();
	bool ManualStrike();
	void MoveFromPeek(FVector Fallback);
	bool YieldToManualInput();
	UPROPERTY(Transient, BlueprintReadOnly) bool bIdleAttackActive = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bAutoAttack = true;
	UFUNCTION(BlueprintPure) FVector ProjectedDestination() const
	{
		return LastProjectedMoveGoal.Get(FVector::ZeroVector);
	}
	void OnMoveTriggered();
	void OnMoveEnded();
	void CancelMoveCommand();
	void ResetCommands();
	void StopAutoMove();
	void UpdateMovement(float DeltaTime);
	void UpdateMoveCursorPreview();
	AActor* GetAimTarget() const;
	UFUNCTION(BlueprintPure, Category = "Movement") bool IsChasing() const
	{
		return ChaseTimer.IsValid();
	}

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TSubclassOf<AMobaMoveFeedback> MoveFeedbackClass;

	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float PathAcceptanceRadius = 60.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.01"))
	float ContinuousMoveRepathInterval = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float ContinuousGoalChangeDistance = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	double SteeringResponse = 10.0;

	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	double MaxSteeringLagDegrees = 32.0;

	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinGroundNormalZ = 0.55f;

	UPROPERTY(EditDefaultsOnly, Category = "Chase", meta = (ClampMin = "0.01"))
	float ChaseUpdateInterval = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "Chase")
	FGameplayTag BasicAttackInputTag;

  private:
	AMobaPlayerController& GetController() const;
	bool ResolveGround(FVector& Out) const;
	void IssueMoveToCursor(bool bForceRepath);
	void UpdatePathToLocation(APawn& ControlledPawn, const FVector& Location, bool bForceRepath);
	void FollowCachedPath(float DeltaTime);
	FVector SmoothMoveDirection(const APawn& ControlledPawn, const FVector& DesiredDirection, float DeltaTime);
	bool CanIssueMoveCommand() const;
	bool IsChaseTargetValid() const;
	void CancelChase();
	void UpdateChase();
	void ConsiderIdleAttack();
	bool TryBasicAttack(bool bManualStrike);
	void ResumeAttackMove(AMobaCharacterBase& Hero);
	FTimerHandle IdleTimer;
	TWeakObjectPtr<APawn> AttackMovePawn;
	FVector AttackMoveGoal = FVector::ZeroVector;
	bool bWaitingForTarget = false;

	UPROPERTY(Transient)
	TObjectPtr<AMobaMoveFeedback> MoveFeedback;

	TArray<FVector> CachedPathPoints;
	TOptional<FVector> LastProjectedMoveGoal;
	FVector MoveDirection = FVector::ZeroVector;
	TWeakObjectPtr<APawn> PathPawn;
	TWeakObjectPtr<APawn> ChasePawn;
	TWeakObjectPtr<AActor> ChaseTarget;
	TWeakObjectPtr<AActor> CombatAimTarget;
	FTimerHandle ChaseTimer;
	int32 CurrentPathIndex = INDEX_NONE;
	float LastRepathTime = -1.0f;
	bool bMoveInputHeld = false;
	bool bSuppressContinuousMove = false;
	bool bLoggedMissingClientNavMesh = false;
};
