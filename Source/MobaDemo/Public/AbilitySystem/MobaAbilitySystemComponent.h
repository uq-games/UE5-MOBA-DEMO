#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "MobaAbilitySystemComponent.generated.h"

class UMobaGameplayAbility;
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
	void ModifyCooldownByTag(FGameplayTag Tag, float Seconds);
	void RefundCooldownFraction(FGameplayTag Tag, float Fraction);
	bool RollCrit() const;
	UMobaGameplayAbility* ActiveCombatInput() const;
	bool CombatBusy() const;
	void ReserveFollowUp();
	bool WaitingForFollowUp() const;
  private:
	double FollowUpUntil = 0;
	TWeakObjectPtr<AActor> FollowUpAvatar;
  public:
	UMobaGameplayAbility *ActiveInput(FGameplayTag Tag) const;
#if !UE_BUILD_SHIPPING
	enum class ECritOverride : uint8
	{
		None,
		ForceCrit,
		ForceNoCrit
	};
	ECritOverride CritOverride = ECritOverride::None;
#endif

	void GrantStartupAbilities(const TArray<TSubclassOf<UGameplayAbility>>& StartupAbilities);
	bool TryActivateAbilityByInputTag(const FGameplayTag& InputTag);
	const UMobaGameplayAbility* GetAbilityByInputTag(const FGameplayTag& InputTag) const;
	bool CanAffordAbilityByInputTag(const FGameplayTag& InputTag) const;
	bool CanActivateAbilityByInputTag(const FGameplayTag& InputTag) const;
	bool GetAbilityCooldown(const FGameplayTag& InputTag, float& OutRemaining, float& OutDuration) const;

private:
	const FGameplayAbilitySpec* FindAbilityByInputTag(const FGameplayTag& InputTag) const;
};
