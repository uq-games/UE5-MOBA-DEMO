#include "Framework/MobaPlayerController.h"
#include "Framework/MobaAbilityInputComponent.h"
#include "Framework/MobaCombatCursor.h"
#include "Presentation/MobaBattleAudio.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Camera/MobaCameraControlComponent.h"
#include "Presentation/MobaCuePalette.h"
#include "Character/MobaHeroCharacter.h"
#include "Economy/MobaInventoryComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/MobaCheatManager.h"
#include "Framework/MobaClickMoveComponent.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaInputConfig.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/MobaGA_Recall.h"
#include "Hero/Common/MobaHeroSkill.h"
#include "Hero/MobaHeroDefinition.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "MobaGameplayTags.h"
#include "Particles/ParticleSystem.h"
#include "Presentation/MobaDamageNumber.h"
#include "Presentation/MobaSkillIndicator.h"
#include "Sound/SoundBase.h"
#include "UI/MobaHUDWidget.h"

void AMobaPlayerController::Server_RequestRematch_Implementation()
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	if (HasAuthority() && PS && PS->GetOwner() == this && !PS->IsOnlyASpectator())
		if (auto* Mode = GetWorld()->GetAuthGameMode<AMobaGameMode>())
			Mode->RequestRematch();
}

const UMobaHeroDefinition* AMobaPlayerController::LocalHeroDefinition() const
{
	const auto* State = GetPlayerState<AMobaPlayerState>();
	const auto* Match = GetWorld() ? GetWorld()->GetGameState<AMobaGameState>() : nullptr;
	return Match && State ? Match->Hero(State->SelectedHeroId) : nullptr;
}

void AMobaPlayerController::PlayLocalEffect(const TSoftObjectPtr<USoundBase>& Clip) const
{
	if (IsLocalController())
		UMobaBattleAudio::Emit(const_cast<AMobaPlayerController*>(this), Clip, GetFocalLocation(), .72f);
}

void AMobaPlayerController::PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel)
{
	// A non-seamless rematch closes the old connection before the old pawn leaves the world.
	// There is no server to acknowledge predicted movement during this interval.
	const auto* Match = GetWorld() ? GetWorld()->GetGameState<AMobaGameState>() : nullptr;
	if (!bIsSeamlessTravel && IsLocalController() && GetNetMode() == NM_Client && Match &&
	    Match->MatchResult.Phase == EMobaMatchPhase::Ended)
	{
		ResetLocalCommands();
		if (auto* Avatar = GetCharacter())
			if (auto* Movement = Avatar->GetCharacterMovement())
				Movement->SetComponentTickEnabled(false);
	}
	Super::PreClientTravel(PendingURL, TravelType, bIsSeamlessTravel);
}

void AMobaPlayerController::ResetLocalCommands()
{
	if (AbilityInput)
		AbilityInput->ResetCommands();
	if (ClickMove)
		ClickMove->ResetCommands();
	if (CameraControl)
		CameraControl->EndMinimapPeek();
}

void AMobaPlayerController::SetPawn(APawn* InPawn)
{
	// OnRep_Pawn can arrive with Pawn already assigned. Track the avatar that owns our input
	// explicitly so a repeated notification preserves a hold, and a replacement never inherits it.
	if (IsLocalController() && GetNetMode() != NM_DedicatedServer &&
	    (CommandPawn.IsStale() || CommandPawn.Get() != InPawn))
	{
		ResetLocalCommands();
		CommandPawn = InPawn;
	}
	Super::SetPawn(InPawn);
	if (IsLocalController() && GetNetMode() != NM_DedicatedServer)
	{
		if (InPawn)
			SetAudioListenerAttenuationOverride(InPawn->GetRootComponent(), FVector::ZeroVector);
		else
			ClearAudioListenerAttenuationOverride();
	}
}
void AMobaPlayerController::Client_Announce_Implementation(FGameplayTag Event, FGameplayTag Team)
{
	if (IsLocalController() && BattleHUD)
		BattleHUD->Announce(Event, Team);
	if (const auto* Def = LocalHeroDefinition())
	{
		if (Event == MobaTags::Announcement_FirstBlood)
			PlayLocalEffect(Def->FirstBloodSound);
		else if (Event == MobaTags::Announcement_Kill)
			PlayLocalEffect(Def->KillSound);
		else if (Event == MobaTags::Announcement_Elite || Event == MobaTags::Announcement_Tower)
			PlayLocalEffect(Def->ObjectiveSound);
	}
}

