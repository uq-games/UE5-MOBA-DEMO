#include "UI/MobaShopSlot.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Framework/MobaPlayerController.h"
#include "Economy/MobaItemDefinition.h"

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
void UMobaShopSlot::Present(const UMobaItemDefinition* Item, int32 ItemSlot, int32 Gold, bool bShopOpen)
{
	SellIndex = ItemSlot;
	ItemId = Item ? Item->ItemId : NAME_None;
	if (!ItemLabel || !TradeButton)
		return;
	const bool bBuy = SellIndex == INDEX_NONE;
	TradeButton->SetIsEnabled(Item && (bBuy ? Gold >= Item->Cost : true));
	FString Text = TEXT("—");
	if (Item)
	{
		Text = Item->DisplayName.ToString();
		if (bBuy)
			Text += FString::Printf(TEXT("    %d G\n%s"), Item->Cost, *Item->StatSummary.ToString());
		else if (bShopOpen)
			Text += FString::Printf(TEXT("\n+%d G"), FMath::RoundToInt(Item->Cost * Item->SellRefundRatio));
		TradeButton->SetToolTipText(Item->Description);
	}
	ItemLabel->SetText(FText::FromString(bBuy ? Text : FString()));
	if (Item && !bBuy)
		TradeButton->SetToolTipText(FText::FromString(
		    Item->DisplayName.ToString() + TEXT("  ") + Item->StatSummary.ToString() +
		    (bShopOpen ? FString::Printf(TEXT("   出售 +%d G"), FMath::RoundToInt(Item->Cost * Item->SellRefundRatio))
			           : FString())));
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
