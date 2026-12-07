#include "Framework/MobaPlayerController.h"
#include "AbilitySystem/Abilities/MobaGA_BasicAttack.h"
#include "AbilitySystem/Abilities/MobaGA_SkillQ.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Camera/MobaCameraRig.h"
#include "Character/MobaHeroCharacter.h"
#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/MobaPlayerState.h"
#include "GameplayTagContainer.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "MobaGameplayTags.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Presentation/MobaMoveFeedback.h"
#include "UI/MobaHUDWidget.h"

namespace
{
	constexpr float ContinuousGoalChangeDistance = 80.0f;
	constexpr double SteeringResponse = 10.0;
	constexpr double MaxSteeringLagDegrees = 32.0;
	constexpr float ChaseUpdateInterval = 0.15f;
}

AMobaPlayerController::AMobaPlayerController()
{
	bAutoManageActiveCameraTarget = false;
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	BattleHUDClass = UMobaHUDWidget::StaticClass();
}

void AMobaPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FActorSpawnParameters LocalActorSpawnParameters;
	LocalActorSpawnParameters.Owner = this;
	LocalActorSpawnParameters.ObjectFlags |= RF_Transient;
	CameraRig = GetWorld()->SpawnActor<AMobaCameraRig>(GetFocalLocation(), FRotator::ZeroRotator, LocalActorSpawnParameters);
	if (CameraRig)
	{
		CameraRig->FollowPawn(GetLivingCameraTarget(), 0.0f);
		SetViewTarget(CameraRig);
	}
	MoveFeedback = GetWorld()->SpawnActor<AMobaMoveFeedback>(FVector::ZeroVector, FRotator::ZeroRotator, LocalActorSpawnParameters);
	if (BattleHUDClass)
	{
		BattleHUD = CreateWidget<UMobaHUDWidget>(this, BattleHUDClass);
		if (BattleHUD)
		{
			BattleHUD->SetVisibility(ESlateVisibility::HitTestInvisible);
			BattleHUD->AddToViewport();
		}
	}

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (IsValid(InputSubsystem) && IsValid(DefaultMappingContext))
	{
		InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void AMobaPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelChase();
	if (BattleHUD)
	{
		BattleHUD->RemoveFromParent();
		BattleHUD = nullptr;
	}
	if (CameraMappingContext)
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			InputSubsystem->RemoveMappingContext(CameraMappingContext);
		}
	}
	if (IsValid(CameraRig))
	{
		CameraRig->Destroy();
		CameraRig = nullptr;
	}
	if (IsValid(MoveFeedback))
	{
		MoveFeedback->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void AMobaPlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	if (IsLocalController() && BattleHUD)
	{
		BattleHUD->BindToPlayerState(GetPlayerState<AMobaPlayerState>());
	}
}

void AMobaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!IsValid(EnhancedInput))
	{
		return;
	}

	if (IsValid(MoveAction))
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Started, this, &AMobaPlayerController::OnMoveStarted);
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMobaPlayerController::OnMoveTriggered);
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &AMobaPlayerController::OnMoveEnded);
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AMobaPlayerController::OnMoveEnded);
	}
	if (IsValid(ZoomAction))
	{
		EnhancedInput->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &AMobaPlayerController::OnZoomTriggered);
	}
	if (IsValid(StopMoveAction))
	{
		EnhancedInput->BindAction(StopMoveAction, ETriggerEvent::Started, this, &AMobaPlayerController::OnStopMoveStarted);
	}
	if (IsValid(BasicAttackAction))
	{
		EnhancedInput->BindAction(BasicAttackAction, ETriggerEvent::Started, this, &AMobaPlayerController::OnBasicAttackStarted);
	}
	if (IsValid(SkillQAction))
	{
		EnhancedInput->BindAction(SkillQAction, ETriggerEvent::Started, this, &AMobaPlayerController::OnSkillQStarted);
		EnhancedInput->BindAction(SkillQAction, ETriggerEvent::Completed, this, &AMobaPlayerController::OnSkillQCompleted);
		EnhancedInput->BindAction(SkillQAction, ETriggerEvent::Canceled, this, &AMobaPlayerController::OnSkillQCanceled);
	}
	BindCameraInput(*EnhancedInput);
}