void AMobaPlayerController::Client_PlayFeedback_Implementation(FSoftObjectPath Clip, FVector_NetQuantize Origin)
{
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer || Clip.IsNull())
		return;
	UMobaBattleAudio::Emit(this, TSoftObjectPtr<USoundBase>(Clip), Origin, .55f);
}
void AMobaPlayerController::Client_Reward_Implementation(FVector_NetQuantize Location, int32 Gold, bool Leveled)
{
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer)
		return;
	if (RewardNumber && Gold > 0)
		if (auto* Number =
		        GetWorld()->SpawnActor<AMobaDamageNumber>(RewardNumber, FVector(Location), FRotator::ZeroRotator))
			Number->ShowDamage(Gold, EMobaNumberStyle::Gold);
	if (Leveled && GetPawn())
	{
		PlayLocalEffect(LevelSound);
		if (LevelBurst)
			UMobaCuePalette::BurstAt(*this, LevelBurst, GetPawn()->GetActorLocation() - FVector(0, 0, 80),
			                         FRotator::ZeroRotator, FVector(.75f));
	}
}

void AMobaPlayerController::Server_SelectHero_Implementation(FName HeroId)
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	const auto* GS = GetWorld()->GetGameState<AMobaGameState>();
	if (HasAuthority() && PS && PS->GetOwner() == this && !PS->bHeroLockedIn && GS &&
	    GS->MatchResult.Phase == EMobaMatchPhase::HeroSelect && GS->Hero(HeroId))
		PS->Choose(HeroId, false);
}
void AMobaPlayerController::Server_StartSoloBotMatch_Implementation(FName DesiredEnemyHeroId)
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	auto* Mode = GetWorld()->GetAuthGameMode<AMobaGameMode>();
	if (HasAuthority() && PS && PS->GetOwner() == this && Mode)
		Mode->StartSolo(this, DesiredEnemyHeroId);
}
void AMobaPlayerController::Server_LockInHero_Implementation()
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	const auto* GS = GetWorld()->GetGameState<AMobaGameState>();
	auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>();
	if (HasAuthority() && GM && PS && PS->GetOwner() == this && !PS->bHeroLockedIn && GS &&
	    GS->MatchResult.Phase == EMobaMatchPhase::HeroSelect && GS->Hero(PS->SelectedHeroId))
	{
		PS->Choose(PS->SelectedHeroId, true);
		GM->TryStartBattle();
	}
}

AMobaPlayerController::AMobaPlayerController()
{
#if !UE_BUILD_SHIPPING
	CheatClass = UMobaCheatManager::StaticClass();
#endif
	bAutoManageActiveCameraTarget = false;
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	CameraControl = CreateDefaultSubobject<UMobaCameraControlComponent>(TEXT("CameraControl"));
	ClickMove = CreateDefaultSubobject<UMobaClickMoveComponent>(TEXT("ClickMove"));
	AbilityInput = CreateDefaultSubobject<UMobaAbilityInputComponent>(TEXT("AbilityInput"));
}

void AMobaPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

#if !UE_BUILD_SHIPPING
	AddCheats(true);
#endif
	if (BattleHUDClass)
	{
		BattleHUD = CreateWidget<UMobaHUDWidget>(this, BattleHUDClass);
		if (BattleHUD)
		{
			BattleHUD->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			BattleHUD->AddToPlayerScreen();
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s has no BattleHUDClass."), *GetName());
	}

	AbilityInput->CreateIndicator(SkillIndicatorClass);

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
	ReleaseInputBindings();
	ResetLocalCommands();
	CommandPawn.Reset();
	if (BattleHUD)
	{
		BattleHUD->RemoveFromParent();
		BattleHUD = nullptr;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Input =
	        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	    Input && DefaultMappingContext && IsLocalController())
	{
		Input->RemoveMappingContext(DefaultMappingContext);
	}
	Super::EndPlay(EndPlayReason);
}

void AMobaPlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	if (BattleHUD)
	{
		BattleHUD->BindToPlayerState(GetPlayerState<AMobaPlayerState>());
	}
}

void AMobaPlayerController::Server_PurchaseItem_Implementation(FName ItemId)
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	if (HasAuthority() && PS && PS->GetOwner() == this && PS->Inventory)
	{
		if (PS->Inventory->Purchase(ItemId) && !ShopSound.IsNull())
			Client_PlayFeedback(ShopSound.ToSoftObjectPath(), FVector::ZeroVector);
	}
}

