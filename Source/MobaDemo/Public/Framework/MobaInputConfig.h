#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MobaInputConfig.generated.h"

class UInputAction;

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaAbilityInputBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InputAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FGameplayTag InputTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	bool bPreviewOnHoldActivateOnRelease = false;
};

UCLASS(BlueprintType)
class MOBADEMO_API UMobaInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TArray<FMobaAbilityInputBinding> AbilityBindings;
};
