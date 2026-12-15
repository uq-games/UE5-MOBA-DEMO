#include "UI/MobaHUDWidget.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "Hero/MobaHeroDefinition.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "MobaGameplayTags.h"
#include "EngineUtils.h"
#include "Character/MobaSummonCharacter.h"
#include "AbilitySystem/MobaAbilityCharges.h"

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
	auto Label = [this](FName Id, const FString& Value) {
		if (auto* Text = Cast<UTextBlock>(GetWidgetFromName(Id)))
			Text->SetText(FText::FromString(Value));
	};
	int32 Time = FMath::Max(0, FMath::CeilToInt(GS->HeroSelectEndTime - GS->GetServerWorldTimeSeconds()));
	if (auto* SoloEntry = GetWidgetFromName("SoloButton"))
		SoloEntry->SetIsEnabled(GS->PlayerArray.Num() == 1);
	bool bOpponent = false;
	for (const auto& Player : GS->PlayerArray)
		if (auto* Other = Cast<AMobaPlayerState>(Player); Other && Other != PS)
			bOpponent = Other->bHeroLockedIn;
	Label("SelectClock", FString::Printf(TEXT("%s方    /    %02d 秒    /    对手%s"),
	                                     PS->GetTeamTag() == MobaTags::Team_Blue ? TEXT("蓝") : TEXT("红"), Time,
	                                     bOpponent ? TEXT("已锁定") : TEXT("选择中")));
	int32 N = GS->HeroCatalog.Num();
	for (int32 I = 0; I < 3; I++)
	{
		auto* Button = Cast<UButton>(GetWidgetFromName(FName(*FString::Printf(TEXT("Hero%d"), I))));
		if (!Button)
			continue;
		const auto* Def = I < N ? GS->HeroCatalog[I].Get() : nullptr;
		Button->SetVisibility(Def ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!Def)
			continue;
		Button->SetIsEnabled(!PS->bHeroLockedIn);
		Button->SetRenderTranslation(FVector2D((3 - N) * 145, 0));
		Button->SetBackgroundColor(Def->HeroId == PS->SelectedHeroId ? FLinearColor(.62f, .36f, .1f)
		                                                             : FLinearColor(.06f, .17f, .25f));
		if (auto* Rim = GetWidgetFromName(*FString::Printf(TEXT("Focus%d"), I)))
			Rim->SetRenderOpacity(Def->HeroId == PS->SelectedHeroId ? 1.f : .16f);
	}
	const auto* Def = GS->Hero(PS->SelectedHeroId);
	if (auto* Lock = Cast<UButton>(GetWidgetFromName(TEXT("LockHeroButton"))))
		Lock->SetIsEnabled(Def && !PS->bHeroLockedIn);
	Label("LockLabel", PS->bHeroLockedIn ? TEXT("已锁定") : TEXT("锁定（2P 联机）"));
	// Preview the first card until a player makes a choice. Only a replicated selection can be locked.
	const auto* Preview = Def ? Def : (N ? GS->HeroCatalog[0].Get() : nullptr);
	if (!Preview)
		return;
	const FString Passive = Preview->HeroId == "LiuEr" ? TEXT("积攒心能扩大攻击范围，技能强化下一次普攻")
	    : Preview->HeroId == "Hainuo" ? TEXT("以命运印记联动追击与回复，远程移形留下回溯锚点")
	                                  : TEXT("击败单位召唤机械仆从，场上最多五台");
	Label("PassiveDetails", Preview->DisplayName.ToString() + TEXT("    /    被动    ") + Passive);
	FString Details;
	for (const FGameplayTag& Key : TArray<FGameplayTag>{MobaTags::Ability_Skill_Q, MobaTags::Ability_Skill_W, MobaTags::Ability_Skill_E})
		if (const auto* Info = Preview->AbilityDisplayMap.Find(Key))
		{
			if (!Details.IsEmpty())
				Details += TEXT("\n");
			Details += Key.ToString().Right(1) + TEXT("    ") + Info->Name.ToString() + TEXT("    ") +
			           Info->Description.ToString();
		}
	Label("HeroDetails", Details);
}

void UMobaHUDWidget::RefreshPassive(const UMobaHeroDefinition& Definition, const UMobaAbilitySystemComponent& ASC)
{
	FGameplayTag State;
	FString Label;
	int32 Count = 0;
	if (Definition.HeroId == "LiuEr")
	{
		Count = FMath::RoundToInt(ASC.GetNumericAttribute(UMobaAttributeSet::GetEnergyAttribute()));
		Label = FString::Printf(TEXT("心能 %d/60  ·  范围 +%.1f%%"), Count, Count * 25.f / 60);
		if (ASC.HasMatchingGameplayTag(MobaTags::State_Buff_LiuErEnhancedAttack))
		{
			State = MobaTags::State_Buff_LiuErEnhancedAttack;
			Label += TEXT("  ·  强化普攻就绪");
		}
	}
	if (Definition.HeroId == "Hainuo")
	{
		const bool bMelee = ASC.HasMatchingGameplayTag(MobaTags::State_Form_Melee);
		State = bMelee ? MobaTags::State_Form_Melee : MobaTags::State_Form_Ranged;
		Label = bMelee ? TEXT("近战  ·  命刃") : TEXT("远程  ·  命运神杖");
		Count = bMelee ? 1 : 0;
		auto* Hero = Cast<AMobaHainuo>(ASC.GetAvatarActor());
		Label += ASC.HasMatchingGameplayTag(MobaTags::State_Ability_HainuoDomain) ? TEXT("    正在回溯")
		         : Hero && Hero->CanRecall()                                      ? TEXT("    锚点已记录")
		                                                                          : TEXT("    无锚点");
	}
	if (Definition.HeroId == "Milady")
	{
		State = MobaTags::State_Ability_MiladyQActive;
		if (auto* Avatar = ASC.GetAvatarActor())
		{
			for (TActorIterator<AMobaSummonCharacter> It(Avatar->GetWorld()); It; ++It)
				if (It->SummonerActor.Get() == Avatar && !It->IsDead())
					++Count;
			const auto* Stock = Avatar->FindComponentByClass<UMobaAbilityCharges>();
			Label = FString::Printf(TEXT("机械仆从 %d/5  ·  W %d/3"), Count, Stock ? Stock->State.Current : 0);
		}
		if (ASC.HasMatchingGameplayTag(State))
			Label += TEXT("  ·  Q 分裂");
	}
	const int32 Shield = FMath::RoundToInt(ASC.GetNumericAttribute(UMobaAttributeSet::GetShieldAttribute()));
	if (Shield > 0)
		Label += FString::Printf(TEXT("    护盾 %d"), Shield);
	if (auto* Text = Cast<UTextBlock>(GetWidgetFromName("PassiveLabel")))
		Text->SetText(FText::FromString(Label));
	OnHeroPassiveOrFormUpdated(Definition.HeroId, State, Count);
}
