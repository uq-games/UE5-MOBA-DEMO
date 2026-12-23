#include "Framework/MobaClickMoveComponent.h"

#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/MobaMoveGoal.h"
#include "Framework/MobaPlayerController.h"
#include "GameFramework/Pawn.h"
#include "MobaGameplayTags.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Presentation/MobaMoveFeedback.h"
#include "Structure/MobaStructureBase.h"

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

	FMobaMoveGoal Click(Location);
	for (TActorIterator<AMobaStructureBase> It(World); It; ++It)
	{
		if (It->IsUnitDead())
			continue;
		const double HalfExtent = It->GetUnitTypeTag() == MobaTags::Unit_Structure_Nexus ? 150. : 105.;
		if (Click.TryStructure(Start, It->GetActorLocation(), HalfExtent))
			break;
	}

	FNavLocation Goal;
	FNavPathSharedPtr Path;
	for (int32 Attempt = 0; Attempt < Click.NumProbes(); ++Attempt)
	{
		const FVector Probe = Click.Probe(Attempt);
		if (!NavSystem->ProjectPointToNavigation(Probe, Goal, FVector(70, 70, 200), NavData) &&
		    !NavSystem->ProjectPointToNavigation(Probe, Goal, FVector(420, 420, 600), NavData))
			continue;
		if (!bForceRepath && PathPawn.Get() == ControlledPawn && LastProjectedMoveGoal.IsSet() &&
		    FVector::DistSquared(LastProjectedMoveGoal.GetValue(), Goal.Location) <
		        FMath::Square(ContinuousGoalChangeDistance))
			return;
		// Match FindPathToLocationSynchronously's nav-data context and default filter.
		// We consume points immediately and need no UNavigationPath UObject or observers.
		const FPathFindingQuery Query(NavData, *NavData, Start, Goal.Location);
		const FPathFindingResult Result = NavSystem->FindPathSync(Query, EPathFindingMode::Regular);
		if (Result.IsSuccessful() && Result.Path.IsValid() && Result.Path->IsValid() &&
		    Result.Path->GetPathPoints().Num() >= 2 && (!Click.IsStructure() || !Result.Path->IsPartial()))
		{
			Path = Result.Path;
			break;
		}
	}
	if (!Path)
	{
		UE_LOG(LogTemp, Warning, TEXT("No navigable path from %s to %s (query %s)"), *Start.ToString(),
		       *Location.ToString(), *Click.Probe(0).ToString());
		return;
	}
	if (bForceRepath)
		UE_LOG(LogTemp, Verbose, TEXT("Ground command from %s at %s projected %s"), *Start.ToString(),
		       *Location.ToString(), *Goal.Location.ToString());
	const auto& Points = Path->GetPathPoints();
	CachedPathPoints.Reset(Points.Num());
	for (const FNavPathPoint& Point : Points)
		CachedPathPoints.Add(Point.Location);
	LastProjectedMoveGoal = Goal.Location;
	if (PathPawn.Get() != ControlledPawn)
	{
		MoveDirection = FVector::ZeroVector;
	}
	PathPawn = ControlledPawn;
	CurrentPathIndex = 1;
	if (IsValid(MoveFeedback))
	{
		const FVector& Destination = CachedPathPoints.Last();
		if (bForceRepath)
			MoveFeedback->PlayClick(Destination, FVector::UpVector);
		const bool bRedirected = Path->IsPartial() ||
		    (!Click.IsStructure() && FVector::DistSquared2D(Destination, Location) > FMath::Square(PathAcceptanceRadius));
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
