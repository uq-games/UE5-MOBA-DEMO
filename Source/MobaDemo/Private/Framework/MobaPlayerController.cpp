#include "Framework/MobaPlayerController.h"
#include "Combat/MobaCollision.h"
#include "Presentation/MobaBattleAudio.h"
#include "TimerManager.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Camera/MobaCameraControlComponent.h"
#include "CascadeFunctionLibrary.h"
#include "Character/MobaHeroCharacter.h"
#include "CollisionQueryParams.h"
#include "Components/WidgetComponent.h"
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
#include "Kismet/GameplayStatics.h"
#include "MobaGameplayTags.h"
#include "Particles/ParticleSystem.h"
#include "Presentation/MobaDamageNumber.h"
#include "Presentation/MobaSkillIndicator.h"
#include "Sound/SoundBase.h"
#include "UI/MobaHUDWidget.h"
#include "Vision/MobaVision.h"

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
		ClearCombo();
		if (auto* Avatar = GetCharacter())
			if (auto* Movement = Avatar->GetCharacterMovement())
				Movement->SetComponentTickEnabled(false);
	}
	Super::PreClientTravel(PendingURL, TravelType, bIsSeamlessTravel);
}

void AMobaPlayerController::SetPawn(APawn* InPawn)
{
	Super::SetPawn(InPawn);
	if (IsLocalController() && GetNetMode() != NM_DedicatedServer)
	{
		if (InPawn)
			SetAudioListenerAttenuationOverride(InPawn->GetRootComponent(), FVector::ZeroVector);
		else
			ClearAudioListenerAttenuationOverride();
	}
}

void AMobaPlayerController::CheckSkillFeedback(FGameplayTag InputTag)
{
	const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	const auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	const auto* Def = LocalHeroDefinition();
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (!ASC || !Def || !IsLocalController() || Now < NextSkillFeedback || !ASC->GetAbilityByInputTag(InputTag))
		return;
	const auto* Charges = Hero->FindComponentByClass<UMobaAbilityCharges>();
	float Left = 0, Span = 0;
	const bool Cooling = ASC->GetAbilityCooldown(InputTag, Left, Span) ||
	                     (Charges && Charges->Input == InputTag && !Charges->State.Current);
	if (Cooling || !ASC->CanAffordAbilityByInputTag(InputTag))
	{
		NextSkillFeedback = Now + 1.6;
		PlayLocalEffect(Cooling ? Def->CooldownSound : Def->LowManaSound);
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
			UCascadeFunctionLibrary::SpawnEmitterAtLocation(
			    this, LevelBurst, GetPawn()->GetActorLocation() - FVector(0, 0, 80), FRotator::ZeroRotator,
			    FVector(.75f), true, EPSCPoolMethod::AutoRelease);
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

	if (SkillIndicatorClass)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.ObjectFlags |= RF_Transient;
		SkillIndicator = GetWorld()->SpawnActor<AMobaSkillIndicator>(SkillIndicatorClass, FVector::ZeroVector,
		                                                             FRotator::ZeroRotator, Spawn);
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
	ClearCombo();
	GetWorldTimerManager().ClearTimer(ChargeRetry);
	if (BattleHUD)
	{
		BattleHUD->RemoveFromParent();
		BattleHUD = nullptr;
	}
	if (IsValid(SkillIndicator))
	{
		SkillIndicator->Destroy();
	}
	SkillIndicator = nullptr;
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
void AMobaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer || !Input)
	{
		return;
	}

	if (ManualStrikeAction)
		Input->BindAction(ManualStrikeAction, ETriggerEvent::Started, this, &AMobaPlayerController::ManualStrike);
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
	if (InputConfig)
	{
		for (const FMobaAbilityInputBinding& Binding : InputConfig->AbilityBindings)
		{
			BindAbilityInput(*Input, Binding);
		}
	}
	else
	{
		BindAbilityInput(*Input, {BasicAttackAction, MobaTags::Ability_Attack_Basic, false});
		BindAbilityInput(*Input, {SkillQAction, MobaTags::Ability_Skill_Q, true});
	}
}