void AMobaPlayerController::BindCameraInput(UEnhancedInputComponent& EnhancedInput)
{
	if (!CameraMappingContext)
	{
		UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
		if (!InputSubsystem)
		{
			return;
		}

		CameraMappingContext = NewObject<UInputMappingContext>(this);
		ToggleCameraAction = NewObject<UInputAction>(this);
		RecenterCameraAction = NewObject<UInputAction>(this);
		CameraMappingContext->MapKey(ToggleCameraAction, EKeys::Y);
		CameraMappingContext->MapKey(RecenterCameraAction, EKeys::SpaceBar);
		InputSubsystem->AddMappingContext(CameraMappingContext, 0);
	}

	EnhancedInput.BindAction(ToggleCameraAction, ETriggerEvent::Started, this, &AMobaPlayerController::ToggleCameraLock);
	EnhancedInput.BindAction(RecenterCameraAction, ETriggerEvent::Started, this, &AMobaPlayerController::RecenterCamera);
}

void AMobaPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (IsLocalController())
	{
		if (ChaseTimer.IsValid() && !IsChaseTargetValid())
		{
			CancelChase();
		}
		FollowCachedPath(DeltaTime);
	}
}

void AMobaPlayerController::UpdateCameraManager(float DeltaSeconds)
{
	if (CameraRig)
	{
		const APawn* Target = bLockCameraToHero ? GetLivingCameraTarget() : nullptr;
		CameraRig->FollowPawn(Target, DeltaSeconds);
		if (!Target)
		{
			const FVector2D ScreenDirection(
				static_cast<int32>(IsInputKeyDown(EKeys::Right)) - static_cast<int32>(IsInputKeyDown(EKeys::Left)),
				static_cast<int32>(IsInputKeyDown(EKeys::Up)) - static_cast<int32>(IsInputKeyDown(EKeys::Down)));
			CameraRig->Pan(ScreenDirection, DeltaSeconds);
		}
		if (GetViewTarget() != CameraRig)
		{
			SetViewTarget(CameraRig);
		}
	}
	Super::UpdateCameraManager(DeltaSeconds);
	UpdateMoveCursorPreview();
	UpdateSkillQPreview();
}

