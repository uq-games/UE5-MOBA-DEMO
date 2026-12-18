#include "Camera/MobaCameraRig.h"
#include "Engine/World.h"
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
	CameraBoom->TargetArmLength = MaxZoomLength;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bUsePawnControlRotation = false;

	TopDownCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
	TopDownCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCamera->bUsePawnControlRotation = false;
}

void AMobaCameraRig::BeginPlay()
{
	Super::BeginPlay();
	CameraBoom->TargetArmLength = ZoomGoal = MaxZoomLength;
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
	ZoomGoal = FMath::Clamp((bZooming ? ZoomGoal : CameraBoom->TargetArmLength) - AxisValue * ZoomStep, MinZoomLength,
	                        FMath::Max(MinZoomLength, MaxZoomLength));
	bZooming = true;
}

void AMobaCameraRig::ApplyTeamView(bool bRedTeam)
{
	FRotator Rotation = CameraBoom->GetRelativeRotation();
	Rotation.Yaw = BlueViewYaw + (bRedTeam ? OppositeTeamYawOffset : 0.f);
	CameraBoom->SetRelativeRotation(Rotation);
}

void AMobaCameraRig::ImpactKick(bool bHeavy)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bHeavy && KickSize > 20 && Now - KickStart < .16)
		return;
	KickSize = bHeavy ? 36.f : 16.f;
	KickDuration = bHeavy ? .27f : .16f;
	KickStart = Now;
}
void AMobaCameraRig::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	if (bZooming)
	{
		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, ZoomGoal, DeltaTime, 16.f);
		if (FMath::IsNearlyEqual(CameraBoom->TargetArmLength, ZoomGoal, .5f))
		{
			CameraBoom->TargetArmLength = ZoomGoal;
			bZooming = false;
		}
	}
	Super::CalcCamera(DeltaTime, OutResult);
	const float A = (GetWorld()->GetTimeSeconds() - KickStart) / KickDuration;
	ImpactOffset = FVector::ZeroVector;
	ImpactFOV = 0;
	if (A < 0 || A >= 1)
		return;
	const FVector Forward = OutResult.Rotation.Vector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float Fade = FMath::Square(1.f - A);
	const float X = .74f * FMath::Cos(7.f * PI * A) + .16f * FMath::Sin(13.f * PI * A);
	const float Y = .61f * FMath::Sin(5.f * PI * A + .95f);
	ImpactOffset = (Right * X + Forward * Y) * KickSize * Fade;
	ImpactFOV = KickSize > 20 ? -2.15f * Fade * FMath::Cos(3.f * PI * A) : 0.f;
	OutResult.Location += ImpactOffset;
	OutResult.FOV += ImpactFOV;
}
