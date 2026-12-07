#include "Camera/MobaCameraRig.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"

namespace
{
	constexpr float FollowResponse = 12.0f;
	constexpr float FollowCutDistance = 1200.0f;
	constexpr float PanSpeed = 1800.0f;
	constexpr float MinZoomLength = 800.0f;
	constexpr float MaxZoomLength = 2000.0f;
	constexpr float ZoomStep = 120.0f;
}

AMobaCameraRig::AMobaCameraRig()
{
	SetReplicates(false);
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("CameraPivot")));
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeRotation(FRotator(-55.0f, -90.0f, 0.0f));
	CameraBoom->TargetArmLength = 1350.0f;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bUsePawnControlRotation = false;

	TopDownCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
	TopDownCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCamera->bUsePawnControlRotation = false;
}

void AMobaCameraRig::FollowPawn(const APawn* Target, float DeltaSeconds, bool bSnap)
{
	if (!Target)
	{
		FollowedPawn.Reset();
		return;
	}

	const FVector TargetLocation = Target->GetActorLocation();
	const FVector CurrentLocation = GetActorLocation();
	const bool bCut = bSnap || FollowedPawn.Get() != Target
		|| FVector::DistSquared(CurrentLocation, TargetLocation) > FMath::Square(FollowCutDistance);
	FollowedPawn = Target;

	const float FollowAlpha = bCut ? 1.0f : 1.0f - FMath::Exp(-FollowResponse * DeltaSeconds);
	SetActorLocation(FMath::Lerp(CurrentLocation, TargetLocation, FollowAlpha));
}

void AMobaCameraRig::Pan(FVector2D ScreenDirection, float DeltaSeconds)
{
	if (ScreenDirection.IsNearlyZero())
	{
		return;
	}

	const FVector2D Direction = ScreenDirection.GetClampedToMaxSize(1.0f);
	const FVector Forward = CameraBoom->GetForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	AddActorWorldOffset((Right * Direction.X + Forward * Direction.Y) * PanSpeed * DeltaSeconds);
}

void AMobaCameraRig::AdjustZoom(float AxisValue)
{
	CameraBoom->TargetArmLength = FMath::Clamp(CameraBoom->TargetArmLength - AxisValue * ZoomStep, MinZoomLength, MaxZoomLength);
}
