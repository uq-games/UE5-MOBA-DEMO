#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MobaPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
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
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	/** 立即中止当前自动寻路移动 */
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopAutoMove();

protected:
	//~ EnhancedInput Assets
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ZoomAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> StopMoveAction;

	//~ Click-to-Move Tuning
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float PathAcceptanceRadius = 60.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float ContinuousMoveRepathInterval = 0.1f;

private:
	void OnMoveStarted();
	void OnMoveTriggered();
	void OnStopMoveStarted();
	void OnZoomTriggered(const FInputActionValue& Value);

	void IssueMoveToCursor(bool bForceRepath);
	void FollowCachedPath();
	bool CanIssueMoveCommand() const;

	TArray<FVector> CachedPathPoints;
	int32 CurrentPathIndex = INDEX_NONE;
	float LastRepathTime = -1.0f;
	bool bLoggedMissingClientNavMesh = false;
};
