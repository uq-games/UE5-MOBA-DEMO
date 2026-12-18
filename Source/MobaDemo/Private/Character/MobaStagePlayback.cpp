#include "Character/MobaStagePlayback.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

namespace
{
int32 ActiveInstance(UAnimInstance& Anim, UAnimMontage* Clip)
{
	const auto* Active = Clip ? Anim.GetActiveInstanceForMontage(Clip) : nullptr;
	return Active ? Active->GetInstanceID() : INDEX_NONE;
}
}

void FMobaStagePlayback::Predict(UAnimInstance& Anim, UAnimMontage* Clip, const FPredictionKey& Activation)
{
	if (!Clip || !Activation.IsLocalClientKey() || Anim.Montage_Play(Clip) <= 0.f)
		return;

	if (Recent.Num() == 4)
		Recent.RemoveAt(0, 1, EAllowShrinking::No);
	FStart& Start = Recent.AddDefaulted_GetRef();
	Start.Clip = Clip;
	Start.Activation = Activation;
	Start.Instance = ActiveInstance(Anim, Clip);
	UE_LOG(LogTemp, Verbose, TEXT("P16 predicted stage %s key=%d instance=%d"), *Clip->GetName(), Activation.Current,
	       Start.Instance);
}

void FMobaStagePlayback::Cancel(UAnimInstance& Anim, const FPredictionKey& Activation)
{
	for (const FStart& Start : Recent)
		if (Start.Activation == Activation && Start.Instance != INDEX_NONE &&
		    ActiveInstance(Anim, Start.Clip.Get()) == Start.Instance)
			Anim.Montage_Stop(.08f, Start.Clip.Get());
}

void FMobaStagePlayback::Apply(UAnimInstance& Anim, const FMobaMontageStage& Stage, UAnimMontage* Previous, bool bOwner)
{
	UAnimMontage* Clip = Stage.Clip.Get();
	if (!Clip)
	{
		// An expiry for swing N may arrive after the owner has predicted swing N+1 with the same asset.
		if (ConfirmedInstance != INDEX_NONE && ActiveInstance(Anim, Previous) == ConfirmedInstance)
			Anim.Montage_Stop(.055f, Previous);
		ConfirmedInstance = INDEX_NONE;
		return;
	}

	if (bOwner && Stage.Activation.IsLocalClientKey())
	{
		for (const FStart& Start : Recent)
		{
			if (Start.Activation != Stage.Activation || Start.Clip.Get() != Clip)
				continue;
			// The earlier swing may already be blending out or superseded. Never restart it on a late ACK.
			ConfirmedInstance = Start.Instance;
			UE_LOG(LogTemp, Verbose, TEXT("P16 confirmed stage %s at %.4f key=%d predicted=%d current=%d"),
			       *Clip->GetName(), Anim.Montage_GetPosition(Clip), Stage.Activation.Current, Start.Instance,
			       ActiveInstance(Anim, Clip));
			return;
		}
	}
	ConfirmedInstance = Anim.Montage_Play(Clip) > 0.f ? ActiveInstance(Anim, Clip) : INDEX_NONE;
}

void FMobaStagePlayback::Reset()
{
	Recent.Reset();
	ConfirmedInstance = INDEX_NONE;
}
