#include "AI/MobaMinionAIController.h"
#include "Vision/MobaVision.h"
#include "Navigation/PathFollowingComponent.h"
#include "Character/MobaMinionCharacter.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Framework/MobaGameMode.h"
#include "Engine/World.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

AMobaMinionAIController::AMobaMinionAIController()
{
	AttackInputTag = MobaTags::Ability_Attack_Basic;
}
void AMobaMinionAIController::OnPossess(APawn *NewPawn)
{
	Super::OnPossess(NewPawn);
	if (!HasAuthority())
		return;
	WaypointIndex = 0;
	if (auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.AddUObject(this, &AMobaMinionAIController::OnDamage);
	GetWorldTimerManager().SetTimer(DecisionTimer, this, &AMobaMinionAIController::Think, FMath::Max(ThinkInterval, 0.1f),
									true);
}
void AMobaMinionAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(DecisionTimer);
	if (auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.RemoveAll(this);
	Target.Reset();
	Aggressor.Reset();
	MoveGoal.Reset();
	Super::OnUnPossess();
}
FVector AMobaMinionAIController::GetCombatAimDirection(const APawn &Avatar) const
{
	return Target.IsValid() ? (Target->GetActorLocation() - Avatar.GetActorLocation()).GetSafeNormal2D()
							: Avatar.GetActorForwardVector();
}
void AMobaMinionAIController::OnDamage(AActor &Victim, AActor *Attacker, float)
{
	auto *Minion = Cast<AMobaMinionCharacter>(GetPawn());
	const auto *Unit = Cast<IMobaCombatUnitInterface>(&Victim);
	if (!Minion || !Unit || !Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Hero) ||
		!IMobaCombatUnitInterface::CanAttack(Minion, Attacker) || !UMobaVisionSubsystem::CanSee(Minion,Attacker) ||
		CastChecked<IMobaCombatUnitInterface>(Attacker)->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Neutral) || Minion->IsHostileTo(&Victim) ||
		IMobaCombatUnitInterface::EdgeDistance(*Minion, Victim) > AggroRadius)
		return;
	if (IMobaCombatUnitInterface::EdgeDistance(*Minion, *Attacker) <= AggroRadius)
	{
		Aggressor = Attacker;
		AssistUntil = GetWorld()->GetTimeSeconds() + 2.f;
	}
}
void AMobaMinionAIController::Think()
{
	auto *Minion = Cast<AMobaMinionCharacter>(GetPawn());
	if (!HasAuthority() || !Minion || Minion->IsMoveCommandBlocked())
	{
		StopMovement();
		MoveGoal.Reset();
		return;
	}
	auto *ASC = Cast<UMobaAbilitySystemComponent>(Minion->GetAbilitySystemComponent());
	if (ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Summon_Activating))
	{
		StopMovement();
		Target.Reset();
		MoveGoal.Reset();
		return;
	}
	const auto *Ability = ASC ? ASC->GetAbilityByInputTag(AttackInputTag) : nullptr;
	if (!Ability)
		return;
	const float Range = Ability->GetCastRange();
	const double Now = GetWorld()->GetTimeSeconds();
	AActor *Enemy = Target.Get();
	if (AssistUntil > Now && IMobaCombatUnitInterface::CanAttack(Minion, Aggressor.Get()) &&
		IMobaCombatUnitInterface::EdgeDistance(*Minion, *Aggressor) <= AggroRadius)
		Enemy = Aggressor.Get();
	if (!IMobaCombatUnitInterface::CanAttack(Minion, Enemy) || !UMobaVisionSubsystem::CanSee(Minion,Enemy) ||
		IMobaCombatUnitInterface::EdgeDistance(*Minion, *Enemy) > AggroRadius)
		Enemy = IMobaCombatUnitInterface::FindTarget(*Minion, AggroRadius, false);
	if (AActor* FocusTarget=SelectPriorityTarget()) Enemy=FocusTarget;
	if (!Target.IsValid() && Enemy)
		EngagementOrigin = Minion->GetActorLocation();
	if (Enemy && FVector::Dist2D(EngagementOrigin, Minion->GetActorLocation()) > LeashDistance &&
		IMobaCombatUnitInterface::EdgeDistance(*Minion, *Enemy) > Range)
		Enemy = nullptr;
	Target = Enemy;
	AActor *Goal = Enemy;
	if (Enemy && IMobaCombatUnitInterface::EdgeDistance(*Minion, *Enemy) <= Range)
	{
		StopMovement();
		MoveGoal.Reset();
		Minion->SetActorRotation(GetCombatAimDirection(*Minion).Rotation());
		if (Now >= NextAttack && ASC->TryActivateAbilityByInputTag(AttackInputTag))
		{
			Minion->PlayAttack();
			NextAttack = Now + FMath::Max(AttackInterval, 0.1f) *
			                       (ASC->HasMatchingGameplayTag(MobaTags::State_Buff_MechFrenzy) ? .5f : 1.f);
		}
		return;
	}
	if (!Enemy)
	{
		const auto &Route = Minion->GetRoute();
		while (Route.IsValidIndex(WaypointIndex) &&
			   (!IsValid(Route[WaypointIndex]) ||
				FVector::Dist2D(Minion->GetActorLocation(), Route[WaypointIndex]->GetActorLocation()) <= WaypointAcceptanceRadius))
			++WaypointIndex;
		Goal = Route.IsValidIndex(WaypointIndex) ? Route[WaypointIndex].Get() : nullptr;
	}
	if (Goal && (MoveGoal.Get() != Goal || GetMoveStatus() == EPathFollowingStatus::Idle))
	{
		MoveGoal = Goal;
		MoveToActor(Goal, Enemy ? FMath::Max(5.f, Range - 40.f) : 65.f, false, true, true, nullptr, true);
	}
}