void AMobaPlayerController::BindAbilityInput(UEnhancedInputComponent& Input, const FMobaAbilityInputBinding& Binding)
{
	if (!Binding.InputAction || !Binding.InputTag.IsValid())
	{
		return;
	}
	if (Binding.bPreviewOnHoldActivateOnRelease)
	{
		Input.BindAction(Binding.InputAction, ETriggerEvent::Started, this, &AMobaPlayerController::StartPreview,
		                 Binding.InputTag);
		Input.BindAction(Binding.InputAction, ETriggerEvent::Completed, this, &AMobaPlayerController::CommitPreview,
		                 Binding.InputTag);
		Input.BindAction(Binding.InputAction, ETriggerEvent::Canceled, this, &AMobaPlayerController::CancelPreview,
		                 Binding.InputTag);
	}
	else
	{
		Input.BindAction(Binding.InputAction, ETriggerEvent::Started, this,
		                 &AMobaPlayerController::ActivateAbilityInput, Binding.InputTag);
	}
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
		CameraControl->UpdateView(GetLivingCameraTarget(), DeltaSeconds);
	}
	Super::UpdateCameraManager(DeltaSeconds);
	if (bLocalView)
	{
		ClickMove->UpdateMoveCursorPreview();
		UpdateSkillPreview();
	}
}

void AMobaPlayerController::StopAutoMove()
{
	ClickMove->StopAutoMove();
}

const APawn* AMobaPlayerController::GetLivingCameraTarget() const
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
		Server_ChannelInput(GetPawn(), 3, FVector::ZeroVector, MobaTags::Ability_Attack_Basic);
}
void AMobaPlayerController::ActivateAbilityInput(FGameplayTag InputTag)
{
	AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	if (!IsLocalController() || !IsValid(Hero))
	{
		return;
	}
	if (UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	    ASC && ASC->GetAvatarActor() == Hero)
	{
		if (InputTag == MobaTags::Ability_Attack_Basic)
		{
			ClearCombo();
			ClickMove->StartAttackMove();
			return;
		}
		// A non-channelled utility must not take ownership of movement or a queued attack.
		if (InputTag == MobaTags::Ability_Utility_Recovery)
		{
			CheckSkillFeedback(InputTag);
			ASC->TryActivateAbilityByInputTag(InputTag);
			return;
		}
		if (!bPlayingRequest && InputTag != MobaTags::Ability_Utility_Recall && ASC->CombatBusy())
		{
			QueueCombo(InputTag);
			return;
		}
		if (!bPlayingRequest)
			ClearCombo();
		if (InputTag == MobaTags::Ability_Utility_Recall)
		{
			ClickMove->CancelMoveCommand();
			Server_ChannelInput(Hero, 1, FVector::ZeroVector, FGameplayTag());
			return;
		}
		const UMobaGameplayAbility* Ability = ASC->GetAbilityByInputTag(InputTag);
		if (const auto* Skill = Cast<UMobaHeroSkill>(Ability);
		    Skill && Skill->TryHandlePressedRecast(*ASC, InputTag, Hero->GetActorLocation()))
			return;
		const bool bStopsClickMove = Ability && Ability->StopsClickMove();
		if (ASC->TryActivateAbilityByInputTag(InputTag) && bStopsClickMove)
		{
			ClickMove->CancelMoveCommand();
		}
	}
}

