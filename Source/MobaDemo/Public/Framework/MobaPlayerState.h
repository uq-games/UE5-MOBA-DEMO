#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"
#include "MobaPlayerState.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class UGameplayEffect;
class UMobaAbilitySystemComponent;
class UMobaAttributeSet;
class AMobaHeroCharacter;

DECLARE_MULTICAST_DELEGATE(FMobaPlayerStateChanged);

/**
 * 英雄玩家的 GAS 载体（OwnerActor），持有 ASC、AttributeSet 与同步阵营标签
 */
UCLASS()
class MOBADEMO_API AMobaPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AMobaPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UFUNCTION(BlueprintPure, Category = "AbilitySystem")
	UMobaAttributeSet* GetAttributeSet() const { return AttributeSet; }

	UFUNCTION(BlueprintPure, Category = "Team")
	FGameplayTag GetTeamTag() const { return TeamTag; }

	void SetTeamTag(const FGameplayTag& NewTeamTag);
	void InitializeDefaultAttributes(TSubclassOf<UGameplayEffect> EffectClass, AActor* Avatar);
	void InitializeStartupAbilities(const TArray<TSubclassOf<UGameplayAbility>>& AbilityClasses, AActor* Avatar);

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	int32 GetKills() const { return Kills; }

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	int32 GetDeaths() const { return Deaths; }

	void AddKill();
	void AddDeath();

	UFUNCTION(BlueprintPure, Category = "Combat|Respawn")
	double GetRespawnEndTime() const { return RespawnEndTime; }

	void ScheduleRespawn(AMobaHeroCharacter* Hero, float Delay);
	FMobaPlayerStateChanged OnScoreChanged;
	FMobaPlayerStateChanged OnRespawnChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AbilitySystem")
	TObjectPtr<UMobaAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AbilitySystem")
	TObjectPtr<UMobaAttributeSet> AttributeSet;

	UPROPERTY(ReplicatedUsing = OnRep_TeamTag, BlueprintReadOnly, Category = "Team")
	FGameplayTag TeamTag;

	UPROPERTY(ReplicatedUsing = OnRep_Kills, BlueprintReadOnly, Category = "Combat|Stats")
	int32 Kills = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Deaths, BlueprintReadOnly, Category = "Combat|Stats")
	int32 Deaths = 0;

private:
	UFUNCTION()
	void OnRep_TeamTag();
	UFUNCTION()
	void OnRep_Kills();
	UFUNCTION()
	void OnRep_Deaths();
	UFUNCTION()
	void OnRep_RespawnEndTime();
	void SetRespawnEndTime(double NewTime);
	void TryCompleteRespawn();

	UPROPERTY(ReplicatedUsing = OnRep_RespawnEndTime)
	double RespawnEndTime = 0.0;

	TWeakObjectPtr<AMobaHeroCharacter> PendingRespawnHero;
	FTimerHandle RespawnTimer;
	bool bDefaultAttributesInitialized = false;
	bool bStartupAbilitiesGranted = false;
};
