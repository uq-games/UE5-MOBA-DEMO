#include "Framework/MobaPlayerController.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Hero/MobaHeroSkill.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Camera/MobaCameraControlComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "CollisionQueryParams.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/MobaClickMoveComponent.h"
#include "Framework/MobaInputConfig.h"
#include "Framework/MobaPlayerState.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaSkillIndicator.h"
#include "UI/MobaHUDWidget.h"
#include "Hero/MobaMilady.h"
#include "Hero/MobaHainuo.h"
#include "Vision/MobaVision.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/WidgetComponent.h"
#include "Economy/MobaInventoryComponent.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaCheatManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Hero/MobaHeroDefinition.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "Presentation/MobaDamageNumber.h"
#include "CascadeFunctionLibrary.h"
#include "Particles/ParticleSystem.h"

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
	const auto* World = GetWorld();
	if (!World || !IsLocalController() || GetNetMode() == NM_DedicatedServer || Clip.IsNull() ||
	    !World->AllowAudioPlayback() || !World->GetAudioDeviceRaw() || FParse::Param(FCommandLine::Get(), TEXT("nosound")))
		return;
	if (auto* Sound = Clip.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, Sound, .72f);
		UE_LOG(LogTemp, Display, TEXT("Local SFX %s"), *Sound->GetName());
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

void AMobaPlayerController::Client_PlayFeedback_Implementation(FSoftObjectPath Clip)
{
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer || Clip.IsNull())
		return;
	if (auto* Sound = Cast<USoundBase>(Clip.TryLoad()))
		UGameplayStatics::PlaySound2D(this, Sound, .55f);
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
		if (auto* Sound = LevelSound.LoadSynchronous())
			UGameplayStatics::PlaySound2D(this, Sound);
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
		const int32 Before = PS->Inventory->EquippedItems.Num();
		PS->Inventory->Purchase(ItemId);
		if (!ShopSound.IsNull() && PS->Inventory->EquippedItems.Num() > Before)
			Client_PlayFeedback(ShopSound.ToSoftObjectPath());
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
		if (InputTag == MobaTags::Ability_Utility_Recall)
		{
			ClickMove->CancelMoveCommand();
			Server_ChannelInput(Hero, 1, FVector::ZeroVector);
			return;
		}
		const UMobaGameplayAbility* Ability = ASC->GetAbilityByInputTag(InputTag);
		if (InputTag == MobaTags::Ability_Skill_Q && ASC->HasMatchingGameplayTag(MobaTags::State_Ability_MiladyQActive))
		{
			if (auto* Caster = Cast<AMobaMilady>(Hero))
				Caster->Server_SplitDrone();
			return;
		}
		const bool bStopsClickMove = Ability && Ability->StopsClickMove();
		if (ASC->TryActivateAbilityByInputTag(InputTag) && bStopsClickMove)
		{
			ClickMove->CancelMoveCommand();
		}
	}
}

