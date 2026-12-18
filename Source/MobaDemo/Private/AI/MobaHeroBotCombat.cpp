#include "AI/MobaHeroAIController.h"
#include "AI/MobaHeroBotNodes.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Hero/Common/MobaHeroSkill.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "MobaGameplayTags.h"
#include "Navigation/PathFollowingComponent.h"
#include "Structure/MobaTurretActor.h"
#include "Vision/MobaVision.h"

using namespace MobaTags;

bool AMobaHeroAIController::HasSafeAnchor() const
{
	const auto* Hero = Cast<AMobaHainuo>(GetPawn());
	if (!Hero || !Hero->CanRecall())
		return false;
	const FVector Point = Hero->Anchor->RecordedLocation;
	for (const auto& Zone : Defenses)
		if (FVector::Dist2D(Point, Zone.Center) < Zone.Radius + 120.f)
			return false;
	for (const auto& Weak : SeenEnemies)
		if (const auto* Enemy = Weak.Get(); Enemy && UMobaVisionSubsystem::CanSee(Hero, Enemy) &&
		    FVector::Dist2D(Point, Enemy->GetActorLocation()) < 440.)
			return false;
	return true;
}

void AMobaHeroAIController::ReleasePole()
{
	const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	auto* W = ASC ? Cast<UMobaHeroSkill>(ASC->ActiveInput(Ability_Skill_W)) : nullptr;
	if (!HasAuthority() || !W || !ASC->HasMatchingGameplayTag(State_Ability_LiuErWCharging))
		return;
	auto* Target = GetCombatAimTarget();
	if (!Target || InDanger(Target->GetActorLocation()))
	{
		W->K2_CancelAbility();
		return;
	}
	// The W rectangle starts at the landing point. Aim short of the target
	// so a stationary enemy is inside the strike, never on its zero-length boundary.
	const FVector Delta = Target->GetActorLocation() - Hero->GetActorLocation();
	const FVector Landing = Target->GetActorLocation() - Delta.GetSafeNormal2D() * FMath::Min(110., Delta.Size2D() * .4);
	if (!W->TryHandleActiveInputRelease(Ability_Skill_W, Landing))
		W->K2_CancelAbility();
}

void AMobaHeroAIController::SplitFlight()
{
	if (auto* Hero = Cast<AMobaMilady>(GetPawn()); HasAuthority() && Hero && !Hero->IsDead())
		Hero->SplitOnAuthority();
}

bool AMobaHeroAIController::CastCombatSkill(AMobaHeroCharacter& Self, UMobaAbilitySystemComponent& ASC,
                                             AActor& TargetActor, float Reach)
{
	const FVector Here = Self.GetActorLocation();
	const FVector Point = TargetActor.GetActorLocation();
	const float D = FVector::Dist2D(Here, Point);
	const auto* Stats = Self.GetAttributeSet();
	const auto* Rival = Cast<AMobaHeroCharacter>(&TargetActor);
	const auto* Opponent = Rival ? Rival->GetAttributeSet() : nullptr;
	const bool bWeak = Opponent && Opponent->GetHealth() < .4f * Opponent->GetMaxHealth();
	const bool bBuilding = TargetActor.IsA<AMobaDefensiveStructure>();
	auto Range = [&](FGameplayTag Tag) {
		const auto* GA = ASC.GetAbilityByInputTag(Tag);
		return GA ? GA->GetCastRangeFor(ASC) : 0.f;
	};
	if (Self.IsA<AMobaLiuErCharacter>())
	{
		if (!bBuilding && D < Range(Ability_Skill_Q) && Use(Ability_Skill_Q))
			return true;
		if (IMobaCombatUnitInterface::EdgeDistance(Self, TargetActor) <= Reach &&
		    ASC.HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack) && !InDanger(Point) && Use(Ability_Attack_Basic))
			return true;
		if (Rival && Stats->GetEnergy() >= 30 && D < 400 && Use(Ability_Skill_E))
			return true;
		if (!bBuilding && (bWeak || D > 340) && D < Range(Ability_Skill_W) + 150 &&
		    !InDanger(Point) && Use(Ability_Skill_W))
		{
			GetWorldTimerManager().SetTimer(Release, this, &AMobaHeroAIController::ReleasePole, .4f, false);
			return true;
		}
	}
	else if (Self.IsA<AMobaHainuo>())
	{
		const bool bMelee = ASC.HasMatchingGameplayTag(State_Form_Melee);
		if (!bBuilding && D < (bMelee ? 300.f : Range(Ability_Skill_Q)) && Use(Ability_Skill_Q))
			return true;
		if (!bMelee && Stats->GetHealth() > Stats->GetMaxHealth() * .6f && Rival &&
		    (D < 360 || (bWeak && D < 790)) && !InDanger(Here + 450 * (Point - Here).GetSafeNormal2D()))
			return Use(Ability_Skill_W);
	}
	else if (auto* Hero = Cast<AMobaMilady>(&Self))
	{
		if (bHasMechs && (Rival || bBuilding) && D <= Range(Ability_Skill_E) && Use(Ability_Skill_E))
			return true;
		const bool bDeploy = D <= Range(Ability_Skill_W) && Hero->Charges && Hero->Charges->State.Current > 0;
		if (bDeploy && !bHasMechs && Use(Ability_Skill_W))
			return true;
		if (!bBuilding && D < Range(Ability_Skill_Q) && Use(Ability_Skill_Q))
		{
			GetWorldTimerManager().SetTimer(Split, this, &AMobaHeroAIController::SplitFlight, .45f, false);
			return true;
		}
		return bDeploy && Use(Ability_Skill_W);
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
	    Target->IsA<AMobaHeroCharacter>() && Self->RecoveryClip && ASC->ActiveInput(Ability_Attack_Basic))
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
	if (CastCombatSkill(*Self, *ASC, *Target, Reach))
		return;
	if (Edge > Reach)
	{
		Walk(Board->GetValueAsVector(MobaBB::Destination));
		return;
	}
	const FVector Here = Self->GetActorLocation();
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
	if (bCanStrike && (!ASC->HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack) ||
	                   !InDanger(Target->GetActorLocation())))
		Use(Ability_Attack_Basic);
	else
		StopMovement();
}
