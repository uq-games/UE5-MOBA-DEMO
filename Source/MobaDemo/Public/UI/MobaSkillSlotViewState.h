#pragma once

#include "GameplayTagContainer.h"
#include "MobaSkillSlotViewState.generated.h"

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaSkillSlotViewState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	FGameplayTag InputTag;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bGranted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bIsReady = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bIsOnCooldown = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float CooldownRemaining = 0.0f;
	UPROPERTY(BlueprintReadOnly) int32 CurrentCharges = 0;
	UPROPERTY(BlueprintReadOnly) int32 MaxCharges = 0;
	UPROPERTY(BlueprintReadOnly) float RechargeRemaining = 0;
	UPROPERTY(BlueprintReadOnly) float RechargePeriod = 0;
	UPROPERTY(BlueprintReadOnly) bool bRecast = false;
	UPROPERTY(BlueprintReadOnly) bool bControlled = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float CooldownDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bCanAffordCost = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bBlockedByOwnerState = false;
};
