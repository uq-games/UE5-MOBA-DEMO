#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Economy/MobaItemPricing.h"
#include "Economy/MobaRecovery.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "EngineUtils.h"
#include "GameplayEffectAggregator.h"
#include "Hero/MobaHeroDefinition.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"

UMobaInventoryComponent::UMobaInventoryComponent()
{
	SetIsReplicatedByDefault(true);
}

void UMobaInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMobaInventoryComponent, Wallet);
	DOREPLIFETIME(UMobaInventoryComponent, EquippedItems);
}

void UMobaInventoryComponent::OnRep_Wallet()
{
	OnEconomyChanged.Broadcast();
}
void UMobaInventoryComponent::OnRep_Inventory()
{
	OnInventoryChanged.Broadcast();
}

const UMobaEconomyConfig* UMobaInventoryComponent::Config() const
{
	const UWorld* World = GetWorld();
	const auto* GS = World ? World->GetGameState<AMobaGameState>() : nullptr;
	return GS && GS->MatchResult.Phase == EMobaMatchPhase::InProgress ? GS->Economy.Get() : nullptr;
}

void UMobaInventoryComponent::Award(int32 Gold, int32 Experience)
{
	auto* PS = Cast<AMobaPlayerState>(GetOwner());
	const auto* Rules = Config();
	if (!PS || !PS->HasAuthority() || !Rules || Gold < 0 || Experience < 0)
		return;
	auto* ASC = PS->GetAbilitySystemComponent();
	auto* Attr = PS->GetAttributeSet();
	if (!ASC || !Attr)
		return;
	Wallet.Gold += FMath::Min(MAX_int32 - Wallet.Gold, Gold);
	Wallet.Experience += FMath::Min(MAX_int32 - Wallet.Experience, Experience);
	const auto* Hero = GetWorld()->GetGameState<AMobaGameState>()->Hero(PS->SelectedHeroId);
	const auto* Curve = Hero ? Hero->LevelGrowthConfig.Get() : nullptr;
	auto Cost = [&] {
		return FMath::Max(1, (Curve ? Curve->FirstLevelCost : Rules->FirstLevelCost) +
		                         (Wallet.Level - 1) * (Curve ? Curve->LevelCostStep : Rules->LevelCostStep));
	};
	Wallet.NextLevelExp = Cost();
	while (Wallet.Level < 15 && Wallet.Experience >= Wallet.NextLevelExp)
	{
		const float Hp = Attr->GetMaxHealth(), Mp = Attr->GetMaxMana();
		const auto* GE = (Curve && Curve->GrowthEffect ? Curve->GrowthEffect : Rules->GrowthEffect).GetDefaultObject();
		if (!GE || !ASC->ApplyGameplayEffectToSelf(GE, 1, ASC->MakeEffectContext()).WasSuccessfullyApplied())
			break;
		if (!ASC->HasMatchingGameplayTag(MobaTags::State_Dead))
		{
			Attr->SetHealth(Attr->GetHealth() + Attr->GetMaxHealth() - Hp);
			Attr->SetMana(Attr->GetMana() + Attr->GetMaxMana() - Mp);
		}
		Wallet.Experience -= Wallet.NextLevelExp;
		++Wallet.Level;
		Wallet.NextLevelExp = Cost();
	}
	if (Wallet.Level == 15)
		Wallet.NextLevelExp = Wallet.Experience = 0;
	OnRep_Wallet();
}

bool UMobaInventoryComponent::CanTrade() const
{
	const auto* PS = Cast<AMobaPlayerState>(GetOwner());
	const auto* Rules = Config();
	if (bTrading || !PS || !PS->HasAuthority() || !PS->GetAbilitySystemComponent() || !PS->GetAttributeSet() || !Rules)
		return false;
	if (!Rules->bRequireFountainForShop)
		return true;
	for (TActorIterator<AMobaFountainRegenVolume> It(GetWorld()); It; ++It)
		if (It->ContainsAlly(*PS))
			return true;
	return false;
}

