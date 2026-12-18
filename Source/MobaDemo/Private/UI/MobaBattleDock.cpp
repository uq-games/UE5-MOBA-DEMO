#include "UI/MobaHUDWidget.h"
#include "AI/MobaNeutralCamp.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaPlayerController.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Hero/MobaHeroDefinition.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Border.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "MobaGameplayTags.h"

void UMobaHUDWidget::BuyRecommended()
{
	auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer());
	auto* Bag = OwnState.IsValid() ? OwnState->Inventory.Get() : nullptr;
	auto* Next = Bag ? Bag->Recommended() : nullptr;
	if (PC && PC->IsLocalController() && Next && Bag->CanPurchase(Next->ItemId))
		PC->Server_PurchaseItem(Next->ItemId);
}

void UMobaHUDWidget::Label9(FName Id, const FString& Value)
{
	if (auto* W = Cast<UTextBlock>(GetWidgetFromName(Id)); W && W->GetText().ToString() != Value)
		W->SetText(FText::FromString(Value));
}
void UMobaHUDWidget::Picture(FName Id, UTexture2D* Texture)
{
	if (auto* W = Cast<UImage>(GetWidgetFromName(Id)))
	{
		if (Texture && W->GetBrush().GetResourceObject() != Texture)
			W->SetBrushFromTexture(Texture);
		W->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

namespace
{
FString HotkeyForSlot(const FGameplayTag& Input)
{
	if (Input == MobaTags::Ability_Utility_Recall)
		return TEXT("T");
	if (Input == MobaTags::Ability_Utility_Recovery)
		return TEXT("D");
	return Input.ToString().Right(1);
}
}

void UMobaHUDWidget::DrawSkill(const FMobaSkillSlotViewState& View, const UMobaHeroDefinition& Def)
{
	auto* ASC = OwnASC.Get();
	auto* Info = Def.AbilityDisplayMap.Find(View.InputTag);
	if (!Info || !ASC)
		return;
	FString Key = HotkeyForSlot(View.InputTag);
	auto Id = [&](const TCHAR* Field) { return FName(*(FString(Field) + Key)); };
	Picture(Id(TEXT("Icon")), Info->Icon);
	bool Split = View.InputTag == MobaTags::Ability_Skill_Q &&
	             ASC->HasMatchingGameplayTag(MobaTags::State_Ability_MiladyQActive);
	const bool Empty = View.MaxCharges > 0 && View.CurrentCharges == 0;
	const bool CoolingNow = !Split && (View.bIsOnCooldown || Empty);
	const float Seconds = View.bIsOnCooldown ? View.CooldownRemaining : View.RechargeRemaining;
	const auto* Avatar = ASC->GetAvatarActor();
	const auto* Charges = Avatar ? Avatar->FindComponentByClass<UMobaAbilityCharges>() : nullptr;
	const float Span = View.bIsOnCooldown ? View.CooldownDuration : (Charges ? Charges->Period : 1.f);
	const bool Locked = ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun) ||
	                    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Airborne);
	const FName Face = Id(TEXT("Sweep"));
	if (auto* Art = Cast<UImage>(GetWidgetFromName(Face)))
		if (auto* MID = Art->GetDynamicMaterial())
		{
			MID->SetScalarParameterValue("Remaining",
			                             CoolingNow ? FMath::Clamp(Seconds / FMath::Max(.01f, Span), 0.f, 1.f) : 0.f);
			MID->SetScalarParameterValue("Blue", !Split && !View.bCanAffordCost ? 1.f : 0.f);
			MID->SetScalarParameterValue("Locked", Locked ? 1.f : 0.f);
			MID->SetScalarParameterValue("Inactive", !Split && !View.bIsReady && !CoolingNow ? 1.f : 0.f);
			if (CoolingNow)
				Cooling.Add(Face);
			else if (Cooling.Remove(Face))
				MID->SetScalarParameterValue("ReadyAt", GetWorld()->GetTimeSeconds());
		}
	if (auto* Frame = Cast<UBorder>(GetWidgetFromName(Id(TEXT("SkillFrame")))))
		Frame->SetBrushColor(Split ? FLinearColor(1, .55f, .05f) : FLinearColor(.52f, .37f, .16f));
	Label9(Id(TEXT("CD")), CoolingNow && Seconds > 0 ? FString::FromInt(FMath::CeilToInt(Seconds)) : FString());
}