void AMobaPlayerController::ChannelMove()
{
	ClearCombo();
	if (!IsLocalController() || !GetPawn())
		return;
	FVector Point;
	AActor* Target = nullptr;
	if (!CursorPoint(*GetPawn(), Point, Target))
		Point = GetPawn()->GetActorLocation();
	if (bHoldingCharge)
	{
		bHoldingCharge = false;
		CancelPreview(ActivePreviewInputTag);
	}
	if (auto* Hero = Cast<AMobaHeroCharacter>(GetPawn()))
		Hero->CancelRecovery();
	Server_ChannelInput(GetPawn(), 0, Point, FGameplayTag());
}
void AMobaPlayerController::Server_ChannelInput_Implementation(APawn* Sender, uint8 Action, FVector_NetQuantize Point,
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
	if (Action == 3 && Input == MobaTags::Ability_Attack_Basic && !Hero->MovingBySkill())
	{
		if (Hero->RecoveryClip)
			Hero->CancelRecovery();
		else if (auto* Basic = Cast<UMobaTargetedMontageAbility>(ASC->ActiveInput(Input));
		         Basic && Basic->CanRetreatBeforeContact())
			Basic->K2_CancelAbility();
		return;
	}
	auto* Recall = Cast<UMobaGA_Recall>(ASC->ActiveInput(MobaTags::Ability_Utility_Recall));
	if (Action == 1)
	{
		if (Recall)
			Recall->RideCloud();
		else
			ASC->TryActivateAbilityByInputTag(MobaTags::Ability_Utility_Recall);
		return;
	}
	if (Action == 0)
		Hero->CancelRecovery();
	if (Action == 0 && Recall)
		Recall->K2_CancelAbility();
	if (Action == 2)
	{
		if (auto* Skill = Cast<UMobaHeroSkill>(ASC->ActiveInput(Input)))
			Skill->TryHandleActiveInputRelease(Input, Point);
	}
	else if (Action == 0)
	{
		for (const auto& Tag :
		     TArray<FGameplayTag>{MobaTags::Ability_Skill_Q, MobaTags::Ability_Skill_W, MobaTags::Ability_Skill_E})
			if (auto* Skill = Cast<UMobaHeroSkill>(ASC->ActiveInput(Tag));
			    Skill && Skill->TryHandleCursorRedirect(Point))
				break;
	}
}
void AMobaPlayerController::StartPreview(FGameplayTag InputTag)
{
	if (const APawn* LivingPawn = GetLivingCameraTarget())
	{
		auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
		auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
		const auto* Skill = ASC ? Cast<UMobaHeroSkill>(ASC->GetAbilityByInputTag(InputTag)) : nullptr;
		if (Skill && Skill->ShouldBypassPreviewOnPress(*ASC))
		{
			CancelPreview(ActivePreviewInputTag);
			if (Skill->TryHandlePressedRecast(*ASC, InputTag, Hero->GetActorLocation()))
				return;
		}
		if (ActivePreviewInputTag.IsValid() && ActivePreviewInputTag != InputTag)
			CancelPreview(ActivePreviewInputTag);
		CheckSkillFeedback(InputTag);
		ActivePreviewInputTag = InputTag;
		PreviewPawn = LivingPawn;
		if (Skill && Skill->ChargeDuration() > 0)
			BeginHeldCharge();
	}
}

void AMobaPlayerController::BeginHeldCharge()
{
	auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	if (!IsLocalController() || !Hero || PreviewPawn.Get() != Hero || Hero->IsDead() || bHoldingCharge)
		return;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	if (!ASC || ASC->GetAvatarActor() != Hero)
		return;
	// Holding a charge during a basic must not interrupt it. Only wait on this specific swing.
	if (ASC->CombatBusy())
	{
		GetWorldTimerManager().SetTimer(ChargeRetry, this, &AMobaPlayerController::BeginHeldCharge, .035f);
		return;
	}
	const auto* Skill = Cast<UMobaHeroSkill>(ASC->GetAbilityByInputTag(ActivePreviewInputTag));
	if (Skill && Skill->ChargeDuration() > 0 && ASC->CanActivateAbilityByInputTag(ActivePreviewInputTag) &&
	    ASC->TryActivateAbilityByInputTag(ActivePreviewInputTag))
	{
		bHoldingCharge = true;
		ChargePreviewStart = GetWorld()->GetTimeSeconds();
		if (Skill->StopsClickMove())
			ClickMove->CancelMoveCommand();
	}
}

void AMobaPlayerController::ReleaseCharge(FVector Point, FGameplayTag InputTag)
{
	if (const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn()))
		if (const auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()))
			if (auto* Active = Cast<UMobaTargetedMontageAbility>(ASC->ActiveInput(InputTag)))
				Active->NoteChargeRelease();
	Server_ChannelInput(GetPawn(), 2, Point, InputTag);
}

void AMobaPlayerController::CommitPreview(FGameplayTag InputTag)
{
	if (InputTag == ActivePreviewInputTag)
	{
		const bool bSamePawn = PreviewPawn.IsValid() && PreviewPawn.Get() == GetLivingCameraTarget();
		const bool Release = bHoldingCharge;
		const bool bTapDuringSwing = GetWorldTimerManager().IsTimerActive(ChargeRetry);
		bHoldingCharge = false;
		CancelPreview(InputTag);
		if (bSamePawn && Release)
		{
			FVector Point;
			AActor* Actor = nullptr;
			if (CursorPoint(*GetPawn(), Point, Actor))
				ReleaseCharge(Point, InputTag);
			else
				Server_ChannelInput(GetPawn(), 0, FVector::ZeroVector, FGameplayTag());
			return;
		}
		if (bSamePawn)
		{
			// Restrict assistance to the synchronous target-data read for a
			// single-target cast.
			const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
			const auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
			const auto* Ability = ASC ? ASC->GetAbilityByInputTag(InputTag) : nullptr;
			FMobaAbilityPreviewInfo P;
			const bool bSingle =
			    Ability && Ability->PreviewFor(*ASC, P) && P.Shape == EMobaAbilityPreviewType::SingleTarget;
			TGuardValue<float> Scope(CommittingLockRange, bSingle ? P.CastRange : 0.f);
			ActivateAbilityInput(InputTag);
			// A quick release before the swing ends still needs the release event for a new charge.
			if (bTapDuringSwing && ASC && ASC->ActiveInput(InputTag))
			{
				FVector Point;
				AActor* Actor = nullptr;
				if (CursorPoint(*Hero, Point, Actor))
					ReleaseCharge(Point, InputTag);
			}
		}
	}
}

