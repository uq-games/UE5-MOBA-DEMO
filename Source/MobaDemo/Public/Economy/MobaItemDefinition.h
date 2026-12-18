#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MobaItemDefinition.generated.h"

class UGameplayEffect;
class UTexture2D;

UCLASS(BlueprintType)
class MOBADEMO_API UMobaItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FName ItemId;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText Description;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText StatSummary;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) int32 Cost = 300;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TArray<FName> RecipeComponents;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) float SellRefundRatio = .7f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UTexture2D> Icon;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<UGameplayEffect> ItemEffectClass;
};

USTRUCT(BlueprintType)
struct FMobaReward
{
	GENERATED_BODY()
	UPROPERTY(EditDefaultsOnly) int32 Gold = 0;
	UPROPERTY(EditDefaultsOnly) int32 Experience = 0;
};

UCLASS(BlueprintType)
class MOBADEMO_API UMobaEconomyConfig : public UDataAsset
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly) TArray<TObjectPtr<UMobaItemDefinition>> Catalog;
	UPROPERTY(EditDefaultsOnly) TMap<FGameplayTag, FMobaReward> Rewards;
	UPROPERTY(EditDefaultsOnly) int32 PassiveGold = 3;
	UPROPERTY(EditDefaultsOnly) int32 FirstLevelCost = 120;
	UPROPERTY(EditDefaultsOnly) int32 LevelCostStep = 40;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> GrowthEffect;
	UPROPERTY(EditDefaultsOnly) bool bRequireFountainForShop = false;
	const UMobaItemDefinition *Find(FName Id) const;
};
