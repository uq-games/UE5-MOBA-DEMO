#include "Framework/MobaClickMoveComponent.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Character/MobaHeroCharacter.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/MobaPlayerController.h"
#include "MobaGameplayTags.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Presentation/MobaMoveFeedback.h"
#include "Structure/MobaStructureBase.h"
#include "Vision/MobaVision.h"

UMobaClickMoveComponent::UMobaClickMoveComponent()
{
	BasicAttackInputTag = MobaTags::Ability_Attack_Basic;
}

void UMobaClickMoveComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetController().IsLocalController() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	GetWorld()->GetTimerManager().SetTimer(IdleTimer, this, &UMobaClickMoveComponent::ConsiderIdleAttack, .08f, true);
	if (!MoveFeedbackClass)
		return;
	FActorSpawnParameters Spawn;
	Spawn.Owner = GetOwner();
	Spawn.ObjectFlags |= RF_Transient;
	MoveFeedback =
	    GetWorld()->SpawnActor<AMobaMoveFeedback>(MoveFeedbackClass, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
}

void UMobaClickMoveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ChaseTimer);
		World->GetTimerManager().ClearTimer(IdleTimer);
	}
	if (IsValid(MoveFeedback))
	{
		MoveFeedback->Destroy();
	}
	MoveFeedback = nullptr;
	Super::EndPlay(EndPlayReason);
}

AMobaPlayerController& UMobaClickMoveComponent::GetController() const
{
	return *CastChecked<AMobaPlayerController>(GetOwner());
}

AActor* UMobaClickMoveComponent::GetAimTarget() const
{
	return CombatAimTarget.Get();
}

void UMobaClickMoveComponent::UpdateMovement(float DeltaTime)
{
	if (ChaseTimer.IsValid() && !IsChaseTargetValid())
	{
		CancelChase();
	}
	FollowCachedPath(DeltaTime);
}

void UMobaClickMoveComponent::StopAutoMove()
{
	if (APawn* ControlledPawn = PathPawn.Get(); ControlledPawn && ControlledPawn == GetController().GetPawn())
	{
		ControlledPawn->ConsumeMovementInputVector();
	}
	CachedPathPoints.Reset();
	LastProjectedMoveGoal.Reset();
	MoveDirection = FVector::ZeroVector;
	PathPawn.Reset();
	CurrentPathIndex = INDEX_NONE;
	if (MoveFeedback)
	{
		MoveFeedback->ClearDestination();
	}
}

void UMobaClickMoveComponent::OnMoveStarted()
{
	AttackMovePawn.Reset();
	UE_LOG(LogTemp, Verbose, TEXT("Move pressed allowed=%d"), CanIssueMoveCommand());
	CancelChase();
	AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	FHitResult Hit;
	if (Hero && GetController().TraceCombatCursor(*Hero, Hit))
	{
		AActor* Enemy = Hit.GetActor();
		if (IMobaCombatUnitInterface::CanAttack(Hero, Enemy))
		{
			if (!CanIssueMoveCommand())
			{
				bSuppressContinuousMove = true;
				return;
			}
			UE_LOG(LogTemp, Verbose, TEXT("Move command acquired %s"), *GetNameSafe(Enemy));
			StopAutoMove();
			OnMoveEnded();
			bSuppressContinuousMove = true;
			ChasePawn = Hero;
			ChaseTarget = Enemy;
			GetWorld()->GetTimerManager().SetTimer(ChaseTimer, this, &UMobaClickMoveComponent::UpdateChase,
			                                       ChaseUpdateInterval, true);
			UpdateChase();
			return;
		}
	}

	GetController().InterruptIdleAttack();
	bMoveInputHeld = true;
	bSuppressContinuousMove = false;
	IssueMoveToCursor(true);
}

void UMobaClickMoveComponent::OnMoveTriggered()
{
	if (!bSuppressContinuousMove)
	{
		IssueMoveToCursor(false);
	}
}

