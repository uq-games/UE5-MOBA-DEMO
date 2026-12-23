#include "Economy/MobaItemPricing.h"

#include "Economy/MobaItemDefinition.h"

const UMobaItemDefinition* UMobaEconomyConfig::Find(FName Id) const
{
	if (!Id.IsNone())
		for (const auto& Item : Catalog)
			if (Item && Item->ItemId == Id)
				return Item;
	return nullptr;
}

namespace MobaItemPricing
{
FQuote Quote(const UMobaEconomyConfig* Rules, TConstArrayView<FName> Equipped, FName Id)
{
	const auto* Item = Rules ? Rules->Find(Id) : nullptr;
	if (!Item || Item->Cost <= 0)
		return {};

	FQuote Offer;
	Offer.Item = Item;
	Offer.Cost = Item->Cost;
	for (FName Part : Item->RecipeComponents)
	{
		const auto* Required = Rules->Find(Part);
		if (!Required || Required == Item || Required->Cost <= 0)
			return {};

		// Repeated parts each claim one distinct copy. Unowned parts are paid for in gold.
		for (int32 Index = 0; Index < Equipped.Num(); ++Index)
		{
			if (Equipped[Index] == Part && !Offer.Slots.Contains(Index))
			{
				Offer.Slots.Add(Index);
				Offer.Cost = FMath::Max(0, Offer.Cost - Required->Cost);
				break;
			}
		}
	}
	Offer.Slots.Sort();
	Offer.bFits = Equipped.Num() - Offer.Slots.Num() < UMobaInventoryComponent::SlotCount;
	return Offer;
}

const UMobaItemDefinition* Recommend(const UMobaEconomyConfig& Rules, TConstArrayView<FName> Equipped, FName BootsId)
{
	const auto* Boots = Rules.Find(BootsId);
	if (!Boots || Boots->RecipeComponents.Num() != 2)
		return nullptr;
	const FName Core = Boots->RecipeComponents[1];
	const bool bHasSpace = Equipped.Num() < UMobaInventoryComponent::SlotCount;
	if (!Equipped.Contains(BootsId))
	{
		if (bHasSpace)
			for (FName Part : {Core, Boots->RecipeComponents[0]})
				if (!Equipped.Contains(Part))
					return Rules.Find(Part);
		if (Quote(&Rules, Equipped, BootsId).bFits)
			return Boots;
	}
	if (!bHasSpace)
		return nullptr;
	static const FName ClothArmor(TEXT("Item_ClothArmor"));
	return Rules.Find(Equipped.Contains(Core) && !Equipped.Contains(ClothArmor) ? ClothArmor : Core);
}
}
