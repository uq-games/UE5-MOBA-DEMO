#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaGA_MeleeSweep.h"
#include "MobaGA_BasicAttack.generated.h"

/**
 * 英雄近战普攻技能：LocalPredicted 发起，服务端执行前方球体命中判定与单体伤害结算
 */
UCLASS()
class MOBADEMO_API UMobaGA_BasicAttack : public UMobaGA_MeleeSweep
{
	GENERATED_BODY()

public:
	UMobaGA_BasicAttack();
};
