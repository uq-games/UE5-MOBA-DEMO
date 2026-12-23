#include "UI/MobaHUDWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/MobaShopSlot.h"

void UMobaHUDWidget::BuyRecommended()
{
	auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer());
	auto* Bag = OwnState.IsValid() ? OwnState->Inventory.Get() : nullptr;
	auto* Next = Bag ? Bag->Recommended() : nullptr;
	if (PC && PC->IsLocalController() && Next && Bag->CanPurchase(Next->ItemId))
		PC->Server_PurchaseItem(Next->ItemId);
}

void UMobaHUDWidget::ToggleShop()
{
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (!ShopPanel || !GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	const bool bOpen = ShopPanel->GetVisibility() == ESlateVisibility::Collapsed;
	ShopPanel->SetVisibility(bOpen ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	OnShopToggled(bOpen);
	RefreshEconomy();
}

void UMobaHUDWidget::RefreshEconomy()
{
	const auto* PS = OwnState.Get();
	const auto* Bag = PS ? PS->Inventory.Get() : nullptr;
	const auto* Rules = Bag ? Bag->Config() : nullptr;
	if (!Rules)
		return;
	const auto& Data = Bag->Wallet;
	const auto& Items = Bag->EquippedItems;
	const bool bOpen = ShopPanel && ShopPanel->GetVisibility() != ESlateVisibility::Collapsed;
	if (WalletText)
		WalletText->SetText(FText::AsNumber(Data.Gold));
	SetLabel("PersonalGold", FString::FromInt(Data.Gold));
	SetLabel("LevelBadge", FString::FromInt(Data.Level));
	const auto* Next = Bag->Recommended();
	const auto Preview = Next ? Bag->PreviewPurchase(Next->ItemId) : FMobaPurchasePreview{};
	bCanQuickBuy = Preview.bCanPurchase;
	if (auto* Button = Cast<UButton>(FindPart("QuickBuyButton")))
	{
		Button->SetVisibility(Next ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Button->SetIsEnabled(bCanQuickBuy);
		Button->SetToolTipText(Next ? Next->Description : FText::GetEmpty());
		Button->SetBackgroundColor(FLinearColor::Transparent);
	}
	SetPicture("NextIcon", Next ? Next->Icon.Get() : nullptr);
	SetLabel("NextItem", Next ? FString::FromInt(Preview.Cost) : FString());
	for (const FName Id : {FName("QuickRim"), FName("QuickKey"), FName("QuickPlate"), FName("QuickTrim")})
		if (auto* Art = FindPart(Id))
			Art->SetVisibility(Next ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (auto* Rim = Cast<UImage>(FindPart("QuickRim")))
		if (auto* Mat = Rim->GetDynamicMaterial())
			Mat->SetScalarParameterValue("Ready", bCanQuickBuy ? 1.f : 0.f);
	if (ExperienceBar)
		ExperienceBar->SetPercent(Data.NextLevelExp ? float(Data.Experience) / Data.NextLevelExp : 1.f);
	for (int32 i = 0; i < UMobaInventoryComponent::SlotCount; ++i)
	{
		const auto* Item = Items.IsValidIndex(i) ? Rules->Find(Items[i]) : nullptr;
		SetPicture(*FString::Printf(TEXT("Bag%d"), i), Item ? Item->Icon.Get() : nullptr);
		if (auto* ItemSlot = Cast<UMobaShopSlot>(FindPart(*FString::Printf(TEXT("Slot%d"), i))))
			ItemSlot->Present(Item, i, *Bag, bOpen);
	}
	if (bOpen)
	{
		for (int32 i = 0; i < Rules->Catalog.Num(); ++i)
			if (auto* ItemSlot = Cast<UMobaShopSlot>(FindPart(*FString::Printf(TEXT("Buy%d"), i))))
				ItemSlot->Present(Rules->Catalog[i], INDEX_NONE, *Bag, true);
	}
	OnEconomyUpdated(Data.Gold, Data.Level, Data.Experience, Data.NextLevelExp);
	OnInventoryUpdated(Items);
}
