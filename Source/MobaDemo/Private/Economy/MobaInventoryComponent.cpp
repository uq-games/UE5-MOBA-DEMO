#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Economy/MobaRecovery.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "EngineUtils.h"
#include "GameplayEffectAggregator.h"
#include "Hero/MobaHeroDefinition.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"

const UMobaItemDefinition* UMobaEconomyConfig::Find(FName Id) const
{
	for (const auto& Item : Catalog)
		if (Item && Item->ItemId == Id && !Id.IsNone())
			return Item;
	return nullptr;
}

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
	auto* GS = GetWorld()->GetGameState<AMobaGameState>();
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
	if (bTrading || !PS || !PS->HasAuthority() || !PS->GetAbilitySystemComponent() || !PS->GetAttributeSet() ||
	    !Config())
		return false;
	if (!Config()->bRequireFountainForShop)
		return true;
	for (TActorIterator<AMobaFountainRegenVolume> It(GetWorld()); It; ++It)
		if (It->ContainsAlly(*PS))
			return true;
	return false;
}

struct UMobaInventoryComponent::FQuote
{
	// Borrowed from the active catalog for one synchronous call; never stored in the component.
	const UMobaItemDefinition* Item = nullptr;
	TArray<int32, TInlineAllocator<6>> Slots;
	int32 Cost = 0;
	bool bFits = false;
};

UMobaInventoryComponent::FQuote UMobaInventoryComponent::Quote(FName Id) const
{
	const auto* Rules = Config();
	const auto* Item = Rules ? Rules->Find(Id) : nullptr;
	if (!Item || Item->Cost <= 0)
		return {};

	FQuote Offer;
	Offer.Item = Item;
	Offer.Cost = Item->Cost;
	// Each recipe entry claims at most one distinct inventory instance.
	for (FName Part : Item->RecipeComponents)
	{
		const auto* Required = Rules->Find(Part);
		if (!Required || Required == Item || Required->Cost <= 0)
			return {};
		for (int32 Index = 0; Index < EquippedItems.Num(); ++Index)
		{
			if (EquippedItems[Index] == Part && !Offer.Slots.Contains(Index))
			{
				Offer.Slots.Add(Index);
				Offer.Cost = FMath::Max(0, Offer.Cost - Required->Cost);
				break;
			}
		}
	}
	Offer.Slots.Sort();
	Offer.bFits = EquippedItems.Num() - Offer.Slots.Num() < 6;
	return Offer;
}

int32 UMobaInventoryComponent::EffectiveCost(FName Id) const
{
	return Quote(Id).Cost;
}

bool UMobaInventoryComponent::CanPurchase(FName Id) const
{
	const auto Offer = Quote(Id);
	return Offer.bFits && Wallet.Gold >= Offer.Cost;
}

bool UMobaInventoryComponent::Purchase(FName Id)
{
	if (!CanTrade() || Handles.Num() != EquippedItems.Num())
		return false;
	const FQuote Offer = Quote(Id);
	if (!Offer.bFits || Wallet.Gold < Offer.Cost)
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
	Wallet.Gold += FMath::Min(MAX_int32 - Wallet.Gold,
	                          FMath::RoundToInt(Item->Cost * FMath::Clamp(Item->SellRefundRatio, 0.f, 1.f)));
	OnRep_Inventory();
	OnRep_Wallet();
}

const UMobaItemDefinition* UMobaInventoryComponent::Recommended() const
{
	const auto* PS = Cast<AMobaPlayerState>(GetOwner());
	const auto* Rules = Config();
	const auto* Hero = PS && Rules ? GetWorld()->GetGameState<AMobaGameState>()->Hero(PS->SelectedHeroId) : nullptr;
	const auto* Boots = Hero ? Rules->Find(Hero->RecommendedBoots) : nullptr;
	if (!Boots || Boots->RecipeComponents.Num() != 2)
		return nullptr;
	const FName Core = Boots->RecipeComponents[1];
	if (!EquippedItems.Contains(Boots->ItemId))
	{
		if (EquippedItems.Num() < 6)
			for (FName Part : {Core, Boots->RecipeComponents[0]})
				if (!EquippedItems.Contains(Part))
					return Rules->Find(Part);
		if (Quote(Boots->ItemId).bFits)
			return Boots;
	}
	if (EquippedItems.Num() >= 6)
		return nullptr;
	if (EquippedItems.Contains(Core) && !EquippedItems.Contains("Item_ClothArmor"))
		return Rules->Find("Item_ClothArmor");
	return Rules->Find(Core);
}
