#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "MobaGA_SkillQ.generated.h"

class UGameplayEffect;

/**
 * 英雄 Q 技能（范围伤害 + 眩晕控制）：LocalPredicted 触发，服务端执行范围检测、伤害与 Stun 状态施加
 */
UCLASS()
class MOBADEMO_API UMobaGA_SkillQ : public UMobaGameplayAbility
{
	GENERATED_BODY()

public:
	UMobaGA_SkillQ();
	float GetSkillRadius() const { return SkillRadius; }
	float GetSkillForwardOffset() const { return SkillForwardOffset; }

protected:
	virtual void ResolveHit(AMobaCharacterBase& SourceCharacter) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|SkillQ")
	float SkillRadius = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|SkillQ")
	float SkillForwardOffset = 200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|SkillQ")
	TSubclassOf<UGameplayEffect> StunEffectClass;
};
