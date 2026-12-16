#pragma once

#include "Engine/DataAsset.h"
#include "MobaBattleAudio.generated.h"

class UAudioComponent;
class USoundBase;
class USoundMix;

// A single bank of soft cues, shared by the combat, presentation and UI layers.
// Component lifetime belongs to the world (one-shots) or to the active GameplayCue.
UCLASS()
class MOBADEMO_API UMobaBattleAudio : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere) TMap<FName, TSoftObjectPtr<USoundBase>> Clips;
	UPROPERTY(EditAnywhere) TSoftObjectPtr<USoundMix> ImpactDuck;
	UPROPERTY(EditAnywhere) TSet<FName> HeavyEvents;

	static const UMobaBattleAudio* Find(const UObject* Context);
	static UAudioComponent* Play(AActor* Source, FName Key, float Gain = 1.f, bool bAttach = false);
	static UAudioComponent* At(AActor* Source, FName Key, FVector Where, float Gain = 1.f);
	static UAudioComponent* Emit(AActor* Source, const TSoftObjectPtr<USoundBase>& Clip, FVector Where,
	                             float Gain = 1.f, bool bAttach = false);
};
