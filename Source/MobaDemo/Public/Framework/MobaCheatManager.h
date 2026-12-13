#pragma once
#include "GameFramework/CheatManager.h"
#include "MobaCheatManager.generated.h"

UCLASS()
class MOBADEMO_API UMobaCheatManager : public UCheatManager
{
	GENERATED_BODY()
  public:
	UFUNCTION(Exec) void MobaAddGold(int32 Amount);
	UFUNCTION(Exec) void MobaSetLevel(int32 TargetLevel);
	UFUNCTION(Exec) void MobaResetCooldowns();
	UFUNCTION(Exec) void MobaSpawnWave();
	UFUNCTION(Exec) void MobaToggleGod();

  private:
	void Submit(uint8 Action, int32 Value = 0);
};
