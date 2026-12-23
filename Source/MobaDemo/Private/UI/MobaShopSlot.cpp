#include "UI/MobaShopSlot.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Framework/MobaPlayerController.h"
#include "Economy/MobaItemDefinition.h"
#include "Economy/MobaInventoryComponent.h"

void UMobaShopSlot::NativeConstruct()
{
	Super::NativeConstruct();
	if (TradeButton)
		TradeButton->OnClicked.AddUniqueDynamic(this, &UMobaShopSlot::Trade);
}
void UMobaShopSlot::NativeDestruct()
{
	if (TradeButton)
		TradeButton->OnClicked.RemoveDynamic(this, &UMobaShopSlot::Trade);
	Super::NativeDestruct();
}
void UMobaShopSlot::Present(const UMobaItemDefinition* Item, int32 ItemSlot, const UMobaInventoryComponent& Bag,
                            bool bShopOpen)
{
	SellIndex = ItemSlot;
	ItemId = Item ? Item->ItemId : NAME_None;
	if (!ItemLabel || !TradeButton)
		return;
	if (!Item)
	{
		TradeButton->SetIsEnabled(false);
		TradeButton->SetToolTipText(FText::GetEmpty());
		ItemLabel->SetText(ItemSlot == INDEX_NONE ? FText::FromString(TEXT("—")) : FText::GetEmpty());
		return;
	}

	if (SellIndex == INDEX_NONE)
	{
		const auto Preview = Bag.PreviewPurchase(ItemId);
		TradeButton->SetIsEnabled(Preview.bCanPurchase);
		TradeButton->SetToolTipText(Item->Description);
		ItemLabel->SetText(FText::FromString(FString::Printf(
		    TEXT("%s   %s%d G\n%s"), *Item->DisplayName.ToString(), Preview.Cost < Item->Cost ? TEXT("补 ") : TEXT(""),
		    Preview.Cost, *Item->StatSummary.ToString())));
		return;
	}

	TradeButton->SetIsEnabled(true);
	ItemLabel->SetText(FText::GetEmpty());
	FString Tooltip = Item->DisplayName.ToString() + TEXT("  ") + Item->StatSummary.ToString();
	if (bShopOpen)
		Tooltip += FString::Printf(TEXT("   出售 +%d G"), Item->SellRefund());
	TradeButton->SetToolTipText(FText::FromString(Tooltip));
}

void UMobaShopSlot::Trade()
{
	auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer());
	if (!PC || !PC->IsLocalController() || ItemId.IsNone())
		return;
	if (SellIndex == INDEX_NONE)
		PC->Server_PurchaseItem(ItemId);
	else
		PC->Server_SellItem(SellIndex);
}
