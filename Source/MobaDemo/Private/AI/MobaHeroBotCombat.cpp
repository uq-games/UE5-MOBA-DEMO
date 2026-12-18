#include "AI/MobaHeroAIController.h"
#include "AI/MobaHeroBotNodes.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Hero/Common/MobaHeroSkill.h"
#include "Character/MobaHeroCharacter.h"
#include "Hero/Common/MobaBotPlan.h"
#include "MobaGameplayTags.h"
#include "Structure/MobaTurretActor.h"
#include "Vision/MobaVision.h"

using namespace MobaTags;

FGameplayTag AMobaHeroAIController::SafeRetreatInput() const
{
	const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	FVector Point;
	const FGameplayTag Input = Hero ? Hero->GetRetreatAction(Point) : FGameplayTag();
	if (!Input.IsValid())
		return {};
	for (const auto& Zone : Defenses)
		if (FVector::Dist2D(Point, Zone.Center) < Zone.Radius + 120.f)
			return {};
	for (const auto& Weak : SeenEnemies)
		if (const auto* Enemy = Weak.Get(); Enemy && UMobaVisionSubsystem::CanSee(Hero, Enemy) &&
		    FVector::Dist2D(Point, Enemy->GetActorLocation()) < 440.)
			return {};
	return Input;
}

void AMobaHeroAIController::ReleaseCharge(FGameplayTag Input)
{
	const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	auto* Skill = ASC ? Cast<UMobaHeroSkill>(ASC->ActiveInput(Input)) : nullptr;
	if (!HasAuthority() || !Skill || ASC->GetAvatarActor() != Hero || !Skill->IsCharging(*ASC))
		return;
	auto* Target = GetCombatAimTarget();
	if (!Target || InDanger(Target->GetActorLocation()))
	{
		Skill->K2_CancelAbility();
		return;
	}
	const FVector Point = Skill->BotReleasePoint(Hero->GetActorLocation(), Target->GetActorLocation());
	if (!Skill->TryHandleActiveInputRelease(Input, Point))
		Skill->K2_CancelAbility();
}

void AMobaHeroAIController::Recast(FGameplayTag Input)
{
	const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	if (!HasAuthority() || !ASC || ASC->GetAvatarActor() != Hero || Hero->IsDead())
		return;
	if (const auto* Skill = Cast<UMobaHeroSkill>(ASC->GetAbilityByInputTag(Input)))
		Skill->TryHandlePressedRecast(*ASC, Input, Hero->GetActorLocation());
}

bool AMobaHeroAIController::TryPlan(const FMobaBotPlan& Plan)
{
	for (const auto& Option : Plan.Options)
	{
		if (!Use(Option.Input))
			continue;
		if (Option.FollowUp != FMobaBotPlan::EFollowUp::None)
		{
			const bool bRelease = Option.FollowUp == FMobaBotPlan::EFollowUp::Release;
			const auto Action = bRelease ? &AMobaHeroAIController::ReleaseCharge : &AMobaHeroAIController::Recast;
			GetWorldTimerManager().SetTimer(bRelease ? Release : Repeat,
				FTimerDelegate::CreateUObject(this, Action, Option.Input), Option.Delay, false);
		}
		return true;
	}
	return false;
}

void AMobaHeroAIController::CombatAndPush()
{
	const auto* Board = GetBlackboardComponent();
	auto* Self = Cast<AMobaHeroCharacter>(GetPawn());
	auto* ASC = Self ? Cast<UMobaAbilitySystemComponent>(Self->GetAbilitySystemComponent()) : nullptr;
	if (!Board || !ASC || ASC->GetAvatarActor() != Self || !Self->GetAttributeSet() || Self->IsHardMovementBlocked() ||
	    Self->MovingBySkill())
		return;
	auto* Target = GetCombatAimTarget();
	const auto* Attack = ASC->GetAbilityByInputTag(Ability_Attack_Basic);
	if (Target && Attack && Target == Board->GetValueAsObject(MobaBB::Target) &&
	    Target->IsA<AMobaHeroCharacter>() && Self->IsInRecovery() && ASC->ActiveInput(Ability_Attack_Basic))
	{
		// The montage can outlive the attack cooldown. Only the post-contact recovery
		// is cancellable, so this cannot skip the shot, its cost, or its cooldown.
		const float Range = Attack->GetCastRangeFor(*ASC);
		if (Range > 400.f && IMobaCombatUnitInterface::EdgeDistance(*Self, *Target) < .77f * Range &&
		    GetWorld()->GetTimeSeconds() >= NextStepTime)
			Self->CancelRecovery();
	}
	if (Self->IsMoveCommandBlocked() || ASC->CombatBusy())
		return;
	if (!Target || !Attack || Target != Board->GetValueAsObject(MobaBB::Target))
	{
		StopMovement();
		return;
	}
	const float Reach = Attack->GetCastRangeFor(*ASC);
	const float Edge = IMobaCombatUnitInterface::EdgeDistance(*Self, *Target);
	const FVector Here = Self->GetActorLocation();
	const FVector Point = Target->GetActorLocation();
	const auto* Rival = Cast<AMobaHeroCharacter>(Target);
	const auto* Opponent = Rival ? Rival->GetAttributeSet() : nullptr;
	const bool bWeak = Opponent && Opponent->GetHealth() < .4f * Opponent->GetMaxHealth();
	const auto Danger = [this](FVector Position) { return InDanger(Position); };
	FMobaBotPlan Plan{*ASC, *Self->GetAttributeSet(), Danger, Here, Point, float(FVector::Dist2D(Here, Point)),
	                  Edge, Reach, Rival != nullptr, bWeak, Target->IsA<AMobaDefensiveStructure>(), bHasSupport};
	Self->RankBotActions(Plan);
	if (TryPlan(Plan))
		return;
	if (Edge > Reach)
	{
		Walk(Board->GetValueAsVector(MobaBB::Destination));
		return;
	}
	const bool bCanStrike = ASC->CanActivateAbilityByInputTag(Ability_Attack_Basic);
	if (Reach > 400.f && Target->IsA<AMobaHeroCharacter>() && Edge < .77f * Reach &&
	    GetWorld()->GetTimeSeconds() >= NextStepTime && (!bCanStrike || Edge < .52f * Reach))
	{
		// A short diagonal step, always on the friendly side. Resume attacking during the next window.
		const FVector Back = (Home - Here).GetSafeNormal2D();
		const FVector Away = (Here - Target->GetActorLocation()).GetSafeNormal2D();
		const FVector Step = (Back + Away * .6).GetSafeNormal2D() * 153.;
		NextStepTime = GetWorld()->GetTimeSeconds() + .72;
		Walk(SafeApproach(Here + Step));
		return;
	}
	if (bCanStrike && Plan.bSafeToAttack)
		Use(Ability_Attack_Basic);
	else
		StopMovement();
}
