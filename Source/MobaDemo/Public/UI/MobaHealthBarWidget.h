#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MobaHealthBarWidget.generated.h"

class UAbilitySystemComponent;
class UMobaAttributeSet;
class UProgressBar;
struct FOnAttributeChangeData;

/**
 * 单位头顶血条/蓝条 UMG 基类，绑定到所属 ASC 的属性变化委托
 */
UCLASS()
class MOBADEMO_API UMobaHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void BindToAbilitySystem(UAbilitySystemComponent* InASC, const UMobaAttributeSet* InAttributeSet);
	void UnbindFromAbilitySystem();

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnHealthChanged(float CurrentHealth, float MaxHealth);

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnManaChanged(float CurrentMana, float MaxMana);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ManaProgressBar;

private:
	void HandleHealthAttributeChanged(const FOnAttributeChangeData& Data);
	void HandleManaAttributeChanged(const FOnAttributeChangeData& Data);
	void RefreshHealth();
	void RefreshMana();

	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	TWeakObjectPtr<const UMobaAttributeSet> BoundAttributeSet;

	FDelegateHandle HealthChangedHandle;
	FDelegateHandle MaxHealthChangedHandle;
	FDelegateHandle ManaChangedHandle;
	FDelegateHandle MaxManaChangedHandle;
};
