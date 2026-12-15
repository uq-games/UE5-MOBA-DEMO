#include "UI/MobaHealthBarWidget.h"
#include "Presentation/MobaStatusTimeline.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Hero/Milady/MobaMiladyMechCharacter.h"
#include "Structure/MobaStructureBase.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

using namespace MobaTags;
namespace
{
void ShowPart(UWidget* Part, bool Show)
{
	if (Part)
		Part->SetVisibility(Show ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
void Gauge(UProgressBar* Bar, float Value, FLinearColor Color)
{
	if (!Bar)
		return;
	Bar->SetPercent(FMath::Clamp(Value, 0.f, 1.f));
	Bar->SetFillColorAndOpacity(Color);
}
void Caption(UTextBlock* Label, const FString& Value, FLinearColor Color)
{
	if (!Label)
		return;
	Label->SetText(FText::FromString(Value));
	Label->SetColorAndOpacity(FSlateColor(Color));
}
FLinearColor Warning(float Left)
{
	return FMath::Lerp(FLinearColor(1, .015f, .48f), FLinearColor(1, .84f, .88f),
	                   .5f + .5f * FMath::Cos(Left * 31.416f));
}
struct FStatusStyle
{
	FGameplayTag Tag;
	const TCHAR* Text;
	FLinearColor Color;
};
} // namespace
void UMobaHealthBarWidget::CollapseOverhead()
{
	// A screen component can leave the Slate tree before the next countdown update.
	// Its UUserWidget and children can survive until the unit becomes visible again.
	ShowPart(StatusContainer, false);
	ShowPart(MarkBadgeContainer, false);
	ShowPart(LevelBadgeContainer, false);
	ShowPart(HealthSegmentOverlay, false);
	ShowPart(EnergyContainer, false);
	ShowPart(FormBadgeContainer, false);
	ShowPart(EnhancedBadgeContainer, false);
	ShowPart(FrenzyBadgeContainer, false);
	ShowPart(FormBadge, false);
	ShowPart(EnhancedBadge, false);
	ShowPart(FrenzyBadge, false);
	ShowPart(LifeProgressBar, false);
	SetRenderTranslation(FVector2D::ZeroVector);
}
void UMobaHealthBarWidget::OnStatusTag(FGameplayTag Tag, int32)
{
	if (Tag == State_Dead || UMobaStatusTimeline::Inspectable(Tag))
		RefreshStatus();
}
void UMobaHealthBarWidget::OnEnergy(const FOnAttributeChangeData&)
{
	RefreshStatus();
}
void UMobaHealthBarWidget::RefreshStatus()
{
	auto* Track = Timeline.Get();
	auto* ASC = BoundASC.Get();
	auto* Unit = Track ? Track->GetOwner() : nullptr;
	if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer)
		return;
	auto& Timers = GetWorld()->GetTimerManager();
	const bool Alive = ASC && Unit && BoundAttributeSet.IsValid() && ASC->GetAvatarActor() == Unit &&
	                   !ASC->HasMatchingGameplayTag(State_Dead);
	const bool Visible = Alive && UMobaStatusTimeline::Visible(Unit);
	// Screen-space components suppress their entire tree in fog, including static badges.
	const bool Monkey = Alive && Unit->IsA<AMobaLiuErCharacter>();
	const bool Sea = Alive && Unit->IsA<AMobaHainuo>();
	const bool Mech = Alive && Unit->IsA<AMobaMiladyMechCharacter>();
	const FLinearColor Gold(1, .72f, .09f), Ice(.15f, .95f, 1), Pink(1, .15f, .65f);
	ShowPart(EnergyContainer, Visible && Monkey);
	ShowPart(LevelBadgeContainer, Visible && LevelInventory.IsValid() && Unit->IsA<AMobaHeroCharacter>());
	const bool Enhanced = Visible && Monkey && ASC->HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack);
	const bool Frenzy = Visible && Mech && ASC->HasMatchingGameplayTag(State_Buff_MechFrenzy);
	ShowPart(FormBadgeContainer, Visible && Sea);
	ShowPart(FormBadge, Visible && Sea);
	ShowPart(EnhancedBadgeContainer, Enhanced);
	ShowPart(EnhancedBadge, Enhanced);
	ShowPart(FrenzyBadgeContainer, Frenzy);
	ShowPart(FrenzyBadge, Frenzy);
	if (Monkey)
	{
		const float Energy = BoundAttributeSet->GetEnergy();
		Gauge(EnergyProgressBar, Energy / 60.f,
		      Energy < 30   ? FLinearColor(.66f, .22f, .025f)
		      : Energy < 60 ? Gold
		                    : FLinearColor(1, .085f, .01f));
	}
	if (Sea)
	{
		const bool Close = ASC->HasMatchingGameplayTag(State_Form_Melee);
		if (FormBadgeContainerEdge)
			FormBadgeContainerEdge->SetColorAndOpacity(Close ? Gold : Ice);
		Caption(FormBadge, Close ? TEXT("近") : TEXT("远"), Close ? Gold : Ice);
	}
	const float Now = Alive ? Track->Now() : 0;
	const auto Active = [&](FGameplayTag Tag) -> const FMobaStatusClock* {
		auto* Entry = Alive ? Track->Clock(Tag) : nullptr;
		return Entry && (Entry->Span <= 0 || Entry->End > Now) ? Entry : nullptr;
	};
	static const FStatusStyle Styles[] = {{State_CrowdControl_Stun, TEXT("眩晕"), {1, .88f, .12f}},
	                                      {State_CrowdControl_Airborne, TEXT("击飞"), {1, .54f, .03f}},
	                                      {State_CrowdControl_Root, TEXT("定身"), {1, .28f, .045f}},
	                                      {State_Combat_Untargetable, TEXT("无法选中"), {1, .96f, .78f}},
	                                      {State_CrowdControl_Unstoppable, TEXT("霸体"), Gold},
	                                      {State_Ability_CloudRecall, TEXT("筋斗云"), Ice},
	                                      {State_Ability_Recalling, TEXT("回城中"), Ice},
	                                      {State_Debuff_LiuErSunk, TEXT("陷地"), {1, .18f, .06f}},
	                                      {State_Debuff_MiladySlow, TEXT("减速"), {.69f, .62f, 1}},
	                                      {State_Debuff_HainuoSlow, TEXT("减速"), Ice},
	                                      {State_Debuff_MiladyUltSlow, TEXT("减速"), {.8f, .54f, 1}},
	                                      {State_Debuff_Slow, TEXT("减速"), {.48f, .77f, 1}},
	                                      {State_Summon_Activating, TEXT("激活中"), Pink}};
	const FMobaStatusClock* Status = nullptr;
	if (Alive && !Unit->IsA<AMobaStructureBase>())
		for (const auto& Style : Styles)
		{
			// The domain's self lock prevents movement, it is not an enemy root.
			if (Style.Tag == State_CrowdControl_Root && Active(State_Ability_HainuoDomain))
				continue;
			Status = Active(Style.Tag);
			if (!Status)
				continue;
			Caption(StatusLabel, Style.Text, Style.Color);
			const float Fraction = Status->Fraction(Now);
			Gauge(StatusProgressBar, Style.Tag == State_Summon_Activating ? 1 - Fraction : Fraction, Style.Color);
			break;
		}
	ShowPart(StatusContainer, Visible && Status);
	const auto* Bomb = Active(State_Mark_MiladyUlt);
	const auto* Fate = Active(State_Mark_Hainuo);
	const auto* Mark = Bomb ? Bomb : Fate;
	ShowPart(MarkBadgeContainer, Visible && Mark);
	ShowPart(MarkBadgeText, Visible && Bomb);
	if (Visible && Mark && MarkBadgeContainer)
	{
		const float Left = Mark->Remaining(Now);
		const bool Echo = !Bomb && Track->IsEchoHighlighted();
		if (MarkEmblem)
			if (auto* Ink = MarkEmblem->GetDynamicMaterial())
			{
				Ink->SetScalarParameterValue(TEXT("EmblemKind"), Bomb ? 1.f : 0.f);
				Ink->SetScalarParameterValue(TEXT("RadialProgress"), Mark->Fraction(Now));
				Ink->SetScalarParameterValue(TEXT("Echo"), Echo ? 1.f : 0.f);
			}
		if (Bomb)
			Caption(MarkBadgeText, FString::Printf(TEXT("%.1fs"), FMath::CeilToFloat(Left * 10) / 10),
			        Left <= .8f ? Warning(Left) : FLinearColor(1, .42f, .83f));
		if (!Bomb && Fate->End > LastFateEnd + .01f)
			PulseStart = Now;
		const float Ease = FMath::Clamp(1 - (Now - PulseStart) / .32f, 0.f, 1.f);
		const float Scale = Bomb ? 1.f : 1.f + FMath::Max(Echo ? .18f : 0.f, .25f * Ease * Ease);
		MarkBadgeContainer->SetRenderScale(FVector2D(Scale, Scale));
		MarkBadgeContainer->SetRenderTranslation(FVector2D(0, (Status ? 0 : 30) - (Scale - 1) * 23));
	}
	LastFateEnd = Fate ? Fate->End : 0;
	const float Life = Mech ? Track->LifeRemaining() : 0;
	ShowPart(LifeProgressBar, Visible && Life > 0 && !Active(State_Summon_Activating));
	if (Life > 0)
		Gauge(LifeProgressBar, Track->LifeFraction(), Life <= 1.5f ? Warning(Life) : FLinearColor(.72f, .42f, 1));
	if (!Status && !Mark && Life <= 0)
		Timers.ClearTimer(StatusTimer);
	else if (!Timers.IsTimerActive(StatusTimer))
		Timers.SetTimer(StatusTimer, this, &UMobaHealthBarWidget::RefreshStatus, .05f, true);
}
