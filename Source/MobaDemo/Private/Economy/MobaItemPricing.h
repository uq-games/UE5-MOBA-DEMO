#pragma once

#include "Economy/MobaInventoryComponent.h"

namespace MobaItemPricing
{
// Only valid during a synchronous call. The catalog owns Item. Slots are in ascending
// inventory order so a successful upgrade can consume them in reverse without reindexing.
struct FQuote
{
	const UMobaItemDefinition* Item = nullptr;
	TArray<int32, TInlineAllocator<UMobaInventoryComponent::SlotCount>> Slots;
	int32 Cost = 0;
	bool bFits = false;

	bool CanPurchase(int32 Gold) const { return bFits && Gold >= Cost; }
};

FQuote Quote(const UMobaEconomyConfig* Rules, TConstArrayView<FName> Equipped, FName Id);
const UMobaItemDefinition* Recommend(const UMobaEconomyConfig& Rules, TConstArrayView<FName> Equipped, FName BootsId);
}