void AMobaPlayerController::ChannelMove()
{
	if (!IsLocalController() || !GetPawn())
		return;
	FVector Point;
	AActor* Target = nullptr;
	if (!CursorPoint(*GetPawn(), Point, Target))
		Point = GetPawn()->GetActorLocation();
	if (bHoldingVault)
	{
		bHoldingVault = false;
		CancelPreview(ActivePreviewInputTag);
	}
	Server_ChannelInput(GetPawn(), 0, Point);
}
void AMobaPlayerController::Server_ChannelInput_Implementation(APawn* Sender, uint8 Action, FVector_NetQuantize Point)
{
	auto* Hero = Cast<AMobaHeroCharacter>(Sender);
	if (!HasAuthority() || !IsValid(Hero) || Hero != GetPawn() || Hero->GetController() != this || Hero->IsDead() ||
	    Point.ContainsNaN())
		return;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	if (!ASC || ASC->GetAvatarActor() != Hero || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
		return;
	auto* Recall = Cast<UMobaGA_Recall>(ASC->ActiveInput(MobaTags::Ability_Utility_Recall));
	if (Action == 1)
	{
		if (Recall)
			Recall->RideCloud();
		else
			ASC->TryActivateAbilityByInputTag(MobaTags::Ability_Utility_Recall);
		return;
	}
	if (Action == 0 && Recall)
		Recall->K2_CancelAbility();
	if (!Hero->IsA<AMobaLiuErCharacter>())
		return;
	if (auto* W = Cast<UMobaGA_LiuEr>(ASC->ActiveInput(MobaTags::Ability_Skill_W));
	    W && ASC->HasMatchingGameplayTag(MobaTags::State_Ability_LiuErWCharging))
	{
		if (Action == 0)
			W->K2_CancelAbility();
		if (Action == 2)
			W->ReleaseW(Point);
	}
	if (Action == 0)
		if (auto* E = Cast<UMobaGA_LiuEr>(ASC->ActiveInput(MobaTags::Ability_Skill_E)))
			E->Redirect(Point);
}
void AMobaPlayerController::StartPreview(FGameplayTag InputTag)
{
	if (const APawn* LivingPawn = GetLivingCameraTarget())
	{
		if (InputTag == MobaTags::Ability_Skill_Q)
		{
			if (auto* Milady = Cast<AMobaMilady>(GetPawn()))
			{
				const auto* ASC = Cast<UMobaAbilitySystemComponent>(Milady->GetAbilitySystemComponent());
				if (ASC && (ASC->HasMatchingGameplayTag(MobaTags::State_Ability_MiladyQActive) ||
				            ASC->ActiveInput(MobaTags::Ability_Skill_Q) != nullptr))
				{
					CancelPreview(ActivePreviewInputTag);
					Milady->Server_SplitDrone();
					return;
				}
			}
		}
		CheckSkillFeedback(InputTag);
		ActivePreviewInputTag = InputTag;
		PreviewPawn = LivingPawn;
		if (InputTag == MobaTags::Ability_Skill_W && LivingPawn->IsA<AMobaLiuErCharacter>())
		{
			const auto* Hero = Cast<AMobaHeroCharacter>(LivingPawn);
			const auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
			if (ASC && ASC->CanActivateAbilityByInputTag(InputTag))
			{
				bHoldingVault = true;
				VaultPreviewStart = GetWorld()->GetTimeSeconds();
				ActivateAbilityInput(InputTag);
			}
		}
	}
}

void AMobaPlayerController::CommitPreview(FGameplayTag InputTag)
{
	if (InputTag == ActivePreviewInputTag)
	{
		const bool bSamePawn = PreviewPawn.IsValid() && PreviewPawn.Get() == GetLivingCameraTarget();
		const bool Release = bHoldingVault && InputTag == MobaTags::Ability_Skill_W;
		bHoldingVault = false;
		CancelPreview(InputTag);
		if (bSamePawn && Release)
		{
			FVector Point;
			AActor* Actor = nullptr;
			if (CursorPoint(*GetPawn(), Point, Actor))
				Server_ChannelInput(GetPawn(), 2, Point);
			else
				Server_ChannelInput(GetPawn(), 0, FVector::ZeroVector);
			return;
		}
		if (bSamePawn)
		{
			// Restrict assistance to the synchronous target-data read for a single-target cast.
			const auto* Hero = Cast<AMobaHeroCharacter>(GetPawn());
			const auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
			const auto* Ability = ASC ? ASC->GetAbilityByInputTag(InputTag) : nullptr;
			FMobaAbilityPreviewInfo P;
			const bool bSingle =
			    Ability && Ability->PreviewFor(*ASC, P) && P.Shape == EMobaAbilityPreviewType::SingleTarget;
			TGuardValue<float> Scope(CommittingLockRange, bSingle ? P.CastRange : 0.f);
			ActivateAbilityInput(InputTag);
		}
	}
}

void AMobaPlayerController::CancelPreview(FGameplayTag InputTag)
{
	if (InputTag == ActivePreviewInputTag)
	{
		if (bHoldingVault)
		{
			bHoldingVault = false;
			if (PreviewPawn.Get() == GetPawn())
				Server_ChannelInput(GetPawn(), 0, FVector::ZeroVector);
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
		State.AimCenter += State.AimDirection * (Preview.CastRange * .5f);
		if (Hero->IsA<AMobaMilady>() && ActivePreviewInputTag == MobaTags::Ability_Skill_Q)
			Preview.SecondaryAngleDeg = 18;
		if (Hero->IsA<AMobaHainuo>())
		{
			const bool bDash = ActivePreviewInputTag == MobaTags::Ability_Skill_W;
			const FVector End = State.HeroLocation + State.AimDirection * Preview.CastRange;
			bool bMelee = false;
			for (const auto& Weak : GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Units)
			{
				auto* Other = Weak.IsValid() ? Weak->GetOwner() : nullptr;
				if (!IMobaCombatUnitInterface::CanAttack(Hero, Other) || Other->IsHidden() ||
				    !UMobaVisionSubsystem::CanSee(Hero, Other))
					continue;
				if (bDash)
				{
					if (Other->IsA<AMobaHeroCharacter>() && FVector::Dist2D(End, Other->GetActorLocation()) <= 550)
					{
						bMelee = true;
						break;
					}
					continue;
				}
				const FVector Delta = Other->GetActorLocation() - State.HeroLocation;
				if (Delta.Size2D() > Preview.CastRange || FVector::DotProduct(Delta, State.AimDirection) <= 0)
					continue;
				const auto* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Other);
				if (TargetASC && TargetASC->HasMatchingGameplayTag(MobaTags::State_Mark_Hainuo))
				{
					if (State.SecondaryTargetLocations.Num() < 6)
						State.SecondaryTargetLocations.Add(Other->GetActorLocation());
					if (ActivePreviewInputTag == MobaTags::Ability_Skill_Q &&
					    ASC->HasMatchingGameplayTag(MobaTags::State_Form_Ranged))
						if (auto* Track = Other->FindComponentByClass<UMobaStatusTimeline>())
							Track->HighlightEcho();
				}
			}
			State.bUseCustomAccentColor = bDash;
			State.CustomAccentColor = bMelee ? FLinearColor(.95f, .76f, .25f) : FLinearColor(.12f, .78f, 1);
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
	State.bIsCharging = bHoldingVault && ActivePreviewInputTag == MobaTags::Ability_Skill_W &&
	                    ASC->HasMatchingGameplayTag(MobaTags::State_Ability_LiuErWCharging);
	if (State.bIsCharging)
		State.ChargeProgress = FMath::Clamp((GetWorld()->GetTimeSeconds() - VaultPreviewStart) / 1.5, 0., 1.);
	float Remaining, Duration;
	State.bOnCooldown = !State.bIsCharging && ASC->GetAbilityCooldown(ActivePreviewInputTag, Remaining, Duration);
	State.bReady = State.bIsCharging || ASC->CanActivateAbilityByInputTag(ActivePreviewInputTag);
	State.bCanAffordCost = ASC->CanAffordAbilityByInputTag(ActivePreviewInputTag);
	SkillIndicator->ShowPreviewState(State);
}

AActor* AMobaPlayerController::PreviewCandidate(const APawn& Hero, FVector Point, AActor* Direct, float Range) const
{
	auto Eligible = [&](AActor* Unit) {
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
	FCollisionObjectQueryParams Types(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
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
