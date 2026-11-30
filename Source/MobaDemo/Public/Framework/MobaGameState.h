#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "MobaGameState.generated.h"

/**
 * 1v1 MOBA 同步游戏状态骨架
 */
UCLASS()
class MOBADEMO_API AMobaGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AMobaGameState();
};
