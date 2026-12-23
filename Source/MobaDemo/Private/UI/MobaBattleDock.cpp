#include "UI/MobaHUDWidget.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Hero/MobaHeroDefinition.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "MobaGameplayTags.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Character/MobaHeroCharacter.h"
#include "Character/MobaSummonCharacter.h"
#include "UI/MobaSkillBarView.h"
#include "Vision/MobaVision.h"

void UMobaHUDWidget::SetLabel(FName Id, const FString& Value)
{
	if (auto* W = Cast<UTextBlock>(FindPart(Id)); W && W->GetText().ToString() != Value)
		W->SetText(FText::FromString(Value));
}
void UMobaHUDWidget::SetPicture(FName Id, UTexture2D* Texture)
{
	if (auto* W = Cast<UImage>(FindPart(Id)))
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

void UMobaHUDWidget::RefreshSkills()
{
	const auto* Player = OwnState.Get();
	const auto* GameState = BoundGameState.Get();
	const bool bRespawning = Player && GameState && Player->GetRespawnEndTime() > 0.;
	const auto* ASC = OwnASC.Get();
	const auto* Match = Cast<AMobaGameState>(GameState);
	const auto* Def = Match && Player ? Match->Hero(Player->SelectedHeroId) : nullptr;
	if (Def && ASC)
		RefreshPassive(*Def, *ASC);
	for (const auto& SlotState : MobaSkillBarView::Read(ASC, GameState, bRespawning, TrackedSkillInputTags))
	{
		if (Def && ASC)
			DrawSkill(SlotState, *Def);
		OnSkillSlotUpdated(SlotState);
	}
}

void UMobaHUDWidget::RefreshPassive(const UMobaHeroDefinition& Definition, const UMobaAbilitySystemComponent& ASC)
{
	FGameplayTag State;
	int32 Count = 0;
	auto* Avatar = ASC.GetAvatarActor();
	const bool bForm = Definition.Gauge == EMobaHeroGauge::Form;
	const auto* Stock = Avatar && Definition.Gauge == EMobaHeroGauge::Charges
	                        ? Avatar->FindComponentByClass<UMobaAbilityCharges>()
	                        : nullptr;
	const bool Energy = Definition.Gauge == EMobaHeroGauge::Energy;
	auto Layer = [this](FName Id, bool Show) -> UMaterialInstanceDynamic* {
		auto* Art = Cast<UImage>(FindPart(Id));
		if (!Art)
			return nullptr;
		Art->SetVisibility(Show ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		return Show ? Art->GetDynamicMaterial() : nullptr;
	};
	if (auto* Bar = Layer("HeartGauge", Energy))
	{
		Count = FMath::RoundToInt(ASC.GetNumericAttribute(UMobaAttributeSet::GetEnergyAttribute()));
		const bool Ready = ASC.HasMatchingGameplayTag(MobaTags::State_Buff_LiuErEnhancedAttack);
		if (Ready)
			State = MobaTags::State_Buff_LiuErEnhancedAttack;
		Bar->SetScalarParameterValue("Power", Count / 60.f);
		Bar->SetScalarParameterValue("Ready", Ready ? 1 : 0);
	}
	if (auto* Logo = Layer("FormLogo", bForm))
	{
		const bool Melee = ASC.HasMatchingGameplayTag(MobaTags::State_Form_Melee);
		FormTransition.SetForm(Logo, Melee);
		State = Melee ? MobaTags::State_Form_Melee : MobaTags::State_Form_Ranged;
		Count = Melee ? 1 : 0;
	}
	if (auto* Ring = Layer("AnchorDial", bForm))
	{
		FVector Point;
		float Remaining = 0.f;
		if (const auto* Hero = Cast<AMobaHeroCharacter>(Avatar))
			Hero->GetRetreatPoint(Point, &Remaining);
		Ring->SetScalarParameterValue("Fraction", Remaining);
	}
	if (auto* Lamps = Layer("ChargeLamps", Stock != nullptr))
	{
		const auto* GS = GetWorld()->GetGameState();
		const float Left = GS ? Stock->State.NextCharge - GS->GetServerWorldTimeSeconds() : 0;
		const float Fraction = Left > 0 ? 1 - FMath::Clamp(Left / FMath::Max(.1f, Stock->Period), 0.f, 1.f) : 0;
		Lamps->SetScalarParameterValue("Stock", Stock->State.Current + Fraction);
		State = MobaTags::State_Ability_MiladyQActive;
		// The summon manager tracks authority only. Count the replicas in this client's vision registry.
		if (const auto* Sight = Avatar->GetWorld()->GetSubsystem<UMobaVisionSubsystem>())
		{
			for (const auto& Weak : Sight->Units)
			{
				const auto* Vision = Weak.Get();
				const auto* Summon = Vision ? Cast<AMobaSummonCharacter>(Vision->GetOwner()) : nullptr;
				if (IsValid(Summon) && Summon->SummonerActor.Get() == Avatar && !Summon->IsDead())
					++Count;
			}
		}
	}
	OnHeroPassiveOrFormUpdated(Definition.HeroId, State, Count);
}

void UMobaHUDWidget::DrawSkill(const FMobaSkillSlotViewState& View, const UMobaHeroDefinition& Def)
{
	const auto* Info = Def.AbilityDisplayMap.Find(View.InputTag);
	if (!Info)
		return;
	auto& PartsForSlot = SkillParts.FindOrAdd(View.InputTag);
	if (PartsForSlot.Icon.IsNone())
	{
		const FString Key = HotkeyForSlot(View.InputTag);
		const auto Id = [&Key](const TCHAR* Field) { return FName(*(FString(Field) + Key)); };
		PartsForSlot = {Id(TEXT("Icon")), Id(TEXT("Sweep")), Id(TEXT("SkillFrame")), Id(TEXT("CD"))};
	}
	SetPicture(PartsForSlot.Icon, Info->Icon);
	const bool Split = View.bRecast;
	const bool Empty = View.MaxCharges > 0 && View.CurrentCharges == 0;
	const bool CoolingNow = !Split && (View.bIsOnCooldown || Empty);
	const float Seconds = View.bIsOnCooldown ? View.CooldownRemaining : View.RechargeRemaining;
	const float Span = View.bIsOnCooldown ? View.CooldownDuration : View.RechargePeriod;
	if (auto* Art = Cast<UImage>(FindPart(PartsForSlot.Sweep)))
		if (auto* MID = Art->GetDynamicMaterial())
		{
			MID->SetScalarParameterValue("Remaining",
			                             CoolingNow ? FMath::Clamp(Seconds / FMath::Max(.01f, Span), 0.f, 1.f) : 0.f);
			MID->SetScalarParameterValue("Blue", !Split && !View.bCanAffordCost ? 1.f : 0.f);
			MID->SetScalarParameterValue("Locked", View.bControlled ? 1.f : 0.f);
			MID->SetScalarParameterValue("Inactive", !Split && !View.bIsReady && !CoolingNow ? 1.f : 0.f);
			if (!CoolingNow && PartsForSlot.bCooling)
				MID->SetScalarParameterValue("ReadyAt", GetWorld()->GetTimeSeconds());
			PartsForSlot.bCooling = CoolingNow;
		}
	if (auto* Frame = Cast<UBorder>(FindPart(PartsForSlot.Frame)))
		Frame->SetBrushColor(Split ? FLinearColor(1, .55f, .05f) : FLinearColor(.52f, .37f, .16f));
	SetLabel(PartsForSlot.Counter,
	         CoolingNow && Seconds > 0 ? FString::FromInt(FMath::CeilToInt(Seconds)) : FString());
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
	if (LastClockSecond != Time)
	{
		LastClockSecond = Time;
		SetLabel("MatchClock", FString::Printf(TEXT("%02d:%02d"), Time / 60, Time % 60));
	}
	auto* Def = GS->Hero(PS->SelectedHeroId);
	if (!Def)
		return;
	if (TooltipHero != Def->HeroId)
	{
		TooltipHero = Def->HeroId;
		SetPicture("HeroPortrait", Def->HeroPortrait);
		for (const auto& Pair : Def->AbilityDisplayMap)
		{
			const FString Key = HotkeyForSlot(Pair.Key);
			if (auto* Frame = FindPart(*(TEXT("SkillFrame") + Key)))
			{
				Frame->SetVisibility(ESlateVisibility::Visible);
				Frame->SetToolTipText(FText::FromString(Key + TEXT("    ") + Pair.Value.Name.ToString() + TEXT("\n") +
				                                        Pair.Value.Description.ToString()));
			}
		}
	}
	if (!Feed.IsEmpty() && Feed.Last().Expires <= Local)
	{
		Feed.RemoveAll([Local](const FKillEntry& Entry) { return Entry.Expires <= Local; });
		RefreshKillFeed();
	}
}

void UMobaHUDWidget::RefreshKillFeed()
{
	const auto* Match = Cast<AMobaGameState>(BoundGameState.Get());
	UTexture2D* Blue = nullptr;
	UTexture2D* Red = nullptr;
	for (const auto& Weak : ScorePlayers)
	{
		const auto* Player = Weak.Get();
		const auto* Def = Player && Match ? Match->Hero(Player->SelectedHeroId) : nullptr;
		if (Def && Player->GetTeamTag() == MobaTags::Team_Blue)
			Blue = Def->HeroPortrait;
		else if (Def && Player->GetTeamTag() == MobaTags::Team_Red)
			Red = Def->HeroPortrait;
	}
	for (int32 Index = 0; Index < KillFeedSize; ++Index)
	{
		const bool bActive = Feed.IsValidIndex(Index);
		const bool bBlueKill = bActive && Feed[Index].Team == MobaTags::Team_Blue;
		SetPicture(*FString::Printf(TEXT("Killer%d"), Index), bActive ? (bBlueKill ? Blue : Red) : nullptr);
		SetPicture(*FString::Printf(TEXT("Victim%d"), Index), bActive ? (bBlueKill ? Red : Blue) : nullptr);
		SetLabel(*FString::Printf(TEXT("Defeat%d"), Index), bActive ? TEXT("×") : TEXT(""));
	}
}

void UMobaHUDWidget::ShowScoreboard(bool Show)
{
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (auto* Panel = FindPart("ScoreboardPanel"))
	{
		const bool Active = Show && GS && GS->MatchResult.Phase == EMobaMatchPhase::InProgress;
		Panel->SetVisibility(Active ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Active)
			UpdateScoreboard();
	}
}

void UMobaHUDWidget::UpdateScoreboard()
{
	const auto* Panel = FindPart("ScoreboardPanel");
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
		SetPicture(Id(TEXT("Portrait")), Hero ? Hero->HeroPortrait.Get() : nullptr);
		SetLabel(Id(TEXT("Name")),
		       Hero && Bag ? FString::Printf(TEXT("%s   Lv.%d"), *Hero->DisplayName.ToString(), Bag->Wallet.Level)
		                   : FString());
		SetLabel(Id(TEXT("KDA")), PS ? FString::Printf(TEXT("%d / %d"), PS->GetKills(), PS->GetDeaths()) : FString());
		SetLabel(Id(TEXT("CS")), PS ? FString::FromInt(PS->LastHits) : FString());
		// Net worth is current cash plus the catalog value of equipment still held.
		int32 Value = Bag ? Bag->Wallet.Gold : 0;
		for (int32 Index = 0; Index < UMobaInventoryComponent::SlotCount; ++Index)
		{
			const auto* Item =
			    Rules && Bag->EquippedItems.IsValidIndex(Index) ? Rules->Find(Bag->EquippedItems[Index]) : nullptr;
			if (Item)
				Value += Item->Cost;
			SetPicture(Id(FString::Printf(TEXT("Item%d"), Index)), Item ? Item->Icon.Get() : nullptr);
		}
		SetLabel(Id(TEXT("Gold")), Bag ? FString::Printf(TEXT("%d"), Value) : FString());
	}
}
