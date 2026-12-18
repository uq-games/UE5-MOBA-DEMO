#pragma once
#include "CoreMinimal.h"
#include "Components/ProgressBar.h"

// The same interpolation runs on both visible widgets. No per-unit timer or world reference.
struct FMobaDamageLag
{
	float Last = -1.f, Tail = 0.f, Hold = 0.f, Maximum = 0.f;

	// Buying health changes the denominator. Keep any real damage trail in hit
	// points, otherwise gaining MaxHealth alone looks like an incoming strike.
	void SetMaximum(float Value)
	{
		if (Maximum > 0.f && Value > 0.f && Value != Maximum && Last >= 0.f)
		{
			const float Scale = Maximum / Value;
			Last = FMath::Min(Last * Scale, 1.f);
			Tail = FMath::Min(Tail * Scale, 1.f);
		}
		Maximum = Value;
	}

	void Update(UProgressBar* Main, UProgressBar* Lag, float Delta)
	{
		if (!Main || !Lag)
			return;
		const float Value = Main->GetPercent();
		if (Last < 0 || Value > Last)
		{
			Tail = Value;
			Hold = 0;
		}
		else if (Value < Last)
		{
			Tail = FMath::Max(Last, Tail);
			Hold = .15f;
		}
		else if (Hold > 0)
			Hold -= Delta;
		else
			Tail = FMath::Max(Value, Tail - Delta * 1.55f);
		Last = Value;
		if (!FMath::IsNearlyEqual(Lag->GetPercent(), Tail))
			Lag->SetPercent(Tail);
	}
};
