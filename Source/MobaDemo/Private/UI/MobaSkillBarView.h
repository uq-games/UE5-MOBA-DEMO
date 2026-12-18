#pragma once

#include "UI/MobaSkillSlotViewState.h"

class AGameStateBase;
class UMobaAbilitySystemComponent;

namespace MobaSkillBarView
{
using FSlots = TArray<FMobaSkillSlotViewState, TInlineAllocator<8>>;
FSlots Read(const UMobaAbilitySystemComponent* ASC, const AGameStateBase* Match, bool bRespawning,
            TConstArrayView<FGameplayTag> Inputs);
}
