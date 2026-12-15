#include "Camera/MobaCameraRig.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"

AMobaCameraRig::AMobaCameraRig()
{
	SetReplicates(false);
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("CameraPivot")));
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeRotation(FRotator(-55.0f, -45.0f, 0.0f));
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
	const bool bCut = bSnap || FollowedPawn.Get() != Target ||
	                  FVector::DistSquared(CurrentLocation, TargetLocation) > FMath::Square(FollowCutDistance);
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
	FVector Next = GetActorLocation() + (Right * Direction.X + Forward * Direction.Y) * PanSpeed * DeltaSeconds;
	Next.X = FMath::Clamp(Next.X, -6200., 6200.);
	Next.Y = FMath::Clamp(Next.Y, -1650., 1650.);
	SetActorLocation(Next);
}

void AMobaCameraRig::AdjustZoom(float AxisValue)
{
	CameraBoom->TargetArmLength = FMath::Clamp(CameraBoom->TargetArmLength - AxisValue * ZoomStep, MinZoomLength,
	                                           FMath::Max(MinZoomLength, MaxZoomLength));
}

void AMobaCameraRig::ApplyTeamView(bool bRedTeam)
{
	FRotator Rotation = CameraBoom->GetRelativeRotation();
	Rotation.Yaw = BlueViewYaw + (bRedTeam ? OppositeTeamYawOffset : 0.f);
	CameraBoom->SetRelativeRotation(Rotation);
}

void AMobaCameraRig::ImpactKick(bool bHeavy)
{
	KickSize = bHeavy ? 10.f : 4.f;
	KickDuration = bHeavy ? .2f : .14f;
	KickStart = GetWorld()->GetTimeSeconds();
}
void AMobaCameraRig::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	float A = (GetWorld()->GetTimeSeconds() - KickStart) / KickDuration;
	if (A >= 0 && A < 1)
		OutResult.Location.Z += KickSize * (1 - A) * FMath::Sin(4 * PI * A);
}