void AMobaPlayerController::StopAutoMove()
{
	if (APawn* ControlledPawn = PathPawn.Get(); ControlledPawn && ControlledPawn == GetPawn())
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

void AMobaPlayerController::OnMoveStarted()
{
	CancelChase();
	AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	FHitResult Hit;
	if (CanIssueMoveCommand() && Hero && TraceCombatCursor(*Hero, Hit))
	{
		AMobaCharacterBase* Enemy = Cast<AMobaCharacterBase>(Hit.GetActor());
		if (Hero->IsHostileTo(Enemy) && !Enemy->IsDead())
		{
			StopAutoMove();
			OnMoveEnded();
			bSuppressContinuousMove = true;
			ChasePawn = Hero;
			ChaseTarget = Enemy;
			GetWorldTimerManager().SetTimer(ChaseTimer, this, &AMobaPlayerController::UpdateChase, ChaseUpdateInterval, true);
			UpdateChase();
			return;
		}
	}

	bMoveInputHeld = true;
	bSuppressContinuousMove = false;
	IssueMoveToCursor(true);
}

void AMobaPlayerController::OnMoveTriggered()
{
	if (!bSuppressContinuousMove)
	{
		IssueMoveToCursor(false);
	}
}

void AMobaPlayerController::OnMoveEnded()
{
	bMoveInputHeld = false;
	if (MoveFeedback)
	{
		MoveFeedback->ClearCursorPreview();
	}
}

void AMobaPlayerController::OnStopMoveStarted()
{
	bSuppressContinuousMove = true;
	CancelChase();
	StopAutoMove();
	OnMoveEnded();
}

void AMobaPlayerController::OnZoomTriggered(const FInputActionValue& Value)
{
	if (CameraRig)
	{
		CameraRig->AdjustZoom(Value.Get<float>());
	}
}

void AMobaPlayerController::OnBasicAttackStarted()
{
	TryActivateHeroAbilityByTag(MobaTags::Ability_Attack_Basic);
}

void AMobaPlayerController::OnSkillQStarted()
{
	bSkillQPressed = IsLocalController() && GetLivingCameraTarget();
}

void AMobaPlayerController::OnSkillQCompleted()
{
	const bool bShouldCast = bSkillQPressed;
	OnSkillQCanceled();
	if (bShouldCast)
	{
		TryActivateHeroAbilityByTag(MobaTags::Ability_Skill_Q);
	}
}

void AMobaPlayerController::OnSkillQCanceled()
{
	bSkillQPressed = false;
	if (MoveFeedback)
	{
		MoveFeedback->HideSkillRange();
	}
}

bool AMobaPlayerController::TryActivateHeroAbilityByTag(const FGameplayTag& InputTag)
{
	AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	if (!IsLocalController() || !IsValid(Hero) || Hero->IsMovementBlocked())
	{
		return false;
	}

	if (UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
		ASC && ASC->TryActivateAbilityByInputTag(InputTag))
	{
		bSuppressContinuousMove = true;
		CancelChase();
		StopAutoMove();
		OnMoveEnded();
		return true;
	}
	return false;
}

FVector AMobaPlayerController::GetCombatAimDirection(const APawn& Hero) const
{
	FHitResult Hit;
	if (const AMobaCharacterBase* Target = CombatAimTarget.Get())
	{
		const FVector Direction = (Target->GetActorLocation() - Hero.GetActorLocation()).GetSafeNormal2D();
		if (!Direction.IsNearlyZero())
		{
			return Direction;
		}
	}
	if (TraceCombatCursor(Hero, Hit))
	{
		const AMobaCharacterBase* CursorCharacter = Cast<AMobaCharacterBase>(Hit.GetActor());
		const FVector AimPoint = IsValid(CursorCharacter) && CursorCharacter != &Hero
			? CursorCharacter->GetActorLocation() : Hit.ImpactPoint;
		const FVector ToCursor = AimPoint - Hero.GetActorLocation();
		if (Hit.bBlockingHit && !ToCursor.ContainsNaN())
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

bool AMobaPlayerController::TraceCombatCursor(const APawn& Hero, FHitResult& Hit) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsLocalController() || GetPawn() != &Hero)
	{
		return false;
	}

	const bool bHitVisibility = GetHitResultUnderCursorByChannel(
		UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit) && Hit.bBlockingHit;
	FVector Origin = Hit.TraceStart;
	FVector End = Hit.ImpactPoint;
	if (!bHitVisibility)
	{
		FVector Direction;
		if (!DeprojectMousePositionToWorld(Origin, Direction))
		{
			return false;
		}
		End = Origin + Direction * HitResultTraceDistance;
	}

	FHitResult PawnHit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(MobaCombatCursor), false, &Hero);
	if (World->LineTraceSingleByObjectType(PawnHit, Origin, End, FCollisionObjectQueryParams(ECC_Pawn), Query))
	{
		if (const AMobaCharacterBase* Target = Cast<AMobaCharacterBase>(PawnHit.GetActor()); Target && !Target->IsDead())
		{
			Hit = PawnHit;
			return true;
		}
	}
	return bHitVisibility;
}

bool AMobaPlayerController::IsChaseTargetValid() const
{
	const AMobaCharacterBase* Hero = Cast<AMobaCharacterBase>(ChasePawn.Get());
	const AMobaCharacterBase* Enemy = ChaseTarget.Get();
	return Hero && Hero == GetPawn() && !Hero->IsDead() && Hero->IsHostileTo(Enemy) && !Enemy->IsDead();
}

void AMobaPlayerController::CancelChase()
{
	if (ChaseTimer.IsValid())
	{
		GetWorldTimerManager().ClearTimer(ChaseTimer);
		StopAutoMove();
	}
	ChaseTarget.Reset();
	ChasePawn.Reset();
}

