#pragma once
#include "Blueprint/UserWidget.h"
#include "MobaShopSlot.generated.h"

class UMobaItemDefinition;
class UMobaInventoryComponent;

UCLASS()
class MOBADEMO_API UMobaShopSlot : public UUserWidget
{
	GENERATED_BODY()
  public:
	void Present(const UMobaItemDefinition* Item, int32 ItemSlot, const UMobaInventoryComponent& Bag, bool bShopOpen);

  protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<class UButton> TradeButton;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<class UTextBlock> ItemLabel;

  private:
	FName ItemId;
	int32 SellIndex = INDEX_NONE;
	UFUNCTION() void Trade();
};
