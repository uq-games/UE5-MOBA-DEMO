#pragma once

#include "CoreMinimal.h"
#include "GameplayPrediction.h"
#include "MobaStagePlayback.generated.h"

class UAnimInstance;
class UAnimMontage;

// GAS serializes a client prediction key back only to the connection which originated it.
// Sequence also distinguishes successive uses of the same clip for simulated proxies.
USTRUCT()
struct FMobaMontageStage
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UAnimMontage> Clip;
	UPROPERTY() FPredictionKey Activation;
	UPROPERTY() uint8 Sequence = 0;
};

// Local playback bookkeeping. The server, not this cache, decides hits and movement.
class FMobaStagePlayback
{
public:
	void Predict(UAnimInstance& Anim, UAnimMontage* Clip, const FPredictionKey& Activation);
	void Cancel(UAnimInstance& Anim, const FPredictionKey& Activation);
	void Apply(UAnimInstance& Anim, const FMobaMontageStage& Stage, UAnimMontage* Previous, bool bOwner);
	void Reset();

private:
	struct FStart
	{
		TWeakObjectPtr<UAnimMontage> Clip;
		FPredictionKey Activation;
		int32 Instance = INDEX_NONE;
	};
	TArray<FStart, TInlineAllocator<4>> Recent;
	int32 ConfirmedInstance = INDEX_NONE;
};