void UMobaHUDWidget::RefreshDock()
{
	auto* PS = OwnState.Get();
	auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (!PS || !GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	const double Now = GS->GetServerWorldTimeSeconds();
	const double Local = GetWorld()->GetTimeSeconds();
	const int32 Time = FMath::Max(0, FMath::FloorToInt(Now - GS->BattleStart));
	Label9("MatchClock", FString::Printf(TEXT("%02d:%02d"), Time / 60, Time % 60));
	Label9("PersonalKills", FString::FromInt(PS->GetKills()));
	Label9("PersonalDeaths", FString::FromInt(PS->GetDeaths()));
	Label9("PersonalGold", FString::FromInt(PS->Inventory ? PS->Inventory->Wallet.Gold : 0));
	auto* Def = GS->Hero(PS->SelectedHeroId);
	if (!Def)
		return;
	if (TooltipHero != Def->HeroId)
	{
		TooltipHero = Def->HeroId;
		for (const auto& Pair : Def->AbilityDisplayMap)
		{
			const FString Key = HotkeyForSlot(Pair.Key);
			if (auto* Frame = GetWidgetFromName(*(TEXT("SkillFrame") + Key)))
			{
				Frame->SetVisibility(ESlateVisibility::Visible);
				Frame->SetToolTipText(FText::FromString(Key + TEXT("    ") + Pair.Value.Name.ToString() + TEXT("\n") +
				                                        Pair.Value.Description.ToString()));
			}
		}
	}
	Picture("HeroPortrait", Def->HeroPortrait);
	for (APlayerState* Player : GS->PlayerArray)
	{
		auto* Other = Cast<AMobaPlayerState>(Player);
		auto* Hero = Other ? GS->Hero(Other->SelectedHeroId) : nullptr;
		if (!Hero || !Other->GetAttributeSet())
			continue;

		for (int32 i = 0; i < 3; i++)
		{
			const bool Show = Feed.IsValidIndex(i) && Local < FeedExpiry[i];
			const bool Killer = Show && Feed[i] == Other->GetTeamTag();
			if (Show)
				Picture(*FString::Printf(TEXT("%s%d"), Killer ? TEXT("Killer") : TEXT("Victim"), i),
				        Hero->HeroPortrait);
			else
				for (auto* Prefix : {TEXT("Killer"), TEXT("Victim")})
					Picture(*FString::Printf(TEXT("%s%d"), Prefix, i), nullptr);
			Label9(*FString::Printf(TEXT("Defeat%d"), i), Show ? TEXT("×") : TEXT(""));
		}
	}
}

void UMobaHUDWidget::ShowScoreboard(bool Show)
{
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (auto* Panel = GetWidgetFromName("ScoreboardPanel"))
	{
		const bool Active = Show && GS && GS->MatchResult.Phase == EMobaMatchPhase::InProgress;
		Panel->SetVisibility(Active ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Active)
			UpdateScoreboard();
	}
}

void UMobaHUDWidget::UpdateScoreboard()
{
	const auto* Panel = GetWidgetFromName("ScoreboardPanel");
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (!Panel || !Panel->IsVisible() || !GS)
		return;
	for (const bool Blue : {true, false})
	{
		const auto Team = Blue ? MobaTags::Team_Blue.GetTag() : MobaTags::Team_Red.GetTag();
		const AMobaPlayerState* PS = nullptr;
		for (const APlayerState* State : GS->PlayerArray)
			if (const auto* Candidate = Cast<AMobaPlayerState>(State); Candidate && Candidate->GetTeamTag() == Team)
				PS = Candidate;
		const auto* Hero = PS ? GS->Hero(PS->SelectedHeroId) : nullptr;
		const auto* Bag = PS ? PS->Inventory.Get() : nullptr;
		const auto* Rules = Bag ? Bag->Config() : nullptr;
		const FString Prefix = Blue ? TEXT("BoardBlue") : TEXT("BoardRed");
		auto Id = [&](const FString& Field) { return FName(*(Prefix + Field)); };
		Picture(Id(TEXT("Portrait")), Hero ? Hero->HeroPortrait.Get() : nullptr);
		Label9(Id(TEXT("Name")),
		       Hero && Bag ? FString::Printf(TEXT("%s   Lv.%d"), *Hero->DisplayName.ToString(), Bag->Wallet.Level)
		                   : FString());
		Label9(Id(TEXT("KDA")), PS ? FString::Printf(TEXT("%d / %d"), PS->GetKills(), PS->GetDeaths()) : FString());
		Label9(Id(TEXT("CS")), PS ? FString::FromInt(PS->LastHits) : FString());
		// Net worth is current cash plus the catalog value of equipment still held.
		int32 Value = Bag ? Bag->Wallet.Gold : 0;
		for (int32 Index = 0; Index < 6; ++Index)
		{
			const auto* Item =
			    Rules && Bag->EquippedItems.IsValidIndex(Index) ? Rules->Find(Bag->EquippedItems[Index]) : nullptr;
			if (Item)
				Value += Item->Cost;
			Picture(Id(FString::Printf(TEXT("Item%d"), Index)), Item ? Item->Icon.Get() : nullptr);
		}
		Label9(Id(TEXT("Gold")), Bag ? FString::Printf(TEXT("%d"), Value) : FString());
	}
}