void AMobaPlayerController::UpdateChase()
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
	const AMobaCharacterBase* Enemy = ChaseTarget.Get();
	const UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	const UMobaGA_BasicAttack* BasicAttack = ASC
		? Cast<UMobaGA_BasicAttack>(ASC->GetAbilityByInputTag(MobaTags::Ability_Attack_Basic)) : nullptr;
	if (!BasicAttack)
	{
		CancelChase();
		return;
	}
	if (FVector::DistSquared2D(Hero->GetActorLocation(), Enemy->GetActorLocation()) <= FMath::Square(BasicAttack->GetAttackRange()))
	{
		StopAutoMove();
		// The click authorizes one attack. GAS reads this direction synchronously during local activation.
		TGuardValue<TWeakObjectPtr<AMobaCharacterBase>> AimGuard(CombatAimTarget, ChaseTarget);
		TryActivateHeroAbilityByTag(MobaTags::Ability_Attack_Basic);
		return;
	}

	UpdatePathToLocation(*Hero, Enemy->GetNavAgentLocation(), false);
}

void AMobaPlayerController::UpdateSkillQPreview()
{
	if (!bSkillQPressed || !MoveFeedback)
	{
		return;
	}
	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetLivingCameraTarget());
	if (!IsValid(Hero))
	{
		OnSkillQCanceled();
		return;
	}
	const UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	if (const UMobaGA_SkillQ* Skill = ASC ? Cast<UMobaGA_SkillQ>(ASC->GetAbilityByInputTag(MobaTags::Ability_Skill_Q)) : nullptr)
	{
		const FVector Center = Hero->GetActorLocation() + GetCombatAimDirection(*Hero) * Skill->GetSkillForwardOffset();
		const bool bReady = !Hero->IsMovementBlocked() && !ASC->HasMatchingGameplayTag(MobaTags::Cooldown_Skill_Q)
			&& ASC->CanAffordAbilityByInputTag(MobaTags::Ability_Skill_Q);
		MoveFeedback->ShowSkillRange(Center, Skill->GetSkillRadius(), bReady);
	}
}

void AMobaPlayerController::ToggleCameraLock()
{
	if (CameraRig && GetLivingCameraTarget())
	{
		bLockCameraToHero = !bLockCameraToHero;
	}
}

void AMobaPlayerController::RecenterCamera()
{
	const APawn* Target = GetLivingCameraTarget();
	if (CameraRig && Target)
	{
		bLockCameraToHero = true;
		CameraRig->FollowPawn(Target, 0.0f, true);
	}
}

const APawn* AMobaPlayerController::GetLivingCameraTarget() const
{
	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	return IsValid(Hero) && !Hero->IsDead() ? Hero : nullptr;
}

void AMobaPlayerController::UpdateMoveCursorPreview()
{
	if (!MoveFeedback || !bMoveInputHeld || bSuppressContinuousMove)
	{
		return;
	}

	// Use the current camera even on frames where the move command keeps its cached path.
	FHitResult Hit;
	if (CanIssueMoveCommand()
		&& GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit)
		&& Hit.bBlockingHit && Hit.ImpactNormal.Z >= 0.55f)
	{
		MoveFeedback->ShowCursorPreview(Hit.ImpactPoint, Hit.ImpactNormal);
	}
	else
	{
		MoveFeedback->ClearCursorPreview();
	}
}

void AMobaPlayerController::IssueMoveToCursor(bool bForceRepath)
{
	UWorld* World = GetWorld();
	if (!IsLocalController() || !World)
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

	FHitResult Hit;
	if (!GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit) || !Hit.bBlockingHit)
	{
		return;
	}

	APawn* ControlledPawn = GetPawn();
	if (!IsValid(ControlledPawn))
	{
		return;
	}
	LastRepathTime = Now;
	if (bForceRepath && MoveFeedback && Hit.ImpactNormal.Z >= 0.55f)
	{
		MoveFeedback->PlayClick(Hit.ImpactPoint, Hit.ImpactNormal);
	}

	UpdatePathToLocation(*ControlledPawn, Hit.ImpactPoint, bForceRepath);
}

