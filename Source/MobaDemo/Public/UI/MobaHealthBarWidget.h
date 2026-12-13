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
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UProgressBar> ShieldProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ManaProgressBar;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Team")
	FLinearColor AlliedHealthColor = FLinearColor(0.30f, 0.85f, 0.38f);
	UPROPERTY(EditDefaultsOnly, Category = "UI|Team")
	FLinearColor EnemyHealthColor = FLinearColor(0.96f, 0.22f, 0.16f);

private:
	void RefreshTeamColor();
	FTimerHandle TeamColorRetry;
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
