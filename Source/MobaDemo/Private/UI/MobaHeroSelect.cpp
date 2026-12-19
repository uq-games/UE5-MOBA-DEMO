#include "UI/MobaHUDWidget.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "Hero/MobaHeroDefinition.h"
#include "Character/MobaHeroCharacter.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "MobaGameplayTags.h"
#include "EngineUtils.h"
#include "Character/MobaSummonCharacter.h"
#include "AbilitySystem/MobaAbilityCharges.h"

namespace
{
FString SelectionName(const UMobaHeroDefinition& Hero)
{
	static const TMap<FName, FString> Names = {
	    {TEXT("LiuEr"), TEXT("猴子")}, {TEXT("Hainuo"), TEXT("法师")}, {TEXT("Milady"), TEXT("机械师")}};
	if (const FString* Name = Names.Find(Hero.HeroId))
		return *Name;
	return Hero.DisplayName.ToString();
}
}

void UMobaHUDWidget::SelectIndex(int32 Index)
{
	auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer());
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (PC && GS && GS->HeroCatalog.IsValidIndex(Index) && GS->HeroCatalog[Index])
	{
		PC->PlayLocalEffect(GS->HeroCatalog[Index]->SelectSound);
		PC->Server_SelectHero(GS->HeroCatalog[Index]->HeroId);
	}
}
void UMobaHUDWidget::SelectFirst()
{
	SelectIndex(0);
}
void UMobaHUDWidget::SelectSecond()
{
	SelectIndex(1);
}
void UMobaHUDWidget::SelectThird()
{
	SelectIndex(2);
}
void UMobaHUDWidget::LockHero()
{
	if (auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer()))
	{
		if (const auto* Def = PC->LocalHeroDefinition())
			PC->PlayLocalEffect(Def->LockSound);
		PC->Server_LockInHero();
	}
}
void UMobaHUDWidget::RefreshSelection()
{
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	auto* Panel = GetWidgetFromName(TEXT("HeroSelectPanel"));
	auto* PS = OwnState.Get();
	if (!GS || !PS || !Panel)
		return;
	if (GS->MatchResult.Phase != EMobaMatchPhase::HeroSelect)
	{
		if (Panel->GetVisibility() != ESlateVisibility::Collapsed)
		{
			Panel->SetVisibility(ESlateVisibility::Collapsed);
			if (SkillCooldown)
				SkillCooldown->SetVisibility(ESlateVisibility::Collapsed);
			RefreshEconomy();
		}
		return;
	}
	Panel->SetVisibility(ESlateVisibility::Visible);
	int32 Time = FMath::Max(0, FMath::CeilToInt(GS->HeroSelectEndTime - GS->GetServerWorldTimeSeconds()));
	if (auto* SoloEntry = GetWidgetFromName("SoloButton"))
		SoloEntry->SetIsEnabled(GS->PlayerArray.Num() == 1);
	bool bOpponent = false;
	for (const auto& Player : GS->PlayerArray)
		if (auto* Other = Cast<AMobaPlayerState>(Player); Other && Other != PS)
			bOpponent = Other->bHeroLockedIn;
	Label9("SelectClock", FString::Printf(TEXT("%s方    /    %02d 秒    /    对手%s"),
	                                      PS->GetTeamTag() == MobaTags::Team_Blue ? TEXT("蓝") : TEXT("红"), Time,
	                                      bOpponent ? TEXT("已锁定") : TEXT("选择中")));
	static const FName Titles[] = {TEXT("Title0"), TEXT("Title1"), TEXT("Title2")};
	int32 N = GS->HeroCatalog.Num();
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Titles)); I++)
	{
		auto* Button = Cast<UButton>(GetWidgetFromName(FName(*FString::Printf(TEXT("Hero%d"), I))));
		if (!Button)
			continue;
		const auto* Def = I < N ? GS->HeroCatalog[I].Get() : nullptr;
		Button->SetVisibility(Def ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!Def)
			continue;
		Label9(Titles[I], SelectionName(*Def));
		Button->SetIsEnabled(!PS->bHeroLockedIn);
		Button->SetRenderTranslation(FVector2D((3 - N) * 145, 0));
		Button->SetBackgroundColor(FLinearColor::Transparent);
		if (auto* Rim = GetWidgetFromName(*FString::Printf(TEXT("Focus%d"), I)))
			Rim->SetRenderOpacity(Def->HeroId == PS->SelectedHeroId ? 1.f : .52f);
	}
	const auto* Def = GS->Hero(PS->SelectedHeroId);
	if (auto* Lock = Cast<UButton>(GetWidgetFromName(TEXT("LockHeroButton"))))
		Lock->SetIsEnabled(Def && !PS->bHeroLockedIn);
	Label9("LockLabel", PS->bHeroLockedIn ? TEXT("已锁定") : TEXT("锁定英雄"));
	// Preview the first card until a player makes a choice. Only a replicated selection can be locked.
	const auto* Preview = Def ? Def : (N ? GS->HeroCatalog[0].Get() : nullptr);
	if (!Preview)
		return;
	const FString Passive = Preview->PassiveDescription.ToString();
	Label9("PassiveDetails", SelectionName(*Preview) + TEXT("    /    被动    ") + Passive);
	FString Details;
	for (const FGameplayTag& Key : MobaTags::SkillInputs())
		if (const auto* Info = Preview->AbilityDisplayMap.Find(Key))
		{
			if (!Details.IsEmpty())
				Details += TEXT("\n");
			Details += Key.ToString().Right(1) + TEXT("    ") + Info->Name.ToString() + TEXT("    ") +
			           Info->Description.ToString();
		}
	Label9("HeroDetails", Details);
}

void UMobaHUDWidget::RefreshPassive(const UMobaHeroDefinition& Definition, const UMobaAbilitySystemComponent& ASC)
{
	FGameplayTag State;
	int32 Count = 0;
	auto* Avatar = ASC.GetAvatarActor();
	const bool bForm = Definition.Gauge == EMobaHeroGauge::Form;
	const auto* Stock = Avatar ? Avatar->FindComponentByClass<UMobaAbilityCharges>() : nullptr;
	const bool Energy = Definition.Gauge == EMobaHeroGauge::Energy;
	auto Layer = [this](FName Id, bool Show) -> UMaterialInstanceDynamic* {
		auto* Art = Cast<UImage>(GetWidgetFromName(Id));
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
		if (bLastMelee != Melee)
			BadgePulse = .3f;
		bLastMelee = Melee;
		Logo->SetScalarParameterValue("Melee", Melee ? 1 : 0);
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
	if (auto* Lamps = Layer("ChargeLamps", Stock && Definition.Gauge == EMobaHeroGauge::Charges))
	{
		const auto* GS = GetWorld()->GetGameState();
		const float Left = GS ? Stock->State.NextCharge - GS->GetServerWorldTimeSeconds() : 0;
		const float Fraction = Left > 0 ? 1 - FMath::Clamp(Left / FMath::Max(.1f, Stock->Period), 0.f, 1.f) : 0;
		Lamps->SetScalarParameterValue("Stock", Stock->State.Current + Fraction);
		State = MobaTags::State_Ability_MiladyQActive;
		for (TActorIterator<AMobaSummonCharacter> It(Avatar->GetWorld()); It; ++It)
			if (It->SummonerActor.Get() == Avatar && !It->IsDead())
				++Count;
	}
	OnHeroPassiveOrFormUpdated(Definition.HeroId, State, Count);
}
