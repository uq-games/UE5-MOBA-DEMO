#include "AI/MobaMinionAIController.h"
#include "Vision/MobaVision.h"
#include "Navigation/PathFollowingComponent.h"
#include "Character/MobaMinionCharacter.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Framework/MobaGameMode.h"
#include "Engine/World.h"
#include "MobaGameplayTags.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "AI/MobaLaneNodes.h"
#include "Combat/MobaCollision.h"
#include "NavigationSystem.h"
#include "EngineUtils.h"
#include "Structure/MobaStructureBase.h"

AMobaMinionAIController::AMobaMinionAIController()
{
	AttackInputTag = MobaTags::Ability_Attack_Basic;
}
void AMobaMinionAIController::OnPossess(APawn* NewPawn)
{
	Super::OnPossess(NewPawn);
	if (!HasAuthority())
		return;
	WaypointIndex = AttackCount = 0;
	NextAttack = AssistUntil = SidestepUntil = EngageNearbyUntil = 0.;
	SampleStart = -1.;
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.AddUObject(this, &AMobaMinionAIController::OnDamage);
	auto* Unit = Cast<AMobaMinionCharacter>(NewPawn);
	UBehaviorTree* Tree = Unit ? Unit->BehaviorTreeAsset.Get() : nullptr;
	UBlackboardComponent* Board = nullptr;
	if (ensure(Tree && Tree->BlackboardAsset && UseBlackboard(Tree->BlackboardAsset, Board)))
	{
		Board->SetValueAsBool(MobaBB::Blocked, true);
		ensure(RunBehaviorTree(Tree));
	}
}
void AMobaMinionAIController::OnUnPossess()
{
	if (auto* BT = Cast<UBehaviorTreeComponent>(GetBrainComponent()))
		BT->StopTree(EBTStopMode::Forced);
	StopMovement();
	LeashedHero.Reset();
	IgnoreHeroUntil = 0;
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.RemoveAll(this);
	Target.Reset();
	Aggressor.Reset();
	MoveGoal.Reset();
	Super::OnUnPossess();
}
AActor* AMobaMinionAIController::GetCombatAimTarget() const
{
	auto* Enemy = Target.Get();
	return IMobaCombatUnitInterface::CanAcquire(GetPawn(), Enemy) ? Enemy : nullptr;
}

FVector AMobaMinionAIController::GetCombatAimDirection(const APawn& Avatar) const
{
	if (const auto* Enemy = GetCombatAimTarget())
		return (Enemy->GetActorLocation() - Avatar.GetActorLocation()).GetSafeNormal2D();
	return Avatar.GetActorForwardVector();
}

void AMobaMinionAIController::OnDamage(AActor& Victim, AActor* Attacker, float)
{
	auto* Minion = Cast<AMobaMinionCharacter>(GetPawn());
	const auto* Unit = Cast<IMobaCombatUnitInterface>(&Victim);
	if (!Minion || !Unit || !Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Hero) ||
	    !IMobaCombatUnitInterface::CanAcquire(Minion, Attacker) ||
	    !CastChecked<IMobaCombatUnitInterface>(Attacker)->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Hero) ||
	    Minion->IsHostileTo(&Victim) || IMobaCombatUnitInterface::EdgeDistance(*Minion, Victim) > AggroRadius)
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
AActor* AMobaMinionAIController::NextGoal(AMobaMinionCharacter& Minion)
{
	const double Forward = Minion.GetTeamTag() == MobaTags::Team_Blue ? 1. : -1.;
	const FVector Here = Minion.GetActorLocation();
	const auto& Route = Minion.GetRoute();
	while (Route.IsValidIndex(WaypointIndex))
	{
		AActor* Point = Route[WaypointIndex];
		if (IsValid(Point) && !Point->IsA<AMobaStructureBase>() &&
		    (Point->GetActorLocation().X - Here.X) * Forward > 60 &&
		    FVector::Dist2D(Here, Point->GetActorLocation()) > WaypointAcceptanceRadius)
			return Point;
		++WaypointIndex;
	}
	AMobaStructureBase* Best = nullptr;
	AMobaStructureBase* Nearest = nullptr;
	for (TActorIterator<AMobaStructureBase> It(GetWorld()); It; ++It)
	{
		if (!UMobaVisionSubsystem::CanSee(&Minion, *It) || It->IsUnitDead() || !Minion.IsHostileTo(*It))
			continue;
		const double Distance = Minion.GetSquaredDistanceTo(*It);
		if (!Nearest || Distance < Minion.GetSquaredDistanceTo(Nearest))
			Nearest = *It;
		if ((It->GetActorLocation().X - Here.X) * Forward > 0 &&
		    (!Best || Distance < Minion.GetSquaredDistanceTo(Best)))
			Best = *It;
	}
	// A deployed summon can start beyond the last structure.
	return Best ? Best : Nearest;
}