void UMobaClickMoveComponent::OnMoveEnded()
{
	bMoveInputHeld = false;
	if (MoveFeedback)
	{
		MoveFeedback->ClearCursorPreview();
	}
}

void UMobaClickMoveComponent::StartAttackMove()
{
	auto* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	FVector Point;
	if (!GetController().IsLocalController() || !Hero || Hero->IsHardMovementBlocked() ||
	    !ResolveGround(Point))
		return;
	CancelMoveCommand();
	AttackMovePawn = Hero;
	AttackMoveGoal = Point;
	bWaitingForTarget = true;
	ConsiderIdleAttack();
}

void UMobaClickMoveComponent::CancelMoveCommand()
{
	AttackMovePawn.Reset();
	bSuppressContinuousMove = true;
	CancelChase();
	StopAutoMove();
	OnMoveEnded();
}

bool UMobaClickMoveComponent::IsChaseTargetValid() const
{
	const AMobaCharacterBase* Hero = Cast<AMobaCharacterBase>(ChasePawn.Get());
	const AActor* Enemy = ChaseTarget.Get();
	return Hero && Hero == GetController().GetPawn() && !Hero->IsDead() &&
	       IMobaCombatUnitInterface::CanAttack(Hero, Enemy);
}

void UMobaClickMoveComponent::CancelChase()
{
	if (ChaseTimer.IsValid())
	{
		GetWorld()->GetTimerManager().ClearTimer(ChaseTimer);
		StopAutoMove();
	}
	ChaseTarget.Reset();
	ChasePawn.Reset();
}

void UMobaClickMoveComponent::UpdateChase()
{
	if (!IsChaseTargetValid())
	{
		CancelChase();
		return;
	}
	if (!CanIssueMoveCommand())
	{
		StopAutoMove();
		return;
	}

	AMobaHeroCharacter* Hero = CastChecked<AMobaHeroCharacter>(ChasePawn.Get());
	const AActor* Enemy = ChaseTarget.Get();
	UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	const UMobaGameplayAbility* BasicAttack = ASC ? ASC->GetAbilityByInputTag(BasicAttackInputTag) : nullptr;
	if (!BasicAttack || BasicAttack->GetCastRangeFor(*ASC) <= 0.0f)
	{
		CancelChase();
		return;
	}
	if (IMobaCombatUnitInterface::EdgeDistance(*Hero, *Enemy) <= BasicAttack->GetCastRangeFor(*ASC))
	{
		StopAutoMove();
		// The click authorizes one attack. GAS reads this direction synchronously
		// during local activation.
		TGuardValue<TWeakObjectPtr<AActor>> AimGuard(CombatAimTarget, ChaseTarget);
		if (ASC->TryActivateAbilityByInputTag(BasicAttackInputTag))
		{
			CancelMoveCommand();
		}
		return;
	}

	const float Radius = CastChecked<IMobaCombatUnitInterface>(Enemy)->GetCombatRadius();
	const float StandOff = FMath::Max(0.f, BasicAttack->GetCastRangeFor(*ASC) - PathAcceptanceRadius - 20.f);
	const FVector Approach = (Hero->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
	FVector Goal = Enemy->GetActorLocation() + Approach * (Radius + StandOff);
	Goal.Z = Hero->GetNavAgentLocation().Z;
	UpdatePathToLocation(*Hero, Goal, false);
}

void UMobaClickMoveComponent::UpdateMoveCursorPreview()
{
	if (!MoveFeedback || !bMoveInputHeld || bSuppressContinuousMove)
	{
		return;
	}

	// Use the current camera even on frames where the move command keeps its
	// cached path.
	FVector Point;
	if (CanIssueMoveCommand() && ResolveGround(Point))
	{
		MoveFeedback->ShowCursorPreview(Point, FVector::UpVector);
	}
	else
	{
		MoveFeedback->ClearCursorPreview();
	}
}

bool UMobaClickMoveComponent::ResolveGround(FVector& Out) const
{
	const APawn* Pawn = GetController().GetPawn();
	FVector Origin, Dir;
	if (!Pawn || !GetController().DeprojectMousePositionToWorld(Origin, Dir) || Dir.Z >= -.001)
		return false;
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Origin, Origin + Dir * 30000.,
	                                       FCollisionObjectQueryParams(ECC_WorldStatic),
	                                       FCollisionQueryParams(SCENE_QUERY_STAT(MobaGround), false, Pawn));
	for (const auto& Hit : Hits)
		if (Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("MobaWalkable")) &&
		    Hit.ImpactNormal.Z >= MinGroundNormalZ)
		{
			Out = Hit.ImpactPoint;
			return true;
		}
	Out = FMath::RayPlaneIntersection(Origin, Dir, FPlane(Pawn->GetNavAgentLocation(), FVector::UpVector));
	return !Out.ContainsNaN();
}

