#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "MobaGA_BasicAttack.generated.h"

/**
 * 英雄近战普攻技能：LocalPredicted 发起，服务端执行前方球体命中判定与单体伤害结算
 */
UCLASS()
class MOBADEMO_API UMobaGA_BasicAttack : public UMobaGameplayAbility
{
	GENERATED_BODY()

public:
	UMobaGA_BasicAttack();
	float GetAttackRange() const { return AttackRange; }

protected:
	virtual void ResolveHit(AMobaCharacterBase& SourceCharacter) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|BasicAttack")
	float AttackRange = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|BasicAttack")
	float AttackRadius = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|BasicAttack")
	float AttackForwardOffset = 120.0f;
};