void AMobaPlayerController::Server_SellItem_Implementation(int32 SlotIndex)
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	if (HasAuthority() && PS && PS->GetOwner() == this && PS->Inventory)
		PS->Inventory->Sell(SlotIndex);
}

void AMobaPlayerController::ToggleShop()
{
	if (IsLocalController() && BattleHUD)
		BattleHUD->ToggleShop();
}

void AMobaPlayerController::QuickBuy()
{
	if (IsLocalController() && BattleHUD)
		BattleHUD->BuyRecommended();
}
void AMobaPlayerController::ReleaseInputBindings()
{
	if (auto* Input = BoundInput.Get())
		for (const uint32 Handle : InputHandles)
			Input->RemoveBindingByHandle(Handle);
	InputHandles.Reset();
	BoundInput.Reset();
}

void AMobaPlayerController::SetupInputComponent()
{
	ReleaseInputBindings();
	Super::SetupInputComponent();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer || !Input)
	{
		return;
	}

	// Keep Blueprint and engine bindings intact. This synchronous block only appends our own actions.
	BoundInput = Input;
	const int32 First = Input->GetActionEventBindings().Num();
	AbilityInput->BindManualStrike(*Input, ManualStrikeAction);
	if (QuickBuyAction)
		Input->BindAction(QuickBuyAction, ETriggerEvent::Started, this, &AMobaPlayerController::QuickBuy);
	if (ShopAction)
		Input->BindAction(ShopAction, ETriggerEvent::Started, this, &AMobaPlayerController::ToggleShop);
	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Started, this, &AMobaPlayerController::ChannelMove);
		Input->BindAction(MoveAction, ETriggerEvent::Started, ClickMove.Get(), &UMobaClickMoveComponent::OnMoveStarted);
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, ClickMove.Get(),
		                  &UMobaClickMoveComponent::OnMoveTriggered);
		Input->BindAction(MoveAction, ETriggerEvent::Completed, ClickMove.Get(), &UMobaClickMoveComponent::OnMoveEnded);
		Input->BindAction(MoveAction, ETriggerEvent::Canceled, ClickMove.Get(), &UMobaClickMoveComponent::OnMoveEnded);
	}
	if (StopMoveAction)
	{
		Input->BindAction(StopMoveAction, ETriggerEvent::Started, this, &AMobaPlayerController::ChannelMove);
		Input->BindAction(StopMoveAction, ETriggerEvent::Started, ClickMove.Get(),
		                  &UMobaClickMoveComponent::CancelMoveCommand);
	}
	if (ScoreboardAction)
	{
		Input->BindAction(ScoreboardAction, ETriggerEvent::Started, this, &AMobaPlayerController::OpenScoreboard);
		Input->BindAction(ScoreboardAction, ETriggerEvent::Completed, this, &AMobaPlayerController::CloseScoreboard);
		Input->BindAction(ScoreboardAction, ETriggerEvent::Canceled, this, &AMobaPlayerController::CloseScoreboard);
	}
	CameraControl->BindInput(*Input, ZoomAction);
	// Both primary attacks and held skills are defined by the same checked data asset.
	if (ensureMsgf(InputConfig, TEXT("Missing ability input configuration on %s"), *GetName()))
		AbilityInput->BindActions(*Input, *InputConfig);
	const auto& Events = Input->GetActionEventBindings();
	for (int32 Index = First; Index < Events.Num(); ++Index)
		InputHandles.Add(Events[Index]->GetHandle());
}

void AMobaPlayerController::OpenScoreboard()
{
	if (IsLocalController() && BattleHUD)
		BattleHUD->ShowScoreboard(true);
}

void AMobaPlayerController::CloseScoreboard()
{
	if (BattleHUD)
		BattleHUD->ShowScoreboard(false);
}

void AMobaPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (IsLocalController() && GetNetMode() != NM_DedicatedServer)
	{
		ClickMove->UpdateMovement(DeltaTime);
	}
}

void AMobaPlayerController::UpdateCameraManager(float DeltaSeconds)
{
	const bool bLocalView = IsLocalController() && GetNetMode() != NM_DedicatedServer;
	if (bLocalView)
	{
		CameraControl->UpdateView(GetLivingPawn(), DeltaSeconds);
	}
	Super::UpdateCameraManager(DeltaSeconds);
	if (bLocalView)
	{
		ClickMove->UpdateMoveCursorPreview();
		AbilityInput->UpdateSkillPreview();
	}
}

