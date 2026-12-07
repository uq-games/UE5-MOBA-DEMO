#pragma once

#include "CoreMinimal.h"
#include "Character/MobaCharacterBase.h"
#include "MobaHeroCharacter.generated.h"

class AController;
class AMobaPlayerState;
class UGameplayAbility;
class UGameplayEffect;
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

	virtual FGameplayTag GetTeamTag() const override;
	virtual bool IsDead() const override;
	bool IsMovementBlocked() const;

protected:
	virtual void OnDeathConfirmed() override;
	//~ GAS Initial Attributes & Abilities
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|Attributes")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;

private:
	void AttachAbilitySystem(AMobaPlayerState* PlayerState);
	void DetachAbilitySystem();
	void BindAttributeCallbacks();
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);
	void RefreshMovementSpeed();

	FDelegateHandle MoveSpeedChangedDelegateHandle;
};
