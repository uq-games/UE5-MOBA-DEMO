#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "MobaAbilitySystemComponent.generated.h"

class UGameplayAbility;
struct FGameplayTag;

/**
 * 项目自定义 AbilitySystemComponent：负责技能批量授予与基于 GameplayTag 的技能激活入口
 */
UCLASS()
class MOBADEMO_API UMobaAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UMobaAbilitySystemComponent();

	void GrantStartupAbilities(const TArray<TSubclassOf<UGameplayAbility>>& StartupAbilities);
	bool TryActivateAbilityByInputTag(const FGameplayTag& InputTag);
	const UGameplayAbility* GetAbilityByInputTag(const FGameplayTag& InputTag) const;
	bool CanAffordAbilityByInputTag(const FGameplayTag& InputTag) const;

private:
	const FGameplayAbilitySpec* FindAbilityByInputTag(const FGameplayTag& InputTag) const;
};