void AMobaPlayerController::StopAutoMove()
{
	ClickMove->StopAutoMove();
}

const APawn* AMobaPlayerController::GetLivingPawn() const
{
	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	return IsValid(Hero) && !Hero->IsDead() ? Hero : nullptr;
}

void AMobaPlayerController::MoveWhilePeeking()
{
	if (!IsLocalController() || !GetPawn() || !CameraControl->bMinimapPeeking)
		return;
	InterruptIdleAttack();
	ChannelMove();
	ClickMove->MoveFromPeek(CameraControl->PeekTarget);
}
void AMobaPlayerController::InterruptIdleAttack()
{
	if (IsLocalController() && ClickMove->YieldToManualInput() && GetPawn())
		Server_ChannelInput(GetPawn(), EMobaChannelCommand::InterruptBasic, FVector::ZeroVector, MobaTags::Ability_Attack_Basic);
}
void AMobaPlayerController::Server_ChannelInput_Implementation(APawn* Sender, EMobaChannelCommand Action, FVector_NetQuantize Point,
                                                               FGameplayTag Input)
{
	auto* Hero = Cast<AMobaHeroCharacter>(Sender);
	if (!HasAuthority() || !IsValid(Hero) || Hero != GetPawn() || Hero->GetController() != this || Hero->IsDead() ||
	    Point.ContainsNaN())
		return;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	if (!ASC || ASC->GetAvatarActor() != Hero || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
		return;
	// Only an explicit local command may cancel an idle swing. Never cancel a
	// committed movement sequence or bypass a cooldown on the server.
	if (Action == EMobaChannelCommand::InterruptBasic && Input == MobaTags::Ability_Attack_Basic && !Hero->MovingBySkill())
	{
		if (Hero->IsInRecovery())
			Hero->CancelRecovery();
		else if (auto* Basic = Cast<UMobaTargetedMontageAbility>(ASC->ActiveInput(Input));
		         Basic && Basic->CanRetreatBeforeContact())
			Basic->K2_CancelAbility();
		return;
	}
	auto* Recall = Cast<UMobaGA_Recall>(ASC->ActiveInput(MobaTags::Ability_Utility_Recall));
	if (Action == EMobaChannelCommand::Recall)
	{
		if (Recall)
			Recall->RideCloud();
		else
			ASC->TryActivateAbilityByInputTag(MobaTags::Ability_Utility_Recall);
		return;
	}
	if (Action == EMobaChannelCommand::Move)
		Hero->CancelRecovery();
	if (Action == EMobaChannelCommand::Move && Recall)
		Recall->K2_CancelAbility();
	if (Action == EMobaChannelCommand::Release)
	{
		if (auto* Skill = Cast<UMobaHeroSkill>(ASC->ActiveInput(Input)))
			Skill->TryHandleActiveInputRelease(Input, Point);
	}
	else if (Action == EMobaChannelCommand::Move)
	{
		for (const auto& Tag : MobaTags::SkillInputs())
			if (auto* Skill = Cast<UMobaHeroSkill>(ASC->ActiveInput(Tag));
			    Skill && Skill->TryHandleCursorRedirect(Point))
				break;
	}
}
AActor* AMobaPlayerController::GetCombatAimTarget() const
{
	return ClickMove ? ClickMove->GetAimTarget() : nullptr;
}

bool AMobaPlayerController::HasSkillPreview() const
{
	return AbilityInput->HasPreview();
}

bool AMobaPlayerController::HasBufferedInput() const
{
	return AbilityInput->HasRequest();
}

void AMobaPlayerController::ChannelMove()
{
	AbilityInput->OnMove();
}

bool AMobaPlayerController::CursorPoint(const APawn& User, FVector& Point, AActor*& Target) const
{
	return AbilityInput->CursorPoint(User, Point, Target);
}

FVector AMobaPlayerController::GetCombatAimDirection(const APawn& Hero) const
{
	return AbilityInput->AimDirection(Hero);
}

bool AMobaPlayerController::TraceCombatCursor(const APawn& Hero, FHitResult& Hit) const
{
	return FMobaCombatCursor(*this, Hero).Trace(Hit);
}
