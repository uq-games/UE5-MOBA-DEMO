#pragma once
#include "Components/ActorComponent.h"
#include "GameplayEffectTypes.h"
#include "MobaInventoryComponent.generated.h"

class UMobaEconomyConfig;

USTRUCT(BlueprintType)
struct FMobaWallet
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 Gold = 500;
	UPROPERTY(BlueprintReadOnly) int32 Level = 1;
	UPROPERTY(BlueprintReadOnly) int32 Experience = 0;
	UPROPERTY(BlueprintReadOnly) int32 NextLevelExp = 120;
};

UCLASS()
class MOBADEMO_API UMobaInventoryComponent : public UActorComponent
{
	GENERATED_BODY()
  public:
	UMobaInventoryComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(ReplicatedUsing = OnRep_Wallet, BlueprintReadOnly) FMobaWallet Wallet;
	UPROPERTY(ReplicatedUsing = OnRep_Inventory, BlueprintReadOnly) TArray<FName> EquippedItems;
	DECLARE_MULTICAST_DELEGATE(FChanged);
	FChanged OnEconomyChanged;
	FChanged OnInventoryChanged;
	void Award(int32 Gold, int32 Experience);
	UFUNCTION(BlueprintPure) int32 EffectiveCost(FName Id) const;
	UFUNCTION(BlueprintPure) bool CanPurchase(FName Id) const;
	bool Purchase(FName Id);
	const class UMobaItemDefinition* Recommended() const;
	void Sell(int32 Index);
	const UMobaEconomyConfig* Config() const;

  private:
	UFUNCTION() void OnRep_Wallet();
	UFUNCTION() void OnRep_Inventory();
	bool CanTrade() const;
	struct FQuote
	{
		const UMobaItemDefinition* Item = nullptr;
		TArray<int32, TInlineAllocator<6>> Slots;
		int32 Cost = 0;
		bool bFits = false;
	};
	FQuote Quote(FName Id) const;
	bool bTrading = false;
	TArray<FActiveGameplayEffectHandle> Handles;
};
