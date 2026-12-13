#include "UI/MobaHUDWidget.h"
#include "Components/TextBlock.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Components/ProgressBar.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "MobaGameplayTags.h"


void UMobaHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (const APlayerController* Controller = GetOwningPlayer())
	{
		BindToPlayerState(Controller->GetPlayerState<AMobaPlayerState>());
	}
	if (UWorld* World = GetWorld())
	{
		World->GameStateSetEvent.AddUObject(this, &UMobaHUDWidget::BindGameState);
		BindGameState(World->GetGameState());
		World->GetTimerManager().SetTimer(RefreshTimer, this, &UMobaHUDWidget::RefreshTimers, 0.10f, true);
	}
}

void UMobaHUDWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GameStateSetEvent.RemoveAll(this);
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}
	if (AMobaGameState* GameState = Cast<AMobaGameState>(BoundGameState.Get()))
	{
		GameState->OnRosterChanged.RemoveAll(this);
		GameState->OnMatchResultChanged.RemoveAll(this);
	}
	BoundGameState.Reset();
	UnbindRoster();
	UnbindPlayerState();
	Super::NativeDestruct();
}

void UMobaHUDWidget::BindToPlayerState(AMobaPlayerState* PlayerState)
{
	if (OwnState.Get() != PlayerState)
	{
		UnbindPlayerState();
		OwnState = PlayerState;
		if (PlayerState)
		{
			PlayerState->OnRespawnChanged.AddUObject(this, &UMobaHUDWidget::RefreshTimers);
			OwnASC = Cast<UMobaAbilitySystemComponent>(PlayerState->GetAbilitySystemComponent());
			if (UMobaAbilitySystemComponent* ASC = OwnASC.Get())
			{
				for (const FGameplayAttribute& Attribute : {UMobaAttributeSet::GetHealthAttribute(),
					UMobaAttributeSet::GetMaxHealthAttribute(), UMobaAttributeSet::GetManaAttribute(),
					UMobaAttributeSet::GetMaxManaAttribute()})
				{
					AttributeBindings.Emplace(Attribute, ASC->GetGameplayAttributeValueChangeDelegate(Attribute)
						.AddUObject(this, &UMobaHUDWidget::OnAttributeChanged));
				}
				AbilityTagBinding =
				    ASC->RegisterGenericGameplayTagEvent().AddUObject(this, &UMobaHUDWidget::OnAbilityTagChanged);
			}
		}
	}
	RefreshAttributes();
}

void UMobaHUDWidget::UnbindPlayerState()
{
	if (AMobaPlayerState* PlayerState = OwnState.Get())
	{
		PlayerState->OnRespawnChanged.RemoveAll(this);
	}
	if (UMobaAbilitySystemComponent* ASC = OwnASC.Get())
	{
		for (const auto& Binding : AttributeBindings)
		{
			ASC->GetGameplayAttributeValueChangeDelegate(Binding.Key).Remove(Binding.Value);
		}
		ASC->RegisterGenericGameplayTagEvent().Remove(AbilityTagBinding);
	}
	AttributeBindings.Reset();
	AbilityTagBinding.Reset();
	OwnASC.Reset();
	OwnState.Reset();
}

void UMobaHUDWidget::BindGameState(AGameStateBase* GameState)
{
	if (AMobaGameState* Previous = Cast<AMobaGameState>(BoundGameState.Get()))
	{
		Previous->OnRosterChanged.RemoveAll(this);
		Previous->OnMatchResultChanged.RemoveAll(this);
	}
	BoundGameState = GameState;
	if (UWorld* World = GetWorld())
		World->GetTimerManager().ClearTimer(ResultAnimationTimer);
	ActiveResultPanel.Reset();
	bDisplayedResult = false;
	if (ResultBackdrop)
		ResultBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (VictoryPanel)
		VictoryPanel->SetVisibility(ESlateVisibility::Collapsed);
	if (DefeatPanel)
		DefeatPanel->SetVisibility(ESlateVisibility::Collapsed);
	if (AMobaGameState* MobaGameState = Cast<AMobaGameState>(GameState))
	{
		MobaGameState->OnMatchResultChanged.AddUObject(this, &UMobaHUDWidget::RefreshMatchResult);
		MobaGameState->OnRosterChanged.AddUObject(this, &UMobaHUDWidget::BindRoster);
	}
	BindRoster();
	RefreshTimers();
}

