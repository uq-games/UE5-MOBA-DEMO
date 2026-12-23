#include "Framework/MobaCombatCursor.h"

#include "Combat/MobaCombatUnitInterface.h"
#include "GameFramework/Pawn.h"
#include "Framework/MobaLocalTargeting.h"
#include "CollisionQueryParams.h"
#include "Combat/MobaCollision.h"
#include "Engine/World.h"
#include "Framework/MobaPlayerController.h"

bool FMobaCombatCursor::Resolve(FVector& Point, AActor*& Target, float AssistRange, FVector* OutDirection) const
{
	FHitResult Hit;
	const bool bHit = Trace(Hit) && Hit.bBlockingHit;
	// A buffered cast records the raw direction and the assisted target from the same trace.
	if (OutDirection)
		*OutDirection = ResolveDirection(&Hit);
	if (bHit)
	{
		Target = Hit.GetActor();
		Point = Hit.ImpactPoint;
		if (AssistRange > 0)
			Target = MobaLocalTargeting::Assist(Hero, Point, Target, AssistRange);
		return true;
	}
	FVector From, Dir;
	if (!Controller.DeprojectMousePositionToWorld(From, Dir) || Dir.Z >= -.001)
		return false;
	Point = From + Dir * ((Hero.GetActorLocation().Z - From.Z) / Dir.Z);
	Target = AssistRange > 0 && !Point.ContainsNaN() ? MobaLocalTargeting::Assist(Hero, Point, nullptr, AssistRange)
	                                                 : nullptr;
	return !Point.ContainsNaN();
}

FVector FMobaCombatCursor::Direction() const
{
	return ResolveDirection(nullptr);
}

FVector FMobaCombatCursor::ResolveDirection(const FHitResult* Sample) const
{
	if (const AActor* Target = Controller.GetCombatAimTarget())
	{
		const FVector Direction = (Target->GetActorLocation() - Hero.GetActorLocation()).GetSafeNormal2D();
		if (!Direction.IsNearlyZero())
		{
			return Direction;
		}
	}
	FHitResult CursorHit;
	if (!Sample)
	{
		Trace(CursorHit);
		Sample = &CursorHit;
	}
	const FHitResult& Hit = *Sample;
	if (Hit.bBlockingHit)
	{
		const AActor* CursorCharacter = Cast<IMobaCombatUnitInterface>(Hit.GetActor()) ? Hit.GetActor() : nullptr;
		const FVector AimPoint = IsValid(CursorCharacter) && CursorCharacter != &Hero
		                             ? CursorCharacter->GetActorLocation()
		                             : FVector(Hit.ImpactPoint);
		const FVector ToCursor = AimPoint - Hero.GetActorLocation();
		if (!ToCursor.ContainsNaN())
		{
			const FVector Direction = ToCursor.GetSafeNormal2D();
			if (!Direction.IsNearlyZero())
			{
				return Direction;
			}
		}
	}

	const FVector Forward = Hero.GetActorForwardVector().GetSafeNormal2D();
	return Forward.IsNearlyZero() ? FVector::ForwardVector : Forward;
}

bool FMobaCombatCursor::Trace(FHitResult& Hit) const
{
	const UWorld* World = Controller.GetWorld();
	if (!World || !Controller.IsLocalController() || Controller.GetPawn() != &Hero)
	{
		return false;
	}

	FVector Origin, Direction;
	if (!Controller.DeprojectMousePositionToWorld(Origin, Direction))
	{
		return false;
	}
	// Decorative level meshes can surround a building's clickable combat capsule.
	const FVector End = Origin + Direction * Controller.HitResultTraceDistance;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(MobaCombatCursor), false, &Hero);
	const auto Types = MobaCollision::CombatUnitObjects();
	TArray<FHitResult> Candidates;
	World->LineTraceMultiByObjectType(Candidates, Origin, End, Types, Query);
	for (const FHitResult& Candidate : Candidates)
	{
		if (MobaLocalTargeting::CanSelect(Hero, Candidate.GetActor()))
		{
			Hit = Candidate;
			return true;
		}
	}
	return Controller.GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit);
}
