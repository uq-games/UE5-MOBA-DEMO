#include "Camera/MobaCameraControlComponent.h"
#include "Camera/MobaCameraRig.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "MobaGameplayTags.h"

void UMobaCameraControlComponent::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (!Controller || !Controller->IsLocalController() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FActorSpawnParameters Spawn;
	Spawn.Owner = Controller;
	Spawn.ObjectFlags |= RF_Transient;
	UClass* RigClass = CameraRigClass ? CameraRigClass.Get() : AMobaCameraRig::StaticClass();
	CameraRig =
	    GetWorld()->SpawnActor<AMobaCameraRig>(RigClass, Controller->GetFocalLocation(), FRotator::ZeroRotator, Spawn);
	UpdateView(GetLivingTarget(), 0.0f);
}

void UMobaCameraControlComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(CameraRig))
	{
		CameraRig->Destroy();
	}
	CameraRig = nullptr;
	Super::EndPlay(EndPlayReason);
}

void UMobaCameraControlComponent::BindInput(UEnhancedInputComponent& Input, const UInputAction* ZoomAction)
{
	if (ZoomAction)
	{
		Input.BindAction(ZoomAction, ETriggerEvent::Triggered, this, &UMobaCameraControlComponent::OnZoom);
	}
	if (ToggleCameraLockAction)
	{
		Input.BindAction(ToggleCameraLockAction, ETriggerEvent::Started, this,
		                 &UMobaCameraControlComponent::ToggleCameraLock);
	}
	if (RecenterCameraAction)
	{
		Input.BindAction(RecenterCameraAction, ETriggerEvent::Started, this,
		                 &UMobaCameraControlComponent::RecenterCamera);
	}
	if (CameraPanAction)
	{
		Input.BindAction(CameraPanAction, ETriggerEvent::Triggered, this, &UMobaCameraControlComponent::OnPan);
		Input.BindAction(CameraPanAction, ETriggerEvent::Completed, this, &UMobaCameraControlComponent::ClearPan);
		Input.BindAction(CameraPanAction, ETriggerEvent::Canceled, this, &UMobaCameraControlComponent::ClearPan);
	}
}

void UMobaCameraControlComponent::UpdateView(const APawn* LivingTarget, float DeltaSeconds)
{
	if (!IsValid(CameraRig))
	{
		return;
	}
	APlayerController* Controller = CastChecked<APlayerController>(GetOwner());
	if (const auto* State = Controller->GetPlayerState<AMobaPlayerState>())
	{
		const FGameplayTag Team = State->GetTeamTag();
		if (Team.IsValid() && Team != AppliedTeam)
		{
			AppliedTeam = Team;
			CameraRig->ApplyTeamView(Team == MobaTags::Team_Red);
		}
	}
	const APawn* Target = bLockCameraToHero ? LivingTarget : nullptr;
	if (bMinimapPeeking || (bReturning && Target))
	{
		const FVector Goal = bMinimapPeeking ? PeekTarget : Target->GetActorLocation();
		CameraRig->SetActorLocation(FMath::VInterpTo(CameraRig->GetActorLocation(), Goal, DeltaSeconds, 16.f));
		if (!bMinimapPeeking && FVector::Dist(CameraRig->GetActorLocation(), Goal) < 10)
			bReturning = false;
	}
	else
	{
		CameraRig->FollowPawn(Target, DeltaSeconds);
		if (!Target)
			CameraRig->Pan(PanInputDirection, DeltaSeconds);
	}
	if (Controller->GetViewTarget() != CameraRig)
	{
		Controller->SetViewTarget(CameraRig);
	}
}

const APawn* UMobaCameraControlComponent::GetLivingTarget() const
{
	const APlayerController* Controller = CastChecked<APlayerController>(GetOwner());
	const AMobaCharacterBase* Pawn = Cast<AMobaCharacterBase>(Controller->GetPawn());
	return IsValid(Pawn) && !Pawn->IsDead() ? Pawn : nullptr;
}

void UMobaCameraControlComponent::BeginMinimapPeek(FVector Point)
{
	if (IsValid(CameraRig) && !Point.ContainsNaN())
	{
		bMinimapPeeking = true;
		PeekTarget = Point;
		bReturning = false;
	}
}
void UMobaCameraControlComponent::EndMinimapPeek()
{
	if (bMinimapPeeking)
		bReturning = bLockCameraToHero;
	bMinimapPeeking = false;
}

void UMobaCameraControlComponent::ToggleCameraLock()
{
	if (CameraRig && GetLivingTarget())
	{
		bLockCameraToHero = !bLockCameraToHero;
	}
}

void UMobaCameraControlComponent::RecenterCamera()
{
	if (const APawn* Target = GetLivingTarget(); CameraRig && Target)
	{
		bMinimapPeeking = bReturning = false;
		bLockCameraToHero = true;
		CameraRig->FollowPawn(Target, 0.0f, true);
	}
}

void UMobaCameraControlComponent::OnZoom(const FInputActionValue& Value)
{
	if (CameraRig)
	{
		CameraRig->AdjustZoom(Value.Get<float>());
	}
}

void UMobaCameraControlComponent::OnPan(const FInputActionValue& Value)
{
	PanInputDirection = Value.Get<FVector2D>();
}

void UMobaCameraControlComponent::ClearPan()
{
	PanInputDirection = FVector2D::ZeroVector;
}