void UMobaHUDWidget::BindRoster()
{
	UnbindRoster();
	if (const AGameStateBase* GameState = BoundGameState.Get())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (AMobaPlayerState* Player = Cast<AMobaPlayerState>(PlayerState))
			{
				Player->OnScoreChanged.AddUObject(this, &UMobaHUDWidget::RefreshScore);
				ScorePlayers.Emplace(Player);
			}
		}
	}
	RefreshScore();
}

void UMobaHUDWidget::UnbindRoster()
{
	for (const auto& WeakPlayer : ScorePlayers)
	{
		if (AMobaPlayerState* Player = WeakPlayer.Get())
		{
			Player->OnScoreChanged.RemoveAll(this);
		}
	}
	ScorePlayers.Reset();
}

void UMobaHUDWidget::RefreshScore()
{
	int32 BlueKills = 0;
	int32 RedKills = 0;
	for (const auto& WeakPlayer : ScorePlayers)
	{
		if (const AMobaPlayerState* Player = WeakPlayer.Get())
		{
			if (Player->GetTeamTag() == MobaTags::Team_Blue)
			{
				BlueKills += Player->GetKills();
			}
			else if (Player->GetTeamTag() == MobaTags::Team_Red)
			{
				RedKills += Player->GetKills();
			}
		}
	}
	if (BlueScore)
		BlueScore->SetText(FText::AsNumber(BlueKills));
	if (RedScore)
		RedScore->SetText(FText::AsNumber(RedKills));
	OnScoreUpdated(BlueKills, RedKills);
}

void UMobaHUDWidget::RefreshAttributes()
{
	const AMobaPlayerState* Player = OwnState.Get();
	const UMobaAttributeSet* Attributes = Player ? Player->GetAttributeSet() : nullptr;
	const float Health = Attributes ? Attributes->GetHealth() : 0.0f;
	const float MaxHealth = Attributes ? Attributes->GetMaxHealth() : 0.0f;
	const float Mana = Attributes ? Attributes->GetMana() : 0.0f;
	const float MaxMana = Attributes ? Attributes->GetMaxMana() : 0.0f;
	if (HealthBar)
	{
		HealthBar->SetPercent(MaxHealth > 0.0f ? FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f) : 0.0f);
	}
	if (ManaBar)
	{
		ManaBar->SetPercent(MaxMana > 0.0f ? FMath::Clamp(Mana / MaxMana, 0.0f, 1.0f) : 0.0f);
	}
	OnAttributesUpdated(Health, MaxHealth, Mana, MaxMana);
	RefreshTimers();
}

void UMobaHUDWidget::OnAttributeChanged(const FOnAttributeChangeData&)
{
	RefreshAttributes();
}

void UMobaHUDWidget::OnAbilityTagChanged(FGameplayTag, int32)
{
	RefreshTimers();
}

