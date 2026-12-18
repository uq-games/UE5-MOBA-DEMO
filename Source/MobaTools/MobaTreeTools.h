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
	static bool RunningTree(APawn* Unit, FName Expected);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool LiveBody(ACharacter* Unit, bool bCreep, bool bDead);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool BodySweep(ACharacter* Unit, FVector End, bool bExpectBlock);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool PatienceStyle(class UProgressBar* Bar, bool bBuild);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool NeutralTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool HeroTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild);
	UFUNCTION(BlueprintCallable, Category="Moba|AI")
	static bool LaneTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild);
};
