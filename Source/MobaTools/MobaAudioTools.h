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
	// PIE probes only. Read the mixer after it has applied concurrency.
	UFUNCTION(BlueprintCallable, Category="Moba|Audio")
	static int32 ActiveVoices(AActor* Listener, FName Key);

	UFUNCTION(BlueprintCallable, Category="Moba|Audio")
	static int32 WorldComponents(AActor* Listener);

	UFUNCTION(BlueprintCallable, Category="Moba|Audio")
	static int32 SwarmVolley(const TArray<AActor*>& Mechs);
	UFUNCTION(BlueprintCallable, Category="Moba|Audio")
	static bool SystemAsset(UObject* Asset, float Value, float Extra, USoundClass* Ambient, bool Write);

	UFUNCTION(BlueprintCallable, Category="Moba|Audio")
	static bool VariantGraph(USoundCue* Cue, const TArray<USoundWave*>& Waves, USoundClass* Track,
	                         USoundAttenuation* Range, USoundConcurrency* Limit, bool Loop, bool Write);
};