void AMobaMinionAIController::EvaluateLane()
{
	auto* Minion = Cast<AMobaMinionCharacter>(GetPawn());
	auto* Board = GetBlackboardComponent();
	if (!HasAuthority() || !Board || !Minion)
		return;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(Minion->GetAbilitySystemComponent());
	const auto* Ability = ASC ? ASC->GetAbilityByInputTag(AttackInputTag) : nullptr;
	const bool Blocked = !Ability || Minion->IsDead() || Minion->IsMoveCommandBlocked() ||
	                     ASC->HasMatchingGameplayTag(MobaTags::State_Summon_Activating);
	Board->SetValueAsBool(MobaBB::Blocked, Blocked);
	if (Blocked)
	{
		Target.Reset();
		MoveGoal.Reset();
		Board->ClearValue(MobaBB::Target);
		Board->ClearValue(MobaBB::Destination);
		Board->SetValueAsBool(MobaBB::InRange, false);
		SampleStart = -1.;
		SidestepUntil = 0.;
		return;
	}
	Range = Ability->GetCastRange();
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Here = Minion->GetActorLocation();
	auto Available = [&](AActor* A)
	{
		return IMobaCombatUnitInterface::CanAcquire(Minion, A) &&
		       IMobaCombatUnitInterface::EdgeDistance(*Minion, *A) <= AggroRadius &&
		       !(LeashedHero.Get() == A && Now < IgnoreHeroUntil);
	};
	if (!Available(Target.Get()))
	{
		Target.Reset();
		EngagementOrigin = Here;
	}
	AActor* Enemy = SelectPriorityTarget();
	if (!Available(Enemy))
		Enemy = Now < AssistUntil && Available(Aggressor.Get())
		            ? Aggressor.Get()
		            : IMobaCombatUnitInterface::FindTarget(*Minion, AggroRadius, false);
	if (!Available(Enemy))
		Enemy = nullptr;
	// A distant priority target can be screened by the tower or a packed wave.
	// While obstructed, spend an attack cycle on a reachable opponent.
	if (Now < EngageNearbyUntil && (!Enemy || IMobaCombatUnitInterface::EdgeDistance(*Minion, *Enemy) > Range))
		if (AActor* Nearby = IMobaCombatUnitInterface::FindTarget(*Minion, Range, false); Available(Nearby))
			Enemy = Nearby;
	if (Target.Get() != Enemy)
		EngagementOrigin = Here;
	if (Enemy && CastChecked<IMobaCombatUnitInterface>(Enemy)->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Hero) &&
	    FVector::Dist2D(Here, EngagementOrigin) > LeashDistance &&
	    IMobaCombatUnitInterface::EdgeDistance(*Minion, *Enemy) > Range)
	{
		LeashedHero = Enemy;
		IgnoreHeroUntil = Now + 2.;
		Enemy = nullptr;
		EngagementOrigin = Here;
	}
	Target = Enemy;
	Board->SetValueAsObject(MobaBB::Goal, NextGoal(*Minion));
	Board->SetValueAsObject(MobaBB::Target, Enemy);
	Board->SetValueAsBool(MobaBB::InRange, Enemy && IMobaCombatUnitInterface::EdgeDistance(*Minion, *Enemy) <= Range);
}

void AMobaMinionAIController::AttackTarget()
{
	auto* Minion = Cast<AMobaMinionCharacter>(GetPawn());
	auto* Board = GetBlackboardComponent();
	auto* Enemy = GetCombatAimTarget();
	if (!HasAuthority() || !Board || !Minion || !Enemy || Board->GetValueAsObject(MobaBB::Target) != Enemy ||
	    Minion->IsMoveCommandBlocked() || IMobaCombatUnitInterface::EdgeDistance(*Minion, *Enemy) > Range)
		return;
	SampleStart = -1.;
	SidestepUntil = 0.;
	StopMovement();
	MoveGoal.Reset();
	Board->ClearValue(MobaBB::Destination);
	Minion->SetActorRotation(GetCombatAimDirection(*Minion).Rotation());
	const double Now = GetWorld()->GetTimeSeconds();
	auto* ASC = Cast<UMobaAbilitySystemComponent>(Minion->GetAbilitySystemComponent());
	if (ASC && Now >= NextAttack && ASC->TryActivateAbilityByInputTag(AttackInputTag))
	{
		++AttackCount;
		Minion->PlayAttack();
		NextAttack = Now + FMath::Max(AttackInterval, .1f) *
		                       (ASC->HasMatchingGameplayTag(MobaTags::State_Buff_MechFrenzy) ? .5f : 1.f);
	}
}

void AMobaMinionAIController::PushLane()
{
	auto* Unit = Cast<AMobaMinionCharacter>(GetPawn());
	auto* Board = GetBlackboardComponent();
	if (!HasAuthority() || !Board || !Unit || Unit->IsMoveCommandBlocked())
		return;
	// The service may have evaluated an enemy one tick before they entered brush.
	auto* Enemy = GetCombatAimTarget();
	auto* Goal = Enemy && Enemy == Board->GetValueAsObject(MobaBB::Target)
	                 ? Enemy
	                 : Cast<AActor>(Board->GetValueAsObject(MobaBB::Goal));
	if (IsValid(Goal))
		Advance(*Unit, *Goal, Goal == Enemy ? FMath::Max(5.f, Range - 40.f) : 60.f, GetWorld()->GetTimeSeconds());
}

