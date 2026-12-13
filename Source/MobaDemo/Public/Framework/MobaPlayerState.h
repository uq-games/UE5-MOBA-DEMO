#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "GameFramework/PlayerState.h"
#include "MobaPlayerState.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class UGameplayEffect;
class UMobaAbilitySystemComponent;
class UMobaAttributeSet;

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
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TSoftObjectPtr<class USoundBase> PurchaseSound;
	UPROPERTY(ReplicatedUsing = OnRep_HeroSelection, BlueprintReadOnly) FName SelectedHeroId;
	UPROPERTY(ReplicatedUsing = OnRep_HeroSelection, BlueprintReadOnly) bool bHeroLockedIn = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UMobaSummonManagerComponent> Summons;
	FMobaPlayerStateChanged OnHeroSelectionChanged;
	UFUNCTION() void OnRep_HeroSelection();
	void Choose(FName Id, bool bLock);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	TObjectPtr<class UMobaInventoryComponent> Inventory;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UFUNCTION(BlueprintPure, Category = "AbilitySystem")
	UMobaAttributeSet* GetAttributeSet() const
	{
		return AttributeSet;
	}

	UFUNCTION(BlueprintPure, Category = "Team")
	FGameplayTag GetTeamTag() const
	{
		return TeamTag;
	}

	void SetTeamTag(const FGameplayTag& NewTeamTag);
	void InitializeDefaultAttributes(TSubclassOf<UGameplayEffect> EffectClass, AActor* Avatar);
	void InitializeStartupAbilities(const TArray<TSubclassOf<UGameplayAbility>>& AbilityClasses, AActor* Avatar);

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	int32 GetKills() const
	{
		return Kills;
	}

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	int32 GetDeaths() const
	{
		return Deaths;
	}

	UPROPERTY(Replicated, BlueprintReadOnly) int32 LastHits = 0;
	void AddKill();
	void AddDeath();

	UFUNCTION(BlueprintPure, Category = "Combat|Respawn")
	double GetRespawnEndTime() const
	{
		return RespawnEndTime;
	}

	void SetRespawnEndTime(double NewTime);
	FMobaPlayerStateChanged OnScoreChanged;
	FMobaPlayerStateChanged OnRespawnChanged;

  protected:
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

	UPROPERTY(ReplicatedUsing = OnRep_RespawnEndTime)
	double RespawnEndTime = 0.0;

	bool bDefaultAttributesInitialized = false;
	bool bStartupAbilitiesGranted = false;
};