void UMobaClickMoveComponent::IssueMoveToCursor(bool bForceRepath)
{
	UWorld* World = GetWorld();
	if (!GetController().IsLocalController() || !World)
	{
		return;
	}
	if (!CanIssueMoveCommand())
	{
		StopAutoMove();
		return;
	}

	const float Now = World->GetTimeSeconds();
	if (!bForceRepath && LastRepathTime >= 0.0f && Now - LastRepathTime < ContinuousMoveRepathInterval)
	{
		return;
	}

	FVector Point;
	if (!ResolveGround(Point))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Move pressed without a ground ray"));
		return;
	}
	LastRepathTime = Now;
	UpdatePathToLocation(*GetController().GetPawn(), Point, bForceRepath);
}

void UMobaClickMoveComponent::UpdatePathToLocation(APawn& InPawn, const FVector& Location, bool bForceRepath)
{
	APawn* ControlledPawn = &InPawn;
	UWorld* World = GetWorld();
	const FVector Start = ControlledPawn->GetNavAgentLocation();
	UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	ANavigationData* NavData =
	    NavSystem ? NavSystem->GetNavDataForProps(ControlledPawn->GetNavAgentPropertiesRef(), Start) : nullptr;
	if (!IsValid(NavData))
	{
		if (!bLoggedMissingClientNavMesh)
		{
			UE_LOG(LogTemp, Warning,
			       TEXT("Click-to-move requires local navigation data. Check the map "
			            "NavMesh and Allow Client Side "
			            "Navigation."));
			bLoggedMissingClientNavMesh = true;
		}
		return;
	}

	FVector Query = Location;
	FVector Edge = FVector::ZeroVector;
	for (TActorIterator<AMobaStructureBase> It(World); It; ++It)
	{
		if (It->IsUnitDead())
			continue;
		const FVector Center = It->GetActorLocation();
		const FVector Offset = Location - Center;
		const float Half = It->GetUnitTypeTag() == MobaTags::Unit_Structure_Nexus ? 150.f : 105.f;
		if (FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)) > Half + 45.f)
			continue;
		FVector Outward = (Offset.Size2D() < Half * .55 ? Start - Center : Offset).GetSafeNormal2D();
		if (Outward.IsNearlyZero())
			Outward = FVector::ForwardVector;
		Query = Center + Outward * ((Half + 85.f) / FMath::Max(FMath::Abs(Outward.X), FMath::Abs(Outward.Y)));
		Query.Z = Start.Z;
		Edge = Outward;
		break;
	}
	FNavLocation Goal;
	const UNavigationPath* Path = nullptr;
	// A point projected inside an isolated polygon can be valid yet unreachable.
	// For a structure, try the adjacent walkable edge before giving up on the
	// click.
	for (int32 Attempt = 0; Attempt < (Edge.IsNearlyZero() ? 1 : 5); ++Attempt)
	{
		const FVector Tangent(-Edge.Y, Edge.X, 0);
		const float Side = (Attempt == 2 || Attempt == 3) ? (Attempt == 2 ? 96.f : -96.f) : 0.f;
		const FVector Probe = Query + Edge * (Attempt == 0 ? 0.f : Attempt == 4 ? 150.f : 65.f) + Tangent * Side;
		if (!NavSystem->ProjectPointToNavigation(Probe, Goal, FVector(70, 70, 200), NavData) &&
		    !NavSystem->ProjectPointToNavigation(Probe, Goal, FVector(420, 420, 600), NavData))
			continue;
		if (!bForceRepath && PathPawn.Get() == ControlledPawn && LastProjectedMoveGoal.IsSet() &&
		    FVector::DistSquared(LastProjectedMoveGoal.GetValue(), Goal.Location) <
		        FMath::Square(ContinuousGoalChangeDistance))
			return;
		Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, Start, Goal.Location, NavData);
		if (IsValid(Path) && Path->IsValid() && Path->PathPoints.Num() >= 2 &&
		    (Edge.IsNearlyZero() || !Path->IsPartial()))
			break;
		Path = nullptr;
	}
	if (!Path)
	{
		UE_LOG(LogTemp, Warning, TEXT("No navigable path from %s to %s (query %s)"), *Start.ToString(),
		       *Location.ToString(), *Query.ToString());
		return;
	}
	if (bForceRepath)
		UE_LOG(LogTemp, Verbose, TEXT("Ground command from %s at %s projected %s"), *Start.ToString(),
		       *Location.ToString(), *Goal.Location.ToString());
	CachedPathPoints = Path->PathPoints;
	LastProjectedMoveGoal = Goal.Location;
	if (PathPawn.Get() != ControlledPawn)
	{
		MoveDirection = FVector::ZeroVector;
	}
	PathPawn = ControlledPawn;
	CurrentPathIndex = 1;
	if (MoveFeedback)
	{
		const FVector& Destination = CachedPathPoints.Last();
		if (bForceRepath)
			MoveFeedback->PlayClick(Destination, FVector::UpVector);
		const bool bRedirected =
		    Path->IsPartial() || FVector::DistSquared2D(Destination, Location) > FMath::Square(PathAcceptanceRadius) &&
		                             Query.Equals(Location);
		MoveFeedback->ShowDestination(Destination, bRedirected, MinGroundNormalZ);
	}
}

