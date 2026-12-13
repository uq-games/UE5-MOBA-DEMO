#include "UI/MobaHUDWidget.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "Hero/MobaHeroDefinition.h"
#include "Hero/MobaHainuo.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "MobaGameplayTags.h"

void UMobaHUDWidget::SelectIndex(int32 Index)
{
	auto *PC = Cast<AMobaPlayerController>(GetOwningPlayer());
	const auto *GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (PC && GS && GS->HeroCatalog.IsValidIndex(Index) && GS->HeroCatalog[Index])
		PC->Server_SelectHero(GS->HeroCatalog[Index]->HeroId);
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
	if (auto *PC = Cast<AMobaPlayerController>(GetOwningPlayer()))
		PC->Server_LockInHero();
}
void UMobaHUDWidget::RefreshSelection()
{
	const auto *GS = Cast<AMobaGameState>(BoundGameState.Get());
	auto *Panel = GetWidgetFromName(TEXT("HeroSelectPanel"));
	auto *PS = OwnState.Get();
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
	auto Label = [this](FName Id, const FString &Value) {
		if (auto *Text = Cast<UTextBlock>(GetWidgetFromName(Id)))
			Text->SetText(FText::FromString(Value));
	};
	int32 Time = FMath::Max(0, FMath::CeilToInt(GS->HeroSelectEndTime - GS->GetServerWorldTimeSeconds()));
	bool bOpponent = false;
	for (const auto &Player : GS->PlayerArray)
		if (auto *Other = Cast<AMobaPlayerState>(Player); Other && Other != PS)
			bOpponent = Other->bHeroLockedIn;
	Label("SelectClock", FString::Printf(TEXT("%s方    /    %02d 秒    /    对手%s"),
										 PS->GetTeamTag() == MobaTags::Team_Blue ? TEXT("蓝") : TEXT("红"), Time,
										 bOpponent ? TEXT("已锁定") : TEXT("选择中")));
	int32 N = GS->HeroCatalog.Num();
	for (int32 I = 0; I < 3; I++)
	{
		auto *Button = Cast<UButton>(GetWidgetFromName(FName(*FString::Printf(TEXT("Hero%d"), I))));
		if (!Button)
			continue;
		const auto *Def = I < N ? GS->HeroCatalog[I].Get() : nullptr;
		Button->SetVisibility(Def ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!Def)
			continue;
		Button->SetIsEnabled(!PS->bHeroLockedIn);
		Button->SetRenderTranslation(FVector2D((3 - N) * 145, 0));
		Button->SetBackgroundColor(Def->HeroId == PS->SelectedHeroId ? FLinearColor(.62f, .36f, .1f)
																	 : FLinearColor(.06f, .17f, .25f));
		Label(FName(*FString::Printf(TEXT("HeroName%d"), I)),
			  Def->DisplayName.ToString() + TEXT("\n") + Def->RoleTitle.ToString());
	}
	const auto *Def = GS->Hero(PS->SelectedHeroId);
	if (auto *Lock = Cast<UButton>(GetWidgetFromName(TEXT("LockHeroButton"))))
		Lock->SetIsEnabled(Def && !PS->bHeroLockedIn);
	Label("LockLabel", PS->bHeroLockedIn ? TEXT("已锁定") : TEXT("锁定英雄"));
	FString Details;
	if (Def)
		for (const auto &Key : TrackedSkillInputTags)
			if (auto *Info = Def->AbilityDisplayMap.Find(Key))
				Details += Key.ToString().Right(1) + TEXT("    ") + Info->Name.ToString() + TEXT("    ") +
						   Info->Description.ToString() + TEXT("\n");
	Label("HeroDetails", Def ? Details : TEXT("选择一位英雄查看技能"));
}

void UMobaHUDWidget::RefreshPassive(const UMobaHeroDefinition &Definition, const UMobaAbilitySystemComponent &ASC)
{
	FGameplayTag State;
	FString Label;
	if (Definition.HeroId == "LiuEr")
	{
		if (ASC.HasMatchingGameplayTag(MobaTags::State_Buff_LiuErEnhancedAttack))
		{
			State = MobaTags::State_Buff_LiuErEnhancedAttack;
			Label = TEXT("心魔棍势  ·  强化普攻");
		}
		if (ASC.HasMatchingGameplayTag(MobaTags::State_Buff_LiuErCounter))
			Label += TEXT("    反击疾行");
	}
	if (Definition.HeroId == "Hainuo")
	{
		const bool bMelee = ASC.HasMatchingGameplayTag(MobaTags::State_Form_Melee);
		State = bMelee ? MobaTags::State_Form_Melee : MobaTags::State_Form_Ranged;
		Label = bMelee ? TEXT("近战  ·  环扫") : TEXT("远程  ·  追芒");
		auto *Hero = Cast<AMobaHainuo>(ASC.GetAvatarActor());
		Label += ASC.HasMatchingGameplayTag(MobaTags::State_Combat_Untargetable) ? TEXT("    正在回溯")
				 : Hero && Hero->CanRecall()									 ? TEXT("    锚点已记录")
																				 : TEXT("    无锚点");
	}
	if (Definition.HeroId == "Milady")
	{
		State = MobaTags::State_Ability_MiladyQActive;
		if (ASC.HasMatchingGameplayTag(State))
			Label = TEXT("空中支援  ·  再按 Q 分裂");
	}
	const int32 Shield = FMath::RoundToInt(ASC.GetNumericAttribute(UMobaAttributeSet::GetShieldAttribute()));
	if (Shield > 0)
		Label += FString::Printf(TEXT("    护盾 %d"), Shield);
	if (auto *Text = Cast<UTextBlock>(GetWidgetFromName("PassiveLabel")))
		Text->SetText(FText::FromString(Label));
	OnHeroPassiveOrFormUpdated(Definition.HeroId, State, State.IsValid() ? ASC.GetTagCount(State) : 0);
}