void AMobaPlayerController::CancelPreview(FGameplayTag InputTag)
{
	if (InputTag == ActivePreviewInputTag)
	{
		GetWorldTimerManager().ClearTimer(ChargeRetry);
		if (bHoldingCharge)
		{
			bHoldingCharge = false;
			if (PreviewPawn.Get() == GetPawn())
				Server_ChannelInput(GetPawn(), 0, FVector::ZeroVector, FGameplayTag());
		}
		ActivePreviewInputTag = FGameplayTag();
		PreviewPawn.Reset();
		if (SkillIndicator)
		{
			SkillIndicator->HidePreview();
		}
	}
}

void AMobaPlayerController::UpdateSkillPreview()
{
	if (!ActivePreviewInputTag.IsValid())
	{
		return;
	}

	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetLivingCameraTarget());
	if (!Hero || PreviewPawn.Get() != Hero)
	{
		CancelPreview(ActivePreviewInputTag);
		return;
	}
	if (!SkillIndicator)
	{
		return;
	}

	const UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	const UMobaGameplayAbility* Ability = ASC ? ASC->GetAbilityByInputTag(ActivePreviewInputTag) : nullptr;
	FMobaAbilityPreviewInfo Preview;
	if (!Ability || !Ability->PreviewFor(*ASC, Preview))
	{
		SkillIndicator->HidePreview();
		return;
	}

	FMobaIndicatorState State;
	State.HeroLocation = Hero->GetActorLocation();
	State.AimDirection = GetCombatAimDirection(*Hero);
	State.AimCenter = State.HeroLocation;
	if (Preview.Shape == EMobaAbilityPreviewType::Line)
	{
		State.AimCenter += State.AimDirection * (Preview.ForwardOffset + Preview.CastRange * .5f);
		if (const auto* Skill = Cast<UMobaHeroSkill>(Ability))
		{
			State.Preview = Preview;
			Skill->DecoratePreview(*Hero, State);
		}
	}
	else if (Preview.Shape == EMobaAbilityPreviewType::TargetLocationCircle ||
	         Preview.Shape == EMobaAbilityPreviewType::SingleTarget)
	{
		FVector Point;
		AActor* CursorActor = nullptr;
		if (CursorPoint(*Hero, Point, CursorActor))
		{
			if (Preview.Shape == EMobaAbilityPreviewType::SingleTarget)
			{
				if (auto* Target = PreviewCandidate(*Hero, Point, CursorActor, Preview.CastRange))
				{
					State.bTargetLocked = true;
					State.AimCenter = Target->GetActorLocation();
					Preview.Radius = CastChecked<IMobaCombatUnitInterface>(Target)->GetCombatRadius() + 45.f;
				}
			}
			else
				State.AimCenter += (Point - State.HeroLocation).GetClampedToMaxSize2D(Preview.CastRange);
		}
	}
	State.Preview = Preview;
	const auto* Charge = Cast<UMobaHeroSkill>(Ability);
	State.bIsCharging = bHoldingCharge && Charge && Charge->IsCharging(*ASC);
	if (State.bIsCharging)
		State.ChargeProgress = FMath::Clamp(
		    (GetWorld()->GetTimeSeconds() - ChargePreviewStart) / FMath::Max(.01f, Charge->ChargeDuration()), 0., 1.);
	float Remaining, Duration;
	State.bOnCooldown = !State.bIsCharging && ASC->GetAbilityCooldown(ActivePreviewInputTag, Remaining, Duration);
	State.bReady = State.bIsCharging || ASC->CanActivateAbilityByInputTag(ActivePreviewInputTag);
	State.bCanAffordCost = ASC->CanAffordAbilityByInputTag(ActivePreviewInputTag);
	SkillIndicator->ShowPreviewState(State);
}

