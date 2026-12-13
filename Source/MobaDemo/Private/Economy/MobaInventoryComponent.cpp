#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Economy/MobaRecovery.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "EngineUtils.h"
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

void UMobaInventoryComponent::Purchase(FName Id)
{
	if (!CanTrade() || EquippedItems.Num() >= 6)
		return;
	const auto* Item = Config()->Find(Id);
	if (!Item || Item->Cost <= 0 || Wallet.Gold < Item->Cost)
		return;
	const auto* GE = Item->ItemEffectClass.GetDefaultObject();
	if (!GE || GE->DurationPolicy != EGameplayEffectDurationType::Infinite ||
	    GE->GetStackingType() != EGameplayEffectStackingType::None)
		return;
	TGuardValue<bool> Lock(bTrading, true);
	auto* ASC = CastChecked<AMobaPlayerState>(GetOwner())->GetAbilitySystemComponent();
	const auto Spec = ASC->MakeOutgoingSpec(Item->ItemEffectClass, 1, ASC->MakeEffectContext());
	if (!Spec.IsValid())
		return;
	const auto Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	if (!Handle.IsValid())
		return;
	Handles.Add(Handle);
	EquippedItems.Add(Id);
	Wallet.Gold -= Item->Cost;
	OnRep_Inventory();
	OnRep_Wallet();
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
	if (!PS || !Rules || EquippedItems.Num() >= 6)
		return nullptr;
	static const TArray<FName> Fighter = {"Item_IronSword",  "Item_SwiftBoots",   "Item_ShadowBlade",
	                                      "Item_TitanPlate", "Item_VitalCrystal", "Item_ShadowBlade"};
	static const TArray<FName> Mage = {"Item_SpellBook",   "Item_SwiftBoots", "Item_ManaPendant",
	                                   "Item_ArcaneStaff", "Item_TitanPlate", "Item_ArcaneStaff"};
	TArray<FName> Missing = PS->SelectedHeroId == "LiuEr" ? Fighter : Mage;
	for (const auto& Equipped : EquippedItems)
		Missing.RemoveSingle(Equipped);
	return Missing.IsEmpty() ? nullptr : Rules->Find(Missing[0]);
}
