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
	if (PC && PC->IsLocalController() && Next && Bag->Wallet.Gold >= Next->Cost)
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

void UMobaHUDWidget::DrawSkill(const FMobaSkillSlotViewState& View, const UMobaHeroDefinition& Def)
{
	auto* ASC = OwnASC.Get();
	auto* Info = Def.AbilityDisplayMap.Find(View.InputTag);
	if (!Info || !ASC)
		return;
	FString Key = View.InputTag == MobaTags::Ability_Utility_Recall ? TEXT("T") : View.InputTag.ToString().Right(1);
	auto Id = [&](const TCHAR* Field) { return FName(*(FString(Field) + Key)); };
	Picture(Id(TEXT("Icon")), Info->Icon);
	bool Split = View.InputTag == MobaTags::Ability_Skill_Q &&
	             ASC->HasMatchingGameplayTag(MobaTags::State_Ability_MiladyQActive);
	bool Dim = !Split && (View.bIsOnCooldown || (View.MaxCharges > 0 && View.CurrentCharges == 0) || !View.bIsReady);
	if (auto* Mask = GetWidgetFromName(Id(TEXT("Shade"))))
		Mask->SetRenderOpacity(Dim ? .72f : 0);
	if (auto* Frame = Cast<UBorder>(GetWidgetFromName(Id(TEXT("SkillFrame")))))
		Frame->SetBrushColor(Split ? FLinearColor(1, .65f, .07f) : FLinearColor(.47f, .34f, .17f));
	float Seconds = View.bIsOnCooldown ? View.CooldownRemaining : View.RechargeRemaining;
	const bool NoAnchor = View.InputTag == MobaTags::Ability_Skill_E && Def.HeroId == "Hainuo" &&
	                      !View.bIsOnCooldown && !View.bIsReady;
	const FName Cooldown = Id(TEXT("CD"));
	if (auto* W = Cast<UTextBlock>(GetWidgetFromName(Cooldown)))
	{
		auto* Original = CooldownStyles.Find(Cooldown);
		if ((Split || NoAnchor) && !Original)
		{
			auto Font = W->GetFont();
			CooldownStyles.Emplace(Cooldown, TPair<float, FSlateColor>(Font.Size, W->GetColorAndOpacity()));
			Font.Size = 12;
			W->SetFont(Font);
			W->SetColorAndOpacity(FSlateColor(Split ? FLinearColor(1, .76f, .18f)
			                                       : FLinearColor(.68f, .80f, .90f, .94f)));
			W->SetRenderTranslation(FVector2D(0, 9));
		}
		else if (!Split && !NoAnchor && Original)
		{
			auto Font = W->GetFont();
			Font.Size = Original->Key;
			W->SetFont(Font);
			W->SetColorAndOpacity(Original->Value);
			W->SetRenderTranslation(FVector2D::ZeroVector);
			CooldownStyles.Remove(Cooldown);
		}
	}
	Label9(Cooldown,
	       Split ? TEXT("分裂")
	             : (NoAnchor ? TEXT("无锚点")
	                         : ((View.bIsOnCooldown || (View.MaxCharges > 0 && View.CurrentCharges == 0))
	                                ? FString::Printf(TEXT("%.1f"), Seconds)
	                                : FString())));
	Label9(Id(TEXT("Stock")), View.MaxCharges ? FString::FromInt(View.CurrentCharges) : FString());
	auto* Skill = ASC->GetAbilityByInputTag(View.InputTag);
	float Cost = Skill ? Skill->ManaBase + Skill->ManaPerRank * (Skill->Rank(ASC) - 1) : 0;
	Label9(Id(TEXT("MP")), Cost > 0 && !Split ? FString::FromInt(FMath::RoundToInt(Cost)) : FString());
	if (auto* W = Cast<UTextBlock>(GetWidgetFromName(Id(TEXT("MP")))))
		W->SetColorAndOpacity(FSlateColor(!View.bCanAffordCost && FMath::Sin(GetWorld()->GetTimeSeconds() * 9) > 0
		                                      ? FLinearColor(1, .13f, .17f)
											  : FLinearColor(.46f, .87f, 1)));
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
	// One champion per side. There is no second allied player to award assists to.
	Label9("StatsLine", FString::Printf(TEXT("K / D / A     %d / %d / 0       CS   %d"), PS->GetKills(),
	                                    PS->GetDeaths(), PS->LastHits));
	int32 Crab = 0, Elite = 0;
	for (TActorIterator<AMobaNeutralCampSpawner> It(GetWorld()); It; ++It)
	{
		if (!It->CreepClass)
			continue;
		auto& Left = It->CreepClass->GetName().Contains("Elite") ? Elite : Crab;
		Left = FMath::Max(0, FMath::CeilToInt(It->NextSpawnTime - Now));
	}
	auto Camp = [](int32 Left) { return Left > 0 ? FString::Printf(TEXT("%02ds"), Left) : FString(TEXT("已刷新")); };
	Label9("JungleClock", FString::Printf(TEXT("河蟹   %s      魔眼   %s"), *Camp(Crab), *Camp(Elite)));
	auto* Def = GS->Hero(PS->SelectedHeroId);
	if (!Def)
		return;
	if (TooltipHero != Def->HeroId)
	{
		TooltipHero = Def->HeroId;
		for (const auto& Pair : Def->AbilityDisplayMap)
		{
			const FString Key = Pair.Key == MobaTags::Ability_Utility_Recall ? TEXT("T") : Pair.Key.ToString().Right(1);
			if (auto* Frame = GetWidgetFromName(*(TEXT("SkillFrame") + Key)))
			{
				Frame->SetVisibility(ESlateVisibility::Visible);
				Frame->SetToolTipText(FText::FromString(Key + TEXT("    ") + Pair.Value.Name.ToString() +
				                                       TEXT("\n") + Pair.Value.Description.ToString()));
			}
		}
	}
	Picture("HeroPortrait", Def->HeroPortrait);
	auto* Stats = PS->GetAttributeSet();
	for (int32 i = 0; i < 6; i++)
	{
		if (auto* Pip = Cast<UProgressBar>(GetWidgetFromName(*FString::Printf(TEXT("Energy%d"), i))))
		{
			Pip->SetVisibility(Def->HeroId == "LiuEr" ? ESlateVisibility::HitTestInvisible
			                                          : ESlateVisibility::Collapsed);
			if (Stats)
				Pip->SetPercent(FMath::Clamp(Stats->GetEnergy() / 10 - i, 0.f, 1.f));
		}
	}
	for (APlayerState* Player : GS->PlayerArray)
	{
		auto* Other = Cast<AMobaPlayerState>(Player);
		auto* Hero = Other ? GS->Hero(Other->SelectedHeroId) : nullptr;
		if (!Hero || !Other->GetAttributeSet())
			continue;
		const bool Blue = Other->GetTeamTag() == MobaTags::Team_Blue;
		const auto* Vitals = Other->GetAttributeSet();
		int32 Dead = FMath::CeilToInt(Other->GetRespawnEndTime() - Now);
		const FName Face = Blue ? "BlueFace" : "RedFace";
		Picture(Face, Hero->HeroPortrait);
		if (auto* Icon = GetWidgetFromName(Face))
			Icon->SetIsEnabled(Dead <= 0);
		Label9(Blue ? "BlueTimer" : "RedTimer", Dead > 0 ? FString::FromInt(Dead) : FString());
		if (auto* Meter = Cast<UProgressBar>(GetWidgetFromName(Blue ? "BlueHealth" : "RedHealth")))
			Meter->SetPercent(Vitals->GetHealth() / FMath::Max(Vitals->GetMaxHealth(), 1.f));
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
			Label9(*FString::Printf(TEXT("Defeat%d"), i), Show ? TEXT("击败") : TEXT(""));
		}
	}
	const float Alpha = FMath::Clamp(float(NewsDeadline - Local) * 3, 0.f, 1.f);
	if (BattleNews)
		BattleNews->SetRenderOpacity(Alpha);
	if (auto* Banner = GetWidgetFromName("NewsFrame"))
		Banner->SetRenderOpacity(Alpha);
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
		Label9(Id(TEXT("Name")), Hero && Bag ? FString::Printf(TEXT("%s   Lv.%d"), *Hero->DisplayName.ToString(),
		                                                     Bag->Wallet.Level) : FString());
		Label9(Id(TEXT("KDA")), PS ? FString::Printf(TEXT("%d / %d / 0"), PS->GetKills(), PS->GetDeaths()) : FString());
		Label9(Id(TEXT("CS")), PS ? FString::FromInt(PS->LastHits) : FString());
		// Net worth is current cash plus the catalog value of equipment still held.
		int32 Value = Bag ? Bag->Wallet.Gold : 0;
		for (int32 Index = 0; Index < 6; ++Index)
		{
			const auto* Item = Rules && Bag->EquippedItems.IsValidIndex(Index) ? Rules->Find(Bag->EquippedItems[Index]) : nullptr;
			if (Item)
				Value += Item->Cost;
			Picture(Id(FString::Printf(TEXT("Item%d"), Index)), Item ? Item->Icon.Get() : nullptr);
		}
		Label9(Id(TEXT("Gold")), Bag ? FString::Printf(TEXT("%d G"), Value) : FString());
	}
}
