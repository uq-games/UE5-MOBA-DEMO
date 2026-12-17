#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MobaTreeTools.generated.h"

class UBehaviorTree;
class UBlackboardData;

UCLASS()
class UMobaTreeTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool PatienceStyle(class UProgressBar* Bar, bool bBuild);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool NeutralTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool LaneTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild);
};