AActor* AMobaPlayerController::PreviewCandidate(const APawn& Hero, FVector Point, AActor* Direct, float Range) const
{
	auto Eligible = [&](AActor* Unit)
	{
		if (!IMobaCombatUnitInterface::CanAttack(&Hero, Unit) || Unit->IsHidden() ||
		    !UMobaVisionSubsystem::CanSee(&Hero, Unit) ||
		    FVector::Dist2D(Hero.GetActorLocation(), Unit->GetActorLocation()) > Range)
			return false;
		if (CastChecked<IMobaCombatUnitInterface>(Unit)->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure))
		{
			const auto* Bar = Unit->FindComponentByClass<UWidgetComponent>();
			return Bar && Bar->IsVisible();
		}
		return true;
	};
	if (Eligible(Direct))
		return Direct;
	AActor* Best = nullptr;
	double BestScore = MAX_dbl;
	for (const auto& Weak : GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Units)
	{
		auto* Unit = Weak.IsValid() ? Weak->GetOwner() : nullptr;
		if (!Eligible(Unit))
			continue;
		const double Distance = FVector::Dist2D(Point, Unit->GetActorLocation());
		const double Score = Distance + (Unit->IsA<AMobaHeroCharacter>() ? 0. : 150.);
		if (Distance <= 140 && Score < BestScore)
		{
			Best = Unit;
			BestScore = Score;
		}
	}
	return Best;
}

bool AMobaPlayerController::CursorPoint(const APawn& User, FVector& Point, AActor*& Target) const
{
	FHitResult Hit;
	if (bPlayingRequest)
	{
		Point = Buffered.Point;
		Target = Buffered.Target.Get();
		return true;
	}
	if (TraceCombatCursor(User, Hit) && Hit.bBlockingHit)
	{
		Target = Hit.GetActor();
		Point = Hit.ImpactPoint;
		if (CommittingLockRange > 0)
			Target = PreviewCandidate(User, Point, Target, CommittingLockRange);
		return true;
	}
	FVector From, Dir;
	if (!DeprojectMousePositionToWorld(From, Dir) || Dir.Z >= -.001)
		return false;
	Point = From + Dir * ((User.GetActorLocation().Z - From.Z) / Dir.Z);
	Target = CommittingLockRange > 0 && !Point.ContainsNaN()
	             ? PreviewCandidate(User, Point, nullptr, CommittingLockRange)
	             : nullptr;
	return !Point.ContainsNaN();
}

AActor* AMobaPlayerController::GetCombatAimTarget() const
{
	return ClickMove ? ClickMove->GetAimTarget() : nullptr;
}

FVector AMobaPlayerController::GetCombatAimDirection(const APawn& Hero) const
{
	FHitResult Hit;
	if (bPlayingRequest && Buffered.Tag != MobaTags::Ability_Attack_Basic)
		return Buffered.Direction;
	if (const AActor* Target = ClickMove->GetAimTarget())
	{
		const FVector Direction = (Target->GetActorLocation() - Hero.GetActorLocation()).GetSafeNormal2D();
		if (!Direction.IsNearlyZero())
		{
			return Direction;
		}
	}
	if (TraceCombatCursor(Hero, Hit))
	{
		const AActor* CursorCharacter = Cast<IMobaCombatUnitInterface>(Hit.GetActor()) ? Hit.GetActor() : nullptr;
		const FVector AimPoint = IsValid(CursorCharacter) && CursorCharacter != &Hero
		                             ? CursorCharacter->GetActorLocation()
		                             : Hit.ImpactPoint;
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

	FVector Origin, Direction;
	if (!DeprojectMousePositionToWorld(Origin, Direction))
	{
		return false;
	}
	// Decorative level meshes can surround a building's clickable combat capsule.
	const FVector End = Origin + Direction * HitResultTraceDistance;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(MobaCombatCursor), false, &Hero);
	const auto Types = MobaCollision::CombatUnitObjects();
	TArray<FHitResult> Candidates;
	World->LineTraceMultiByObjectType(Candidates, Origin, End, Types, Query);
	for (const FHitResult& Candidate : Candidates)
	{
		if (IMobaCombatUnitInterface::CanAttack(&Hero, Candidate.GetActor()))
		{
			Hit = Candidate;
			return true;
		}
	}
	return GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit);
}

