#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "MobaPlayerController.generated.h"

class AMobaCameraRig;
class AMobaMoveFeedback;
class AMobaCharacterBase;
class UMobaHUDWidget;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
struct FGameplayTag;
struct FInputActionValue;

/**
 * MOBA 俯视角玩家控制器：负责本地 EnhancedInput 绑定、镜头缩放与客户端预测式右键寻路
 */
UCLASS()
class MOBADEMO_API AMobaPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMobaPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void UpdateCameraManager(float DeltaSeconds) override;

	/** 立即中止当前自动寻路移动 */
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopAutoMove();
	FVector GetCombatAimDirection(const APawn& Hero) const;

protected:
	virtual void OnRep_PlayerState() override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UMobaHUDWidget> BattleHUDClass;

	//~ EnhancedInput Assets
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ZoomAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> StopMoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat")
	TObjectPtr<UInputAction> BasicAttackAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat")
	TObjectPtr<UInputAction> SkillQAction;

	//~ Click-to-Move Tuning
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float PathAcceptanceRadius = 60.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float ContinuousMoveRepathInterval = 0.1f;

private:
	void OnMoveStarted();
	void OnMoveTriggered();
	void OnMoveEnded();
	void OnStopMoveStarted();
	void OnZoomTriggered(const FInputActionValue& Value);
	void OnBasicAttackStarted();
	void OnSkillQStarted();
	void OnSkillQCompleted();
	void OnSkillQCanceled();
	bool TryActivateHeroAbilityByTag(const FGameplayTag& InputTag);
	void ToggleCameraLock();
	void RecenterCamera();
	const APawn* GetLivingCameraTarget() const;
	void BindCameraInput(UEnhancedInputComponent& EnhancedInput);

	void IssueMoveToCursor(bool bForceRepath);
	void UpdatePathToLocation(APawn& ControlledPawn, const FVector& Location, bool bForceRepath);
	bool TraceCombatCursor(const APawn& Hero, FHitResult& Hit) const;
	bool IsChaseTargetValid() const;
	void UpdateChase();
	void CancelChase();
	void UpdateSkillQPreview();
	void UpdateMoveCursorPreview();
	void FollowCachedPath(float DeltaTime);
	FVector SmoothMoveDirection(const APawn& ControlledPawn, const FVector& DesiredDirection, float DeltaTime);
	bool CanIssueMoveCommand() const;

	UPROPERTY(Transient)
	TObjectPtr<AMobaCameraRig> CameraRig;
	UPROPERTY(Transient)
	TObjectPtr<AMobaMoveFeedback> MoveFeedback;
	UPROPERTY(Transient)
	TObjectPtr<UMobaHUDWidget> BattleHUD;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> CameraMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleCameraAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RecenterCameraAction;

	bool bLockCameraToHero = true;

	TArray<FVector> CachedPathPoints;
	TOptional<FVector> LastProjectedMoveGoal;
	FVector MoveDirection = FVector::ZeroVector;
	TWeakObjectPtr<APawn> PathPawn;
	TWeakObjectPtr<APawn> ChasePawn;
	TWeakObjectPtr<AMobaCharacterBase> ChaseTarget;
	TWeakObjectPtr<AMobaCharacterBase> CombatAimTarget;
	FTimerHandle ChaseTimer;
	int32 CurrentPathIndex = INDEX_NONE;
	float LastRepathTime = -1.0f;
	bool bMoveInputHeld = false;
	bool bSuppressContinuousMove = false;
	bool bLoggedMissingClientNavMesh = false;
	bool bSkillQPressed = false;
};
