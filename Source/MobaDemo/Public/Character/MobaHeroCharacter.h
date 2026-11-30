#pragma once

#include "CoreMinimal.h"
#include "Character/MobaCharacterBase.h"
#include "MobaHeroCharacter.generated.h"

class AController;
class UCameraComponent;
class UGameplayEffect;
class USpringArmComponent;
struct FOnAttributeChangeData;

/**
 * 玩家英雄角色（OwnerActor 为 AMobaPlayerState，AvatarActor 为自身）
 */
UCLASS()
class MOBADEMO_API AMobaHeroCharacter : public AMobaCharacterBase
{
	GENERATED_BODY()

public:
	AMobaHeroCharacter();

	//~ Begin APawn / ACharacter Interface
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End APawn / ACharacter Interface

	/** 供主控客户端滚轮输入调用，调整俯视角镜头距离 */
	void AdjustCameraZoom(float AxisValue);

protected:
	/** 服务端应用初始属性 GameplayEffect */
	void InitializeDefaultAttributes();

	/** 双端绑定 GAS 属性变化回调到移动组件等表现层 */
	void BindAttributeCallbacks();

	/** MoveSpeed 属性变化回调，双端同步更新 CharacterMovement->MaxWalkSpeed */
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);

	//~ Top-Down MOBA Camera
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> TopDownCamera;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float MinCameraZoomLength = 800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float MaxCameraZoomLength = 2000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	float CameraZoomStep = 120.0f;

	//~ GAS Initial Attributes
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|Attributes")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffect;

	bool bAttributesInitialized = false;
	FDelegateHandle MoveSpeedChangedDelegateHandle;
};