void UMobaClickMoveComponent::FollowCachedPath(float DeltaTime)
{
	if (!CachedPathPoints.IsValidIndex(CurrentPathIndex))
	{
		return;
	}

	APawn* ControlledPawn = GetController().GetPawn();
	if (PathPawn.Get() != ControlledPawn || !CanIssueMoveCommand())
	{
		StopAutoMove();
		return;
	}

	const FVector PawnLocation = ControlledPawn->GetActorLocation();
	const float AcceptanceRadiusSquared = FMath::Square(PathAcceptanceRadius);
	while (CachedPathPoints.IsValidIndex(CurrentPathIndex))
	{
		const FVector ToWaypoint = CachedPathPoints[CurrentPathIndex] - PawnLocation;
		if (ToWaypoint.SizeSquared2D() > AcceptanceRadiusSquared)
		{
			const FVector DesiredDirection = ToWaypoint.GetSafeNormal2D();
			const bool bOpenFinalSegment = CurrentPathIndex == CachedPathPoints.Num() - 1 &&
			                               ToWaypoint.SizeSquared2D() > 4.0f * AcceptanceRadiusSquared;
			MoveDirection = bOpenFinalSegment ? SmoothMoveDirection(*ControlledPawn, DesiredDirection, DeltaTime)
			                                  : DesiredDirection;
			ControlledPawn->AddMovementInput(MoveDirection);
			return;
		}
		++CurrentPathIndex;
	}

	AttackMovePawn.Reset();
	StopAutoMove();
}