void UMobaHUDWidget::RefreshTimers()
{
	RefreshMatchResult();
	const AGameStateBase* GameState = BoundGameState.Get();
	if (GameState && !GameState->IsA<AMobaGameState>() && ScorePlayers.Num() != GameState->PlayerArray.Num())
	{
		BindRoster();
	}

	const AMobaPlayerState* Player = OwnState.Get();
	const bool bRespawning = Player && GameState && Player->GetRespawnEndTime() > 0.0;
	const float Remaining =
	    bRespawning
	        ? static_cast<float>(FMath::Max(0.0, Player->GetRespawnEndTime() - GameState->GetServerWorldTimeSeconds()))
	        : 0.0f;
	if (RespawnCountdown)
		RespawnCountdown->SetText(bRespawning ? FText::AsNumber(FMath::CeilToInt(Remaining)) : FText::GetEmpty());
	OnRespawnStateUpdated(bRespawning, Remaining);

	const UMobaAbilitySystemComponent* ASC = OwnASC.Get();
	for (const FGameplayTag& InputTag : TrackedSkillInputTags)
	{
		FMobaSkillSlotViewState SlotState;
		SlotState.InputTag = InputTag;
		if (const UMobaGameplayAbility* Ability = ASC ? ASC->GetAbilityByInputTag(InputTag) : nullptr)
		{
			SlotState.bGranted = true;
			SlotState.bCanAffordCost = ASC->CanAffordAbilityByInputTag(InputTag);
			SlotState.bBlockedByOwnerState = !Ability->DoesAbilitySatisfyTagRequirements(*ASC);
			SlotState.bIsOnCooldown =
			    ASC->GetAbilityCooldown(InputTag, SlotState.CooldownRemaining, SlotState.CooldownDuration);
			SlotState.bIsReady = !bRespawning && ASC->CanActivateAbilityByInputTag(InputTag);
		}
		if (SkillCooldown && SlotState.InputTag == FeaturedInputTag)
		{
			const FText Label = SlotState.bIsOnCooldown ? FText::AsNumber(FMath::CeilToInt(SlotState.CooldownRemaining))
			                                            : (SlotState.bIsReady ? ReadySkillLabel : BlockedSkillLabel);
			SkillCooldown->SetText(Label);
		}
		OnSkillSlotUpdated(SlotState);
	}
}

void UMobaHUDWidget::RefreshMatchResult()
{
	const auto* Match = Cast<AMobaGameState>(BoundGameState.Get());
	const auto* Player = OwnState.Get();
	if (bDisplayedResult || !Match || Match->MatchResult.Phase != EMobaMatchPhase::Ended || !Player ||
	    !Player->GetTeamTag().IsValid() || !Match->MatchResult.WinningTeamTag.IsValid())
		return;
	bDisplayedResult = true;
	const bool bWon = Player->GetTeamTag() == Match->MatchResult.WinningTeamTag;
	UWidget* Panel = bWon ? VictoryPanel.Get() : DefeatPanel.Get();
	if (ResultBackdrop)
		ResultBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Panel)
	{
		ActiveResultPanel = Panel;
		Panel->SetVisibility(ESlateVisibility::HitTestInvisible);
		ResultStartTime = GetWorld()->GetTimeSeconds();
		if (ResultIntroDuration > 0.f)
		{
			GetWorld()->GetTimerManager().SetTimer(ResultAnimationTimer, this, &UMobaHUDWidget::AnimateMatchResult,
			                                       1.f / 60.f, true);
		}
		AnimateMatchResult();
	}
	OnMatchEnded(bWon, Match->MatchResult.WinningTeamTag);
}

void UMobaHUDWidget::AnimateMatchResult()
{
	const float Alpha =
	    ResultIntroDuration > 0.f
	        ? FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - ResultStartTime) / ResultIntroDuration,
	                       0.f, 1.f)
	        : 1.f;
	if (UWidget* Panel = ActiveResultPanel.Get())
	{
		Panel->SetRenderOpacity(Alpha);
		Panel->SetRenderScale(FVector2D(FMath::InterpEaseOut(0.86f, 1.f, Alpha, 3.f)));
	}
	if (ResultBackdrop)
		ResultBackdrop->SetRenderOpacity(Alpha);
	if (Alpha >= 1.f || !ActiveResultPanel.IsValid())
		GetWorld()->GetTimerManager().ClearTimer(ResultAnimationTimer);
}
