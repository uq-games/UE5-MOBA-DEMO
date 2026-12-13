#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "MobaTeamAgentInterface.generated.h"

UINTERFACE(BlueprintType)
class MOBADEMO_API UMobaTeamAgentInterface : public UInterface
{
	GENERATED_BODY()
};

class MOBADEMO_API IMobaTeamAgentInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Team")
	FGameplayTag GetMobaTeamTag() const;

	static bool AreHostile(const AActor* First, const AActor* Second);
};
