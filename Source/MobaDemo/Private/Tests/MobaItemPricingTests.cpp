#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/MobaItemDefinition.h"
#include "Economy/MobaItemPricing.h"
#include "Misc/AutomationTest.h"

namespace
{
UMobaItemDefinition* AddTestItem(UMobaEconomyConfig& Rules, FName Id, int32 Cost)
{
	auto* Item = NewObject<UMobaItemDefinition>(&Rules);
	Item->ItemId = Id;
	Item->Cost = Cost;
	Rules.Catalog.Add(Item);
	return Item;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaQuoteTest, "MobaDemo.Economy.RecipeQuotes",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaQuoteTest::RunTest(const FString&)
{
	using MobaItemPricing::Quote;
	auto* Rules = NewObject<UMobaEconomyConfig>();
	auto* A = AddTestItem(*Rules, "A", 100);
	auto* B = AddTestItem(*Rules, "B", 150);
	auto* Upgrade = AddTestItem(*Rules, "Upgrade", 500);
	Upgrade->RecipeComponents = {A->ItemId, B->ItemId, A->ItemId};
	const TArray<FName> OneCopy = {"B", "A"};
	const auto Partial = Quote(Rules, OneCopy, Upgrade->ItemId);
	TestEqual(TEXT("A single copy cannot pay twice"), Partial.Cost, 250);
	TestEqual(TEXT("Two distinct components"), Partial.Slots.Num(), 2);
	TestTrue(TEXT("Spend exactly the quoted amount"), Partial.CanPurchase(250));
	TestFalse(TEXT("Insufficient gold"), Partial.CanPurchase(249));

	const TArray<FName> Full = {"B", "Other", "A", "Other", "A", "Other"};
	const auto Offer = Quote(Rules, Full, Upgrade->ItemId);
	TestEqual(TEXT("All three components count"), Offer.Cost, 150);
	TestTrue(TEXT("A full bag allows upgrading"), Offer.bFits);
	TestTrue(TEXT("Ascending slots preserve the insertion point"),
	         Offer.Slots.Num() == 3 && Offer.Slots[0] == 0 && Offer.Slots[1] == 2 && Offer.Slots[2] == 4);
	TestFalse(TEXT("No seventh slot"), Quote(Rules, Full, A->ItemId).CanPurchase(MAX_int32));
	Upgrade->Cost = 150;
	TestEqual(TEXT("Discount cannot produce gold"), Quote(Rules, Full, Upgrade->ItemId).Cost, 0);
	TestTrue(TEXT("A fully paid upgrade is valid"), Quote(Rules, Full, Upgrade->ItemId).CanPurchase(0));

	for (FName Invalid : {FName(), FName("Missing"), Upgrade->ItemId})
	{
		Upgrade->RecipeComponents = {A->ItemId, Invalid};
		const auto Rejected = Quote(Rules, Full, Upgrade->ItemId);
		TestFalse(TEXT("Invalid recipe is not a free upgrade"), Rejected.CanPurchase(MAX_int32));
		TestTrue(TEXT("Invalid recipe retains no slots"), Rejected.Slots.IsEmpty());
	}
	Upgrade->RecipeComponents = {A->ItemId};
	A->Cost = 0;
	TestFalse(TEXT("Zero-price component rejected"), Quote(Rules, Full, Upgrade->ItemId).bFits);
	TestFalse(TEXT("Missing game state"), Quote(nullptr, Full, B->ItemId).bFits);
	TestFalse(TEXT("Unknown item"), Quote(Rules, Full, "Missing").bFits);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaShopTest, "MobaDemo.Economy.RecommendationAndRefund",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaShopTest::RunTest(const FString&)
{
	auto* Rules = NewObject<UMobaEconomyConfig>();
	const auto* Base = AddTestItem(*Rules, "Base", 100);
	const auto* Core = AddTestItem(*Rules, "Core", 150);
	const auto* Armor = AddTestItem(*Rules, "Item_ClothArmor", 100);
	auto* Boots = AddTestItem(*Rules, "Boots", 501);
	Boots->RecipeComponents = {Base->ItemId, Core->ItemId};
	TArray<FName> Bag;
	auto Next = [&]() { return MobaItemPricing::Recommend(*Rules, Bag, Boots->ItemId); };
	TestTrue(TEXT("Core first"), Next() == Core);
	Bag.Add(Core->ItemId);
	TestTrue(TEXT("Other component second"), Next() == Base);
	Bag.Add(Base->ItemId);
	TestTrue(TEXT("Upgrade once both parts are owned"), Next() == Boots);
	Bag.SetNum(UMobaInventoryComponent::SlotCount);
	TestTrue(TEXT("Upgrade fits the full bag"), Next() == Boots);
	Bag.Init(Boots->ItemId, UMobaInventoryComponent::SlotCount);
	TestNull(TEXT("Full bag without an upgrade"), Next());
	Bag = {Boots->ItemId, Core->ItemId};
	TestTrue(TEXT("Follow-up armor"), Next() == Armor);
	Boots->RecipeComponents.Reset();
	TestNull(TEXT("Incomplete build path"), Next());
	TestEqual(TEXT("Refund is rounded to whole gold"), Boots->SellRefund(), 351);
	Boots->SellRefundRatio = 1.5f;
	TestEqual(TEXT("Refund capped at item value"), Boots->SellRefund(), Boots->Cost);
	Boots->Cost = MAX_int32;
	TestEqual(TEXT("Full refunds preserve large integer prices"), Boots->SellRefund(), MAX_int32);
	Boots->Cost = -1;
	TestEqual(TEXT("Invalid prices cannot become debits"), Boots->SellRefund(), 0);
	Boots->Cost = 501;
	Boots->SellRefundRatio = -.1f;
	TestEqual(TEXT("Refund cannot be negative"), Boots->SellRefund(), 0);
	return true;
}

#endif