FVector UMobaClickMoveComponent::SmoothMoveDirection(const APawn& ControlledPawn, const FVector& DesiredDirection,
                                                     float DeltaTime)
{
	if (MoveDirection.IsNearlyZero())
	{
		return DesiredDirection;
	}

	const double DesiredYaw = DesiredDirection.Rotation().Yaw;
	const double YawError = FMath::FindDeltaAngleDegrees(DesiredYaw, MoveDirection.Rotation().Yaw);
	const double Lag = FMath::Clamp(YawError * FMath::Exp(-SteeringResponse * DeltaTime), -MaxSteeringLagDegrees,
	                                MaxSteeringLagDegrees);
	if (FMath::Abs(Lag) < 0.5)
	{
		return DesiredDirection;
	}

	const FVector SteeredDirection = FRotator(0.0f, DesiredYaw + Lag, 0.0f).Vector();
	const FVector Start = ControlledPawn.GetNavAgentLocation();
	const double LookAhead = FMath::Max(100.0, ControlledPawn.GetVelocity().Size2D() * 0.3);
	FVector NavHit;
	// Preserve the original route near walls or the edge of the navigation mesh.
	const bool bBlocked = UNavigationSystemV1::NavigationRaycast(this, Start, Start + SteeredDirection * LookAhead,
	                                                             NavHit, nullptr, &GetController());
	return bBlocked ? DesiredDirection : SteeredDirection;
}

bool UMobaClickMoveComponent::CanIssueMoveCommand() const
{
	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	return IsValid(Hero) && !Hero->IsMoveCommandBlocked();
}

void UMobaClickMoveComponent::MoveFromPeek(FVector Fallback)
{
	if (!GetController().IsLocalController() || !CanIssueMoveCommand())
		return;
	CancelMoveCommand();
	APawn* Pawn = GetController().GetPawn();
	FVector Point;
	// A pointer captured by Slate can be outside the viewport. Prefer the same
	// ground ray as an ordinary right click, then use the point being inspected.
	if (!ResolveGround(Point))
		Point = Fallback;
	UpdatePathToLocation(*Pawn, Point, true);
	if (!LastProjectedMoveGoal.IsSet() && !Point.Equals(Fallback))
		UpdatePathToLocation(*Pawn, Fallback, true);
}

bool UMobaClickMoveComponent::YieldToManualInput()
{
	if (!bIdleAttackActive)
		return false;
	bIdleAttackActive = false;
	auto* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	if (!ASC || Hero->MovingBySkill())
		return false;
	if (Hero->RecoveryClip)
	{
		Hero->CancelRecovery();
		// The server must release its montage too before it validates the next cast.
		return true;
	}
	if (auto* Basic = Cast<UMobaTargetedMontageAbility>(ASC->ActiveInput(BasicAttackInputTag));
	    Basic && Basic->CanRetreatBeforeContact())
	{
		Basic->K2_CancelAbility();
		return true;
	}
	return false;
}

bool UMobaClickMoveComponent::ManualStrike()
{
	TGuardValue<bool> Mode(bManualStrike, true);
	ConsiderIdleAttack();
	return bIdleAttackActive;
}

