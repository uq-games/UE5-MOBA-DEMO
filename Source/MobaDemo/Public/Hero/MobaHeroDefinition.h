#pragma once
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MobaHeroDefinition.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class EMobaHeroGauge : uint8
{
	None,
	Energy,
	Form,
	Charges
};

USTRUCT(BlueprintType)
struct FMobaAbilityDisplayInfo
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UTexture2D> Icon;
};

UCLASS(BlueprintType)
class MOBADEMO_API UMobaHeroLevelConfig : public UDataAsset
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly) int32 FirstLevelCost = 120;
	UPROPERTY(EditDefaultsOnly) int32 LevelCostStep = 40;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class UGameplayEffect> GrowthEffect;
};

UCLASS(BlueprintType)
class MOBADEMO_API UMobaHeroDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FName HeroId;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> SelectSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> LockSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> RecallSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> ReviveSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> FirstBloodSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> KillSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> ObjectiveSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> VictorySound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> DefeatSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> LowManaSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> CooldownSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UMobaHeroLevelConfig> LevelGrowthConfig;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText RoleTitle;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI") FText PassiveDescription;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI") EMobaHeroGauge Gauge = EMobaHeroGauge::None;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy") FName RecommendedBoots;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class AMobaHeroCharacter> HeroPawnClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class UGameplayEffect> DefaultAttributesEffect;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TArray<TSubclassOf<class UGameplayAbility>> StartupAbilities;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UTexture2D> HeroPortrait;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TMap<FGameplayTag, FMobaAbilityDisplayInfo> AbilityDisplayMap;
};
