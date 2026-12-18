#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameStateBase.h"
#include "MobaGameState.generated.h"

/**
 * 1v1 MOBA 同步游戏状态骨架
 */
UENUM(BlueprintType)
enum class EMobaMatchPhase : uint8
{
	HeroSelect,
	InProgress,
	Ended
};

USTRUCT(BlueprintType)
struct FMobaMatchResult
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) EMobaMatchPhase Phase = EMobaMatchPhase::HeroSelect;
	UPROPERTY(BlueprintReadOnly) FGameplayTag WinningTeamTag;
};

UCLASS()
class MOBADEMO_API AMobaGameState : public AGameStateBase
{
	GENERATED_BODY()

  public:
	AMobaGameState();
	UPROPERTY(EditDefaultsOnly, Category="Presentation") TObjectPtr<class UMobaBattleAudio> BattleAudio;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	TSharedPtr<struct FStreamableHandle> LoadedCues;
public:
	UPROPERTY(EditDefaultsOnly, Category = "Presentation") TObjectPtr<class UMobaCuePalette> CombatEffects;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TArray<TObjectPtr<class UMobaHeroDefinition>> HeroCatalog;
	UPROPERTY(Replicated, BlueprintReadOnly) double HeroSelectEndTime = 0;
	UPROPERTY(Replicated) double BattleStart = 0;
	const UMobaHeroDefinition* Hero(FName Id) const;
	FName FirstPlayableHero(FName Excluding = NAME_None) const;
	void StartBattle();
	UPROPERTY(EditDefaultsOnly, Category = "Vision") TSubclassOf<class UGameplayEffect> RevealEffect;
	UPROPERTY(EditDefaultsOnly, Category = "Vision") TObjectPtr<class UMaterialInterface> BushMaterial;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy")
	TObjectPtr<class UMobaEconomyConfig> Economy;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	UPROPERTY(ReplicatedUsing = OnRep_MatchResult, BlueprintReadOnly, Category = "Match") FMobaMatchResult MatchResult;
	DECLARE_MULTICAST_DELEGATE(FOnMatchResultChanged);
	FOnMatchResultChanged OnMatchResultChanged;
	void EndMatch(FGameplayTag Winner);
	UFUNCTION() void OnRep_MatchResult();
	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;

	DECLARE_MULTICAST_DELEGATE(FOnRosterChanged);
	FOnRosterChanged OnRosterChanged;
};