void AMobaMinionAIController::Advance(APawn& Unit, AActor& Goal, float Acceptance, double Now)
{
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav || Now < SidestepUntil)
		return;
	const FVector Here = Unit.GetActorLocation();
	const FVector Center = Goal.GetActorLocation();
	const FVector Toward = (Center - Here).GetSafeNormal2D();
	const float Side = (Unit.GetUniqueID() & 1) ? 1.f : -1.f;
	FNavLocation Point;
	auto Move = [&](float Radius)
	{
		GetBlackboardComponent()->SetValueAsVector(MobaBB::Destination, Point.Location);
		return MoveToLocation(Point.Location, Radius, false, true, false, false, nullptr, true) !=
		       EPathFollowingRequestResult::Failed;
	};
	const bool Progress = SampleStart < 0. || FVector::Dist2D(Here, SampleLocation) >= 20.;
	if (Progress || Now - SampleStart >= .85)
	{
		SampleStart = Now;
		SampleLocation = Here;
		if (!Progress && Now >= NextAttack)
		{
			MoveGoal.Reset();
			EngageNearbyUntil = Now + AttackInterval;
			UE_LOG(LogTemp, Verbose, TEXT("Lane recovery %s goal=%s edge=%.1f range=%.1f"), *Unit.GetName(),
			       *Goal.GetName(), IMobaCombatUnitInterface::EdgeDistance(Unit, Goal), Range);
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(LaneSidestep), false, &Unit);
			const auto Space = FCollisionShape::MakeSphere(Unit.GetSimpleCollisionRadius() - 3.f);
			for (const float Turn : {35.f, -35.f, 60.f, -60.f})
			{
				const FVector Step = Toward.RotateAngleAxis(Turn * Side, FVector::UpVector) * 180.;
				if (Nav->ProjectPointToNavigation(Here + Step, Point, FVector(50, 50, 250)) &&
				    FVector::DotProduct(Point.Location - Here, Toward) > 55. &&
				    !GetWorld()->SweepTestByObjectType(Here, FVector(Point.Location.X, Point.Location.Y, Here.Z),
				                                       FQuat::Identity, FCollisionObjectQueryParams(ECC_MobaCreep),
				                                       Space, Query) &&
				    Move(12))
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
	if (auto* Structure = Cast<AMobaStructureBase>(&Goal))
	{
		const float Edge = Structure->GetCombatRadius() + Unit.GetSimpleCollisionRadius();
		const float Angle = Side * (10.f + 14.f * ((Unit.GetUniqueID() / 2) % 3));
		const auto Space = FCollisionShape::MakeSphere(Unit.GetSimpleCollisionRadius() - 2.f);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(LaneAttackPosition), false, &Unit);
		for (float Extra : {30.f, 50.f, 75.f, 95.f})
			for (float Fan : {Angle, -Angle, 0.f, 55.f, -55.f})
			{
				const FVector Spot = Center - Toward.RotateAngleAxis(Fan, FVector::UpVector) * (Edge + Extra);
				if (!Nav->ProjectPointToNavigation(Spot, Point, FVector(85, 85, 340)))
					continue;
				const double D = FVector::Dist2D(Point.Location, Center);
				if (D > Edge && D < Structure->GetCombatRadius() + Range - 12 &&
				    !GetWorld()->OverlapAnyTestByObjectType(
				        Point.Location + FVector(0, 0, Unit.GetSimpleCollisionHalfHeight()), FQuat::Identity,
				        FCollisionObjectQueryParams(ECC_MobaCreep), Space, Query) &&
				    Move(10))
					return;
			}
		if (Nav->ProjectPointToNavigation(Center - Toward * (Edge + 95), Point, FVector(180, 180, 350)))
			Move(10);
		return;
	}
	if (Nav->ProjectPointToNavigation(Center, Point, FVector(100, 100, 300)))
	{
		GetBlackboardComponent()->SetValueAsVector(MobaBB::Destination, Point.Location);
		if (&Goal == Target.Get())
			MoveToActor(&Goal, Acceptance, false, true, true, nullptr, true);
		else
			Move(Acceptance);
	}
}

float AMobaMinionAIController::PushDirection() const
{
	const auto* Unit = Cast<AMobaMinionCharacter>(GetPawn());
	const auto* Goal = MoveGoal.Get();
	if (!Unit || !Goal || (Target.IsValid() && !Goal->IsA<AMobaStructureBase>()))
		return 0.f;
	const float Forward = Unit->GetTeamTag() == MobaTags::Team_Blue ? 1.f : -1.f;
	return (Goal->GetActorLocation().X - Unit->GetActorLocation().X) * Forward > 60. ? Forward : 0.f;
}
