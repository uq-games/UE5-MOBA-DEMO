#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "MobaCharacterBase.generated.h"

class UAbilitySystemComponent;
class UMobaAbilitySystemComponent;
class UMobaAttributeSet;

/**
 * 英雄与小兵的公共角色基类，统一对外提供 IAbilitySystemInterface 访问入口
 */
UCLASS()
class MOBADEMO_API AMobaCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AMobaCharacterBase();

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UFUNCTION(BlueprintPure, Category = "AbilitySystem")
	UMobaAttributeSet* GetAttributeSet() const;

protected:
	// 使用弱引用指向实际所属的 ASC / AttributeSet：
	// - 英雄由 AMobaPlayerState 持有强引用
	// - 非玩家单位（小兵等）由子类自身持有强引用
	TWeakObjectPtr<UMobaAbilitySystemComponent> AbilitySystemComponent;
	TWeakObjectPtr<UMobaAttributeSet> AttributeSet;
};
