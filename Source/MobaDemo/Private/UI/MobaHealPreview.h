#pragma once

#include "Character/MobaHeroCharacter.h"
#include "Components/ProgressBar.h"

namespace MobaHealPreview
{
inline void Update(UProgressBar* Bar, const AMobaHeroCharacter* Hero, float Health, float Maximum)
{
	if (!Bar)
		return;
	const float Pending = Hero && !Hero->IsDead() ? Hero->GetPendingHealAmount() : 0.f;
	const bool bShow = Pending > .5f && Health > 0.f && Health < Maximum;
	Bar->SetPercent(bShow ? FMath::Clamp((Health + Pending) / FMath::Max(1.f, Maximum), 0.f, 1.f) : 0.f);
	Bar->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
}
