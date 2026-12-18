#pragma once

#include "CoreMinimal.h"
#include "Combat/MobaUnitDeathListener.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "MobaGameMode.generated.h"

class AController;
class APlayerController;
class AMobaHeroCharacter;
class AMobaPlayerState;
class APlayerStart;

/**
 * 1v1 MOBA 权威游戏模式（专服、监听主机与单机）
 */
UCLASS()
class MOBADEMO_API AMobaGameMode : public AGameModeBase, public IMobaUnitDeathListener
{
	GENERATED_BODY()

  public:
	AMobaGameMode();
	virtual void BeginPlay() override;
	void RequestRematch();
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = "0.1")) float RematchDelay = 1.5f;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* Player) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* Controller) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	void TryStartBattle();
	void StartSolo(APlayerController* Player, FName Enemy);
	UPROPERTY(EditDefaultsOnly, Category = "Match|AI") TObjectPtr<class UBehaviorTree> HeroBotTree;
	UPROPERTY(EditDefaultsOnly, Category = "Selection") bool bAutoStartInPIE = false;
	UPROPERTY(EditDefaultsOnly, Category = "Selection") float SelectionSeconds = 30;

	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId,
	                      FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCombatEvent, AActor&, AActor*, float);
	FOnCombatEvent OnUnitDamaged;
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCombatReward, AActor&, AActor*, FGameplayTag);
	FOnCombatReward OnCombatReward;
	virtual void NotifyUnitDamaged(AActor& Victim, AActor* Attacker, float Damage) override;
	virtual void HandleUnitDied(AActor& Victim, AActor* KillerActor) override;
	virtual void Logout(AController* Exiting) override;

  protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Team")
	TMap<FGameplayTag, FName> TeamPlayerStartTagAliases;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Respawn", meta = (ClampMin = "0.1"))
	float RespawnDelay = 5.0f;

  private:
	void PayIncome();
	void AutoSolo();
	TWeakObjectPtr<class AMobaHeroAIController> Opponent;
	void SelectionTimeout();
	FTimerHandle SelectionTimer;
	bool bSelectionExpired = false;
	FTimerHandle IncomeTimer;
	void HandleCombatReward(AActor& Victim, AActor* Killer, FGameplayTag UnitType, AMobaPlayerState* Recipient);
	void RestartArena();
	FTimerHandle RematchTimer;
	bool bFirstBlood = false;
	void EndMatch(const FGameplayTag& Winner);
	APlayerStart* FindTeamPlayerStart(const FGameplayTag& TeamTag) const;
	void ScheduleHeroRespawn(AMobaPlayerState& Player, AMobaHeroCharacter& Hero, float Delay);
	void TryCompleteRespawn(TWeakObjectPtr<AMobaPlayerState> Player, TWeakObjectPtr<AMobaHeroCharacter> Hero);

	TMap<TWeakObjectPtr<AMobaPlayerState>, FTimerHandle> RespawnTimers;
};
