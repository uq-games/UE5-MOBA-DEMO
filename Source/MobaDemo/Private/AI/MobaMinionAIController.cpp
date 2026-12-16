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
#include "NavigationSystem.h"
#include "EngineUtils.h"
#include "Structure/MobaStructureBase.h"

AMobaMinionAIController::AMobaMinionAIController()
{
	AttackInputTag = MobaTags::Ability_Attack_Basic;
}
void AMobaMinionAIController::OnPossess(APawn *NewPawn)
{
	Super::OnPossess(NewPawn);
	if (!HasAuthority())
		return;
	WaypointIndex = AttackCount = 0;
	NextAttack = AssistUntil = SidestepUntil = 0.;
	SampleStart = -1.;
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
bool AMobaMinionAIController::IsBetweenAttacks() const
{
	return AttackCount > 0 && Target.IsValid() && GetMoveStatus() == EPathFollowingStatus::Idle &&
	       GetWorld()->GetTimeSeconds() < NextAttack;
}
void AMobaMinionAIController::Think()
{
	auto *Minion = Cast<AMobaMinionCharacter>(GetPawn());
	if (!HasAuthority() || !Minion || Minion->IsMoveCommandBlocked())
	{
		SampleStart = -1.;
		SidestepUntil = 0.;
		StopMovement();
		MoveGoal.Reset();
		return;
	}
	auto *ASC = Cast<UMobaAbilitySystemComponent>(Minion->GetAbilitySystemComponent());
	if (ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Summon_Activating))
	{
		SampleStart = -1.;
		SidestepUntil = 0.;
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
		SampleStart = -1.;
		SidestepUntil = 0.;
		StopMovement();
		MoveGoal.Reset();
		Minion->SetActorRotation(GetCombatAimDirection(*Minion).Rotation());
		if (Now >= NextAttack && ASC->TryActivateAbilityByInputTag(AttackInputTag))
		{
			++AttackCount;
			Minion->PlayAttack();
			NextAttack = Now + FMath::Max(AttackInterval, 0.1f) *
			                       (ASC->HasMatchingGameplayTag(MobaTags::State_Buff_MechFrenzy) ? .5f : 1.f);
		}
		return;
	}
	if (!Enemy)
	{
		const auto &Route = Minion->GetRoute();
		// The single lane runs along X. After a displacement do not turn back
		// toward a passed waypoint and push against the oncoming formation.
		const float Forward = Minion->GetTeamTag() == MobaTags::Team_Blue ? 1.f : -1.f;
		while (Route.IsValidIndex(WaypointIndex) &&
			   (!IsValid(Route[WaypointIndex]) ||
			    (Route[WaypointIndex]->GetActorLocation().X - Minion->GetActorLocation().X) * Forward < -80.f ||
				FVector::Dist2D(Minion->GetActorLocation(), Route[WaypointIndex]->GetActorLocation()) <= WaypointAcceptanceRadius))
			++WaypointIndex;
		Goal = Route.IsValidIndex(WaypointIndex) ? Route[WaypointIndex].Get() : nullptr;
	}
	// A summon may land beyond the last waypoint. Head towards the nearest living enemy structure.
	if (!Goal)
	{
		for (TActorIterator<AMobaStructureBase> It(GetWorld()); It; ++It)
			if (!It->IsUnitDead() && Minion->IsHostileTo(*It) &&
			    (!Goal || Minion->GetSquaredDistanceTo(*It) < Minion->GetSquaredDistanceTo(Goal)))
				Goal = *It;
	}
	if (Goal)
		Advance(*Minion, *Goal, Enemy ? FMath::Max(5.f, Range - 40.f) : 65.f, Now);
	else
		SampleStart = -1.;
}

void AMobaMinionAIController::Advance(APawn& Unit, AActor& Goal, float Acceptance, double Now)
{
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav || Now < SidestepUntil)
		return;
	const FVector Here = Unit.GetActorLocation();
	const FVector Center = Goal.GetActorLocation();
	const FVector Toward = (Center - Here).GetSafeNormal2D();
	FNavLocation Point;
	const float Side = (Unit.GetUniqueID() & 1) ? 1.f : -1.f;
	// Start the stationary window at the last real displacement. Fixed one-second
	// buckets can miss a queue that forms just after the previous sample.
	const bool bAdvanced = SampleStart < 0. || FVector::Dist2D(Here, SampleLocation) >= 20.;
	if (bAdvanced || Now - SampleStart >= .8)
	{
		const bool Stuck = !bAdvanced;
		SampleStart = Now;
		SampleLocation = Here;
		if (Stuck)
		{
			if (!Target.IsValid() && FVector::Dist2D(Here, Center) < WaypointAcceptanceRadius + 120.f)
				++WaypointIndex;
			bReverseSide = !bReverseSide;
			MoveGoal.Reset();
			const float Bias = Side * (bReverseSide ? 1.f : -1.f);
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(LaneSidestep), false, &Unit);
			const auto Clearance = FCollisionShape::MakeSphere(Unit.GetSimpleCollisionRadius() - 2.f);
			for (const float Degrees : {45.f, -45.f, 90.f, -90.f, 135.f, -135.f})
			{
				const FVector Escape = Toward.RotateAngleAxis(Degrees * Bias, FVector::UpVector);
				// Projecting a point alone cannot see a stationary ally between us and it.
				if (GetWorld()->SweepTestByChannel(Here, Here + Escape * 90., FQuat::Identity,
				                                   ECC_Pawn, Clearance, Query))
					continue;
				const FVector Offset = Escape * 265.;
				if (Nav->ProjectPointToNavigation(Here + Offset, Point, FVector(100, 100, 260)) &&
				    FVector::Dist2D(Here, Point.Location) > 80. &&
				    MoveToLocation(Point.Location, 12, false, true, false, false, nullptr, false) ==
				        EPathFollowingRequestResult::RequestSuccessful)
				{
					SidestepUntil = Now + .38;
					return;
				}
			}
		}
	}
	if (MoveGoal.Get() == &Goal && GetMoveStatus() != EPathFollowingStatus::Idle)
		return;
	MoveGoal = &Goal;
	if (Goal.IsA<AMobaStructureBase>() ||
	    !Nav->ProjectPointToNavigation(Center, Point, FVector(30, 30, 300)))
	{
		const auto* Combat = Cast<IMobaCombatUnitInterface>(&Goal);
		const float Radius = (Combat ? Combat->GetCombatRadius() : 100.f) +
		                     Unit.GetSimpleCollisionRadius() + 25.f;
		const float Angle = Side * (12.f + 12.f * ((Unit.GetUniqueID() / 2) % 3));
		for (const float Fan : {Angle, -Angle, 0.f})
		{
			const FVector Edge = Center - Toward.RotateAngleAxis(Fan, FVector::UpVector) * Radius;
			if (Nav->ProjectPointToNavigation(Edge, Point, FVector(125, 125, 360)) &&
			    MoveToLocation(Point.Location, 12, false, true, false, false, nullptr, false) !=
			        EPathFollowingRequestResult::Failed)
				return;
		}
		MoveGoal.Reset();
	}
	else
		MoveToActor(&Goal, Acceptance, false, true, true, nullptr, false);
}
