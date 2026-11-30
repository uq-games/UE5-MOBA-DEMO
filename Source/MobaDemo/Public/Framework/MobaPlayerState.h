#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "GameFramework/PlayerState.h"
#include "MobaPlayerState.generated.h"

class UAbilitySystemComponent;
class UMobaAbilitySystemComponent;
class UMobaAttributeSet;

/**
 * 英雄玩家的 GAS 载体（OwnerActor），持有 ASC、AttributeSet 与同步阵营标签
 */
UCLASS()
class MOBADEMO_API AMobaPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AMobaPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UFUNCTION(BlueprintPure, Category = "AbilitySystem")
	UMobaAttributeSet* GetAttributeSet() const { return AttributeSet; }

	UFUNCTION(BlueprintPure, Category = "Team")
	FGameplayTag GetTeamTag() const { return TeamTag; }

	void SetTeamTag(const FGameplayTag& NewTeamTag);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AbilitySystem")
	TObjectPtr<UMobaAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AbilitySystem")
	TObjectPtr<UMobaAttributeSet> AttributeSet;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Team")
	FGameplayTag TeamTag;
};
