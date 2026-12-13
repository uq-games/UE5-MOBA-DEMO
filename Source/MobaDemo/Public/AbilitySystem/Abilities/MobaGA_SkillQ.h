#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaGA_AreaImpact.h"
#include "MobaGA_SkillQ.generated.h"

class UGameplayEffect;

/**
 * 英雄 Q 技能（范围伤害 + 眩晕控制）：LocalPredicted 触发，服务端执行范围检测、伤害与 Stun 状态施加
 */
UCLASS()
class MOBADEMO_API UMobaGA_SkillQ : public UMobaGA_AreaImpact
{
	GENERATED_BODY()

public:
	UMobaGA_SkillQ();

protected:
	virtual TArray<TSubclassOf<UGameplayEffect>> GetTargetEffectClasses() const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Legacy")
	TSubclassOf<UGameplayEffect> StunEffectClass;
};