void UMobaClickMoveComponent::ConsiderIdleAttack()
{
	using namespace MobaTags;
	auto& PC = GetController();
	auto* Hero = Cast<AMobaHeroCharacter>(PC.GetPawn());
	auto* ASC = IsValid(Hero) ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	if (!ASC || ASC->GetAvatarActor() != Hero || !Hero->IsLocallyControlled() || !PC.IsLocalController() ||
	    !Hero->IsTargetableForCombat())
	{
		bIdleAttackActive = false;
		AttackMovePawn.Reset();
		return;
	}
	const bool bAdvancing = AttackMovePawn.Get() == Hero;
	if (!ASC->ActiveInput(BasicAttackInputTag))
		bIdleAttackActive = false;
	if (bIdleAttackActive || (!bManualStrike && !bAdvancing && (!bAutoAttack || ASC->WaitingForFollowUp() || PathPawn.IsValid() ||
	    Hero->GetVelocity().SizeSquared2D() > FMath::Square(85.f))) || (!bManualStrike && (PC.HasSkillPreview() || PC.HasBufferedInput())) ||
	    Hero->IsHardMovementBlocked() || Hero->MovingBySkill() || ChaseTimer.IsValid() || bMoveInputHeld ||
	    ASC->HasMatchingGameplayTag(State_Ability_Recalling) || ASC->HasMatchingGameplayTag(State_Combat_Casting))
		return;
	const auto* Vision = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	const auto* Attack = ASC->GetAbilityByInputTag(BasicAttackInputTag);
	if (!Attack || !Vision)
		return;
	for (const auto& Spec : ASC->GetActivatableAbilities())
		if (Spec.IsActive())
			return;
	// An A order owns a destination independently of the current path segment. Repath once
	// after losing the target, including when entering brush. Never acquire inside brush.
	auto Resume = [&]()
	{
		if (bAdvancing && (bWaitingForTarget || !PathPawn.IsValid()) && CanIssueMoveCommand())
		{
			bWaitingForTarget = false;
			UpdatePathToLocation(*Hero, AttackMoveGoal, true);
			if (!PathPawn.IsValid())
				AttackMovePawn.Reset();
		}
	};
	if (!bManualStrike && (ASC->HasMatchingGameplayTag(State_InBush) || Vision->BushAt(Hero->GetActorLocation()) >= 0))
	{
		Resume();
		return;
	}
	const float Range = Attack->GetCastRangeFor(*ASC);
	AActor* Best = nullptr;
	int32 Priority = MAX_int32;
	float BestDistance = MAX_flt;
	for (const auto& Weak : Vision->Units)
	{
		auto* Enemy = Weak.IsValid() ? Weak->GetOwner() : nullptr;
		if (!IsValid(Enemy) || Enemy == Hero || Enemy->IsHidden() || !UMobaVisionSubsystem::CanSee(Hero, Enemy) ||
		    !IMobaCombatUnitInterface::CanAttack(Hero, Enemy))
			continue;
		const float Distance = IMobaCombatUnitInterface::EdgeDistance(*Hero, *Enemy);
		if (Distance > Range)
			continue;
		const auto Type = CastChecked<IMobaCombatUnitInterface>(Enemy)->GetUnitTypeTag();
		int32 Rank = 4;
		if (Type.MatchesTag(Unit_Hero))
			Rank = 0;
		else if (Type.MatchesTag(Unit_Minion) || Type.MatchesTag(Unit_Summon))
		{
			const auto* Unit = Cast<AMobaCharacterBase>(Enemy);
			const auto* Stats = Unit ? Unit->GetAttributeSet() : nullptr;
			Rank = Stats && Stats->GetHealth() <= Stats->GetMaxHealth() * .3f ? 1 : 2;
		}
		else if (Type.MatchesTag(Unit_Neutral))
			Rank = 3;
		else if (!Type.MatchesTag(Unit_Structure))
			continue;
		if (Rank < Priority || (Rank == Priority && Distance < BestDistance))
		{
			Best = Enemy;
			BestDistance = Distance;
			Priority = Rank;
		}
	}
	if (!Best)
	{
		Resume();
		return;
	}
	if (bManualStrike)
		CancelMoveCommand();
	if (!bManualStrike && bAdvancing && !bWaitingForTarget)
	{
		StopAutoMove();
		bWaitingForTarget = true;
	}
	if (!ASC->CanActivateAbilityByInputTag(BasicAttackInputTag))
		return;
	TGuardValue<TWeakObjectPtr<AActor>> Aim(CombatAimTarget, TWeakObjectPtr<AActor>(Best));
	bIdleAttackActive = ASC->TryActivateAbilityByInputTag(BasicAttackInputTag);
}