FMobaPurchasePreview UMobaInventoryComponent::PreviewPurchase(FName Id) const
{
	const auto Offer = MobaItemPricing::Quote(Config(), EquippedItems, Id);
	return {Offer.Cost, Offer.CanPurchase(Wallet.Gold)};
}

int32 UMobaInventoryComponent::EffectiveCost(FName Id) const
{
	return PreviewPurchase(Id).Cost;
}

bool UMobaInventoryComponent::CanPurchase(FName Id) const
{
	return PreviewPurchase(Id).bCanPurchase;
}

bool UMobaInventoryComponent::Purchase(FName Id)
{
	if (!CanTrade() || Handles.Num() != EquippedItems.Num())
		return false;
	const auto Offer = MobaItemPricing::Quote(Config(), EquippedItems, Id);
	if (!Offer.CanPurchase(Wallet.Gold))
		return false;
	const auto* GE = Offer.Item->ItemEffectClass.GetDefaultObject();
	if (!GE || GE->DurationPolicy != EGameplayEffectDurationType::Infinite ||
	    GE->GetStackingType() != EGameplayEffectStackingType::None)
		return false;
	TGuardValue<bool> Lock(bTrading, true);
	auto* ASC = CastChecked<AMobaPlayerState>(GetOwner())->GetAbilitySystemComponent();
	for (const int32 Index : Offer.Slots)
		if (!ASC->GetActiveGameplayEffect(Handles[Index]))
			return false;
	const auto Spec = ASC->MakeOutgoingSpec(Offer.Item->ItemEffectClass, 1, ASC->MakeEffectContext());
	if (!Spec.IsValid())
		return false;
	{
		// Keep the original items intact on GE rejection. Batch attribute notifications
		// so observers only see the final modifiers, never both sets at once.
		FScopedAggregatorOnDirtyBatch Batch;
		const auto Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
		if (!Handle.IsValid())
			return false;
		const int32 InsertAt = Offer.Slots.IsEmpty() ? EquippedItems.Num() : Offer.Slots[0];
		for (int32 I = Offer.Slots.Num() - 1; I >= 0; --I)
		{
			const int32 Index = Offer.Slots[I];
			ASC->RemoveActiveGameplayEffect(Handles[Index]);
			Handles.RemoveAt(Index);
			EquippedItems.RemoveAt(Index);
		}
		Handles.Insert(Handle, InsertAt);
		EquippedItems.Insert(Id, InsertAt);
		Wallet.Gold -= Offer.Cost;
	}
	OnRep_Inventory();
	OnRep_Wallet();
	return true;
}

void UMobaInventoryComponent::Sell(int32 Index)
{
	if (!CanTrade() || !EquippedItems.IsValidIndex(Index) || !Handles.IsValidIndex(Index))
		return;
	const auto* Item = Config()->Find(EquippedItems[Index]);
	if (!Item)
		return;
	TGuardValue<bool> Lock(bTrading, true);
	auto* PS = CastChecked<AMobaPlayerState>(GetOwner());
	if (!PS->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(Handles[Index]))
		return;
	// Removing an infinite modifier does not invoke PostGameplayEffectExecute.
	auto* Attr = PS->GetAttributeSet();
	if (Attr->GetHealth() > Attr->GetMaxHealth())
		Attr->SetHealth(Attr->GetMaxHealth());
	if (Attr->GetMana() > Attr->GetMaxMana())
		Attr->SetMana(Attr->GetMaxMana());
	Handles.RemoveAt(Index);
	EquippedItems.RemoveAt(Index);
	Wallet.Gold += FMath::Min(MAX_int32 - Wallet.Gold, Item->SellRefund());
	OnRep_Inventory();
	OnRep_Wallet();
}

const UMobaItemDefinition* UMobaInventoryComponent::Recommended() const
{
	const auto* PS = Cast<AMobaPlayerState>(GetOwner());
	const auto* Rules = Config();
	const auto* Hero = PS && Rules ? GetWorld()->GetGameState<AMobaGameState>()->Hero(PS->SelectedHeroId) : nullptr;
	return Hero ? MobaItemPricing::Recommend(*Rules, EquippedItems, Hero->RecommendedBoots) : nullptr;
}
