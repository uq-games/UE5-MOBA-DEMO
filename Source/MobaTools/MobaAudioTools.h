#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "MobaAudioTools.generated.h"

class USoundCue;
class USoundWave;
class USoundClass;
class USoundConcurrency;
class USoundAttenuation;

UCLASS()
class UMobaAudioTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="Moba|Audio")
	static bool SystemAsset(UObject* Asset, float Value, float Extra, USoundClass* Ambient, bool Write);

	UFUNCTION(BlueprintCallable, Category="Moba|Audio")
	static bool VariantGraph(USoundCue* Cue, const TArray<USoundWave*>& Waves, USoundClass* Track,
	                         USoundAttenuation* Range, USoundConcurrency* Limit, bool Loop, bool Write);
};