void AMobaPlayerController::ClearCombo()
{
	GetWorldTimerManager().ClearTimer(BufferTimer);
	Buffered = {};
}

void AMobaPlayerController::ManualStrike()
{
	QueueCombo(MobaTags::Ability_Attack_Basic);
}

void AMobaPlayerController::QueueCombo(FGameplayTag Tag)
{
	auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
	if (!IsLocalController() || !Hero || Hero->IsDead())
		return;
	ClearCombo();
	AActor* Actor = nullptr;
	if (Tag != MobaTags::Ability_Attack_Basic && !CursorPoint(*Hero, Buffered.Point, Actor))
		return;
	Buffered.Direction = GetCombatAimDirection(*Hero);
	Buffered.Target = Actor;
	Buffered.Tag = Tag;
	Buffered.Pawn = Hero;
	Buffered.Expires = GetWorld()->GetTimeSeconds() + .22;
	// Admit only a predicted contact inside the original 220 ms slot. GAS can confirm it later
	// (EndAbility and the follow-up effect travel separately). Never extend a cooldown or idle input.
	const auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	auto* Active = ASC ? Cast<UMobaTargetedMontageAbility>(ASC->ActiveCombatInput()) : nullptr;
	if (Active && Active->LocalChainContact() > 0 && Active->LocalChainContact() <= Buffered.Expires)
	{
		Buffered.Predecessor = Active;
		Buffered.Contact = Active->LocalChainContact();
		const auto* State = GetPlayerState<APlayerState>();
		const double RTT = State ? State->GetPingInMilliseconds() * .001 : 0.;
		// Bound confirmation to two measured round trips including a possible retransmission.
		Buffered.ConfirmBy = Buffered.Contact + FMath::Clamp(2. * RTT + .08, .1, .55);
	}
	GetWorldTimerManager().SetTimer(BufferTimer, this, &AMobaPlayerController::TryCombo, .01f, true);
	TryCombo();
}

void AMobaPlayerController::TryCombo()
{
	auto* Hero = Cast<AMobaHeroCharacter>(Buffered.Pawn.Get());
	auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!ASC || !IsLocalController() || GetPawn() != Hero || ASC->GetAvatarActor() != Hero || Hero->IsDead() ||
	    Now > FMath::Max(Buffered.Expires, Buffered.ConfirmBy) || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		ClearCombo();
		return;
	}
	const auto Tag = Buffered.Tag;
	if (Buffered.Contact > 0)
	{
		const auto* Previous = Buffered.Predecessor.Get();
		// An out-of-date charging tag can still block movement while confirmation is in flight.
		// Only actual cast interruption clears the admitted command early.
		if (!Previous || Previous->LocalChainContact() != Buffered.Contact ||
		    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun) ||
		    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Airborne))
		{
			ClearCombo();
			return;
		}
		if (Previous->IsActive() || !Previous->FollowUpReady(*ASC, Tag))
			return;
		// One dispatch opportunity on acknowledgement. Normal targeting, costs, tags and server
		// validation still apply. A failed attempt cannot wait past its original input window.
		Buffered.ConfirmBy = 0;
	}
	float Left, Duration;
	if (ASC->GetAbilityCooldown(Tag, Left, Duration) || !ASC->CanAffordAbilityByInputTag(Tag))
		return;
	if (ASC->CombatBusy())
	{
		if (!Hero->RecoveryClip || !ASC->ActiveInput(MobaTags::Ability_Attack_Basic))
			return;
		Hero->CancelRecovery();
		if (ASC->CombatBusy())
			return;
		Server_ChannelInput(Hero, 3, FVector::ZeroVector, MobaTags::Ability_Attack_Basic);
	}
	if (!ASC->CanActivateAbilityByInputTag(Tag))
		return;
	TGuardValue<bool> Replay(bPlayingRequest, true);
	if (Tag == MobaTags::Ability_Attack_Basic)
	{
		if (!ClickMove->ManualStrike())
			return;
	}
	else
	{
		ActivateAbilityInput(Tag);
		const auto* Skill = Cast<UMobaHeroSkill>(ASC->ActiveInput(Tag));
		if (Skill && Skill->ChargeDuration() > 0)
			ReleaseCharge(Buffered.Point, Tag);
	}
	ClearCombo();
}