void AMobaPlayerController::UpdatePathToLocation(APawn& InPawn, const FVector& Location, bool bForceRepath)
{
	APawn* ControlledPawn = &InPawn;
	UWorld* World = GetWorld();
	const FVector Start = ControlledPawn->GetNavAgentLocation();
	UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	ANavigationData* NavData = NavSystem ? NavSystem->GetNavDataForProps(ControlledPawn->GetNavAgentPropertiesRef(), Start) : nullptr;
	if (!IsValid(NavData))
	{
		if (!bLoggedMissingClientNavMesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("Click-to-move requires local navigation data. Check the map NavMesh and Allow Client Side Navigation."));
			bLoggedMissingClientNavMesh = true;
		}
		return;
	}

	FNavLocation Goal;
	const FVector ExtendedGoalSearchExtent(500.0f, 500.0f, 300.0f);
	if (!NavSystem->ProjectPointToNavigation(Location, Goal, INVALID_NAVEXTENT, NavData)
		&& !NavSystem->ProjectPointToNavigation(Location, Goal, ExtendedGoalSearchExtent, NavData))
	{
		return;
	}
	if (!bForceRepath && PathPawn.Get() == ControlledPawn && LastProjectedMoveGoal.IsSet()
		&& FVector::DistSquared(LastProjectedMoveGoal.GetValue(), Goal.Location) < FMath::Square(ContinuousGoalChangeDistance))
	{
		return;
	}
	const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, Start, Goal.Location, NavData);
	if (!IsValid(Path) || !Path->IsValid())
	{
		return;
	}
	if (Path->PathPoints.Num() < 2)
	{
		StopAutoMove();
		return;
	}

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
		const bool bRedirected = Path->IsPartial()
			|| FVector::DistSquared2D(Destination, Location) > FMath::Square(PathAcceptanceRadius);
		MoveFeedback->ShowDestination(Destination, bRedirected);
	}
}

void AMobaPlayerController::FollowCachedPath(float DeltaTime)
{
	if (!CachedPathPoints.IsValidIndex(CurrentPathIndex))
	{
		return;
	}

	APawn* ControlledPawn = GetPawn();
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
			const bool bOpenFinalSegment = CurrentPathIndex == CachedPathPoints.Num() - 1
				&& ToWaypoint.SizeSquared2D() > 4.0f * AcceptanceRadiusSquared;
			MoveDirection = bOpenFinalSegment
				? SmoothMoveDirection(*ControlledPawn, DesiredDirection, DeltaTime)
				: DesiredDirection;
			ControlledPawn->AddMovementInput(MoveDirection);
			return;
		}
		++CurrentPathIndex;
	}

	StopAutoMove();
}

FVector AMobaPlayerController::SmoothMoveDirection(const APawn& ControlledPawn, const FVector& DesiredDirection, float DeltaTime)
{
	if (MoveDirection.IsNearlyZero())
	{
		return DesiredDirection;
	}

	const double DesiredYaw = DesiredDirection.Rotation().Yaw;
	const double YawError = FMath::FindDeltaAngleDegrees(DesiredYaw, MoveDirection.Rotation().Yaw);
	const double Lag = FMath::Clamp(YawError * FMath::Exp(-SteeringResponse * DeltaTime), -MaxSteeringLagDegrees, MaxSteeringLagDegrees);
	if (FMath::Abs(Lag) < 0.5)
	{
		return DesiredDirection;
	}

	const FVector SteeredDirection = FRotator(0.0f, DesiredYaw + Lag, 0.0f).Vector();
	const FVector Start = ControlledPawn.GetNavAgentLocation();
	const double LookAhead = FMath::Max(100.0, ControlledPawn.GetVelocity().Size2D() * 0.3);
	FVector NavHit;
	// Preserve the original route near walls or the edge of the navigation mesh.
	const bool bBlocked = UNavigationSystemV1::NavigationRaycast(this, Start, Start + SteeredDirection * LookAhead, NavHit, nullptr, this);
	return bBlocked ? DesiredDirection : SteeredDirection;
}

bool AMobaPlayerController::CanIssueMoveCommand() const
{
	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	return IsValid(Hero) && !Hero->IsMovementBlocked();
}
