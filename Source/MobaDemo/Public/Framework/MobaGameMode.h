#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MobaGameMode.generated.h"

class AController;
class APlayerController;
class AMobaHeroCharacter;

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
	void ScheduleHeroRespawn(AMobaHeroCharacter& Hero) const;
	bool TryRespawnHero(AMobaHeroCharacter& Hero) const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Respawn", meta = (ClampMin = "0.1"))
	float RespawnDelay = 5.0f;
};
