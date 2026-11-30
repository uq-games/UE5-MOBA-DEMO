#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MobaGameMode.generated.h"

class AController;
class APlayerController;

/**
 * 1v1 MOBA 权威游戏模式（仅存在于 Dedicated Server）
 */
UCLASS()
class MOBADEMO_API AMobaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMobaGameMode();

	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
};
