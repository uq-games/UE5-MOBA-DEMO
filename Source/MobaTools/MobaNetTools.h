#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "MobaNetTools.generated.h"

class AMobaPlayerController;

/** Read-only connection probes. Only EmulateWeakLink changes state, on this PIE driver's outgoing packets. */
UCLASS()
class UMobaNetTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Moba|Network")
	static bool EmulateWeakLink(UWorld* World);

	UFUNCTION(BlueprintCallable, Category="Moba|Network")
	static TMap<FString, double> ReadLink(AMobaPlayerController* Controller);

	UFUNCTION(BlueprintCallable, Category="Moba|Network")
	static TMap<FString, double> ReadCombat(AMobaPlayerController* Controller);
};
