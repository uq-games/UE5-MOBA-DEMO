#include "UI/MobaHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Hero/MobaHeroDefinition.h"
#include "Framework/MobaPlayerController.h"
#include "Economy/MobaInventoryComponent.h"
#include "Components/Image.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Components/ProgressBar.h"
#include "UI/MobaHealPreview.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "MobaGameplayTags.h"

UWidget* UMobaHUDWidget::FindPart(FName Id) const
{
	const auto* Found = Parts.Find(Id);
	return Found ? Found->Get() : nullptr;
}

void UMobaHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	UnbindWorld();
	// UWidgetTree::FindWidget traverses the tree. Index the static HUD once per construction,
	// using the same first-match order and without entering nested user widgets.
	Parts.Reset();
	if (WidgetTree)
		WidgetTree->ForEachWidget([this](UWidget* Part)
		{
			if (IsValid(Part) && !Parts.Contains(Part->GetFName()))
				Parts.Add(Part->GetFName(), Part);
		});
	if (auto* B = Cast<UButton>(FindPart("SoloButton")))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::Solo);
	if (auto* B = Cast<UButton>(FindPart("ShopButton")))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::ToggleShop);
	if (auto* B = Cast<UButton>(FindPart("QuickBuyButton")))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::BuyRecommended);
	if (RematchButton)
		RematchButton->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::RequestRematch);
	if (auto* B = Cast<UButton>(FindPart(TEXT("Hero0"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::SelectFirst);
	if (auto* B = Cast<UButton>(FindPart(TEXT("Hero1"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::SelectSecond);
	if (auto* B = Cast<UButton>(FindPart(TEXT("Hero2"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::SelectThird);
	if (auto* B = Cast<UButton>(FindPart(TEXT("LockHeroButton"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::LockHero);
	if (APlayerController* Controller = GetOwningPlayer())
	{
		BoundController = Controller;
		// OnRep_Pawn can call SetPawn with the already replicated value. Only this delegate compares OldPawn.
		Controller->OnPossessedPawnChanged.AddUniqueDynamic(this, &UMobaHUDWidget::BindHealSource);
		BindHealSource(nullptr, Controller->GetPawn());
		BindToPlayerState(Controller->GetPlayerState<AMobaPlayerState>());
	}
	if (UWorld* World = GetWorld())
	{
		BoundWorld = World;
		World->GameStateSetEvent.AddUObject(this, &UMobaHUDWidget::BindGameState);
		BindGameState(World->GetGameState());
		FTimerManagerTimerParameters Refresh;
		Refresh.bLoop = Refresh.bMaxOncePerFrame = true;
		World->GetTimerManager().SetTimer(RefreshTimer, this, &UMobaHUDWidget::RefreshTimers, .1f, Refresh);
	}
}

void UMobaHUDWidget::BindHealSource(APawn*, APawn* Pawn)
{
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.RemoveAll(this);
	HealSource = Cast<AMobaHeroCharacter>(Pawn);
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.AddUObject(this, &UMobaHUDWidget::RefreshAttributes);
	if (OwnState.IsValid())
		RefreshAttributes();
}

void UMobaHUDWidget::UnbindWorld()
{
	// A widget can leave the viewport while still referenced, including during travel.
	// Release timers and delegates on their original emitters even if GetWorld has changed.
	if (auto* Controller = BoundController.Get())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &UMobaHUDWidget::BindHealSource);
	BoundController.Reset();
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.RemoveAll(this);
	HealSource.Reset();
	if (auto* World = BoundWorld.Get())
	{
		World->GameStateSetEvent.RemoveAll(this);
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}
	UnbindGameState();
	BoundWorld.Reset();
	UnbindPlayerState();
}

void UMobaHUDWidget::NativeDestruct()
{
	UnbindWorld();
	if (RematchButton)
		RematchButton->OnClicked.RemoveAll(this);
	for (FName Id : {FName("Hero0"), FName("Hero1"), FName("Hero2"), FName("SoloButton"), FName("QuickBuyButton"),
	                 FName("ShopButton"), FName("LockHeroButton")})
		if (auto* B = Cast<UButton>(FindPart(Id)))
			B->OnClicked.RemoveAll(this);
	Parts.Reset();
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
			PlayerState->Inventory->OnEconomyChanged.AddUObject(this, &UMobaHUDWidget::RefreshEconomy);
			PlayerState->Inventory->OnInventoryChanged.AddUObject(this, &UMobaHUDWidget::RefreshEconomy);
			PlayerState->OnRespawnChanged.AddUObject(this, &UMobaHUDWidget::RefreshTimers);
			OwnASC = Cast<UMobaAbilitySystemComponent>(PlayerState->GetAbilitySystemComponent());
			if (UMobaAbilitySystemComponent* ASC = OwnASC.Get())
			{
				for (const FGameplayAttribute& Attribute :
				     {UMobaAttributeSet::GetHealthAttribute(), UMobaAttributeSet::GetMaxHealthAttribute(),
				      UMobaAttributeSet::GetManaAttribute(), UMobaAttributeSet::GetMaxManaAttribute(),
				      UMobaAttributeSet::GetAttackDamageAttribute(), UMobaAttributeSet::GetAbilityPowerAttribute(),
				      UMobaAttributeSet::GetArmorAttribute(), UMobaAttributeSet::GetMoveSpeedAttribute(),
				      UMobaAttributeSet::GetCritChanceAttribute()})
				{
					AttributeBindings.Emplace(Attribute,
					                          ASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(
					                              this, &UMobaHUDWidget::OnAttributeChanged));
				}
				AbilityTagBinding =
				    ASC->RegisterGenericGameplayTagEvent().AddUObject(this, &UMobaHUDWidget::OnAbilityTagChanged);
			}
		}
	}
	RefreshEconomy();
	RefreshAttributes();
	RefreshStats();
	if (BoundGameState.IsValid())
		RefreshScore();
	RefreshSelection();
	RefreshTimers();
}

void UMobaHUDWidget::UnbindPlayerState()
{
	if (AMobaPlayerState* PlayerState = OwnState.Get())
	{
		PlayerState->Inventory->OnEconomyChanged.RemoveAll(this);
		PlayerState->Inventory->OnInventoryChanged.RemoveAll(this);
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
	Lag = {};
	FormTransition.Reset(FindPart("FormLogo"));
	bCanQuickBuy = false;
	bShowDeath = false;
	if (DeathOpacity > 0.f)
		SetDeathOpacity(0.f);
	SkillParts.Reset();
	TooltipHero = NAME_None;
	OwnASC.Reset();
	OwnState.Reset();
}

void UMobaHUDWidget::UnbindGameState()
{
	if (AMobaGameState* Previous = Cast<AMobaGameState>(BoundGameState.Get()))
	{
		Previous->OnRosterChanged.RemoveAll(this);
		Previous->OnMatchResultChanged.RemoveAll(this);
	}
	BoundGameState.Reset();
	UnbindRoster();
	if (auto* World = BoundWorld.Get())
		World->GetTimerManager().ClearTimer(ResultAnimationTimer);
	ActiveResultPanel.Reset();
	bDisplayedResult = false;
	bLoadedPortraits = false;
	LastClockSecond = INDEX_NONE;
	Feed.Reset();
	NewsDeadline = 0.;
	SkillParts.Reset();
	TooltipHero = NAME_None;
}

void UMobaHUDWidget::BindGameState(AGameStateBase* GameState)
{
	UnbindGameState();
	BoundGameState = GameState;
	if (RematchButton)
		RematchButton->SetVisibility(ESlateVisibility::Collapsed);
	if (BattleNews)
		BattleNews->SetVisibility(ESlateVisibility::Collapsed);
	if (ResultBackdrop)
		ResultBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (VictoryPanel)
		VictoryPanel->SetVisibility(ESlateVisibility::Collapsed);
	if (DefeatPanel)
		DefeatPanel->SetVisibility(ESlateVisibility::Collapsed);
	if (AMobaGameState* MobaGameState = Cast<AMobaGameState>(GameState))
	{
		MobaGameState->OnMatchResultChanged.AddUObject(this, &UMobaHUDWidget::OnMatchPhaseChanged);
		MobaGameState->OnRosterChanged.AddUObject(this, &UMobaHUDWidget::BindRoster);
	}
	BindRoster();
	RefreshEconomy();
	RefreshTimers();
}

void UMobaHUDWidget::OnMatchPhaseChanged()
{
	RefreshSelection();
	RefreshEconomy();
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
				Player->OnHeroSelectionChanged.AddUObject(this, &UMobaHUDWidget::RefreshSelection);
				ScorePlayers.Emplace(Player);
			}
		}
	}
	RefreshScore();
	RefreshSelection();
	RefreshKillFeed();
}

void UMobaHUDWidget::UnbindRoster()
{
	for (const auto& WeakPlayer : ScorePlayers)
	{
		if (AMobaPlayerState* Player = WeakPlayer.Get())
		{
			Player->OnScoreChanged.RemoveAll(this);
			Player->OnHeroSelectionChanged.RemoveAll(this);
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
	if (const auto* Player = OwnState.Get())
	{
		SetLabel("PersonalKills", FString::FromInt(Player->GetKills()));
		SetLabel("PersonalDeaths", FString::FromInt(Player->GetDeaths()));
	}
	if (!Feed.IsEmpty())
		RefreshKillFeed();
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
	Lag.SetMaximum(MaxHealth);
	MobaHealPreview::Update(PendingHealBar, HealSource.Get(), Health, MaxHealth);
	if (HealthBar)
	{
		HealthBar->SetPercent(MaxHealth > 0.0f ? FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f) : 0.0f);
	}
	if (ManaBar)
	{
		ManaBar->SetPercent(MaxMana > 0.0f ? FMath::Clamp(Mana / MaxMana, 0.0f, 1.0f) : 0.0f);
	}
	OnAttributesUpdated(Health, MaxHealth, Mana, MaxMana);
}

void UMobaHUDWidget::RefreshStats()
{
	const auto* Player = OwnState.Get();
	const auto* Attributes = Player ? Player->GetAttributeSet() : nullptr;
	if (!Attributes)
		return;
	static const FName Labels[] = {"Stat0", "Stat1", "Stat2", "Stat3", "Stat4"};
	const float Values[] = {Attributes->GetAttackDamage(), Attributes->GetAbilityPower(), Attributes->GetArmor(),
	                        Attributes->GetMoveSpeed(), Attributes->GetCritChance() * 100.f};
	static_assert(UE_ARRAY_COUNT(Labels) == UE_ARRAY_COUNT(Values));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Labels); ++Index)
	{
		const FString Suffix = Index == 4 ? TEXT("%") : TEXT("");
		SetLabel(Labels[Index], FString::FromInt(FMath::RoundToInt(Values[Index])) + Suffix);
	}
}

void UMobaHUDWidget::OnAttributeChanged(const FOnAttributeChangeData& Data)
{
	RefreshAttributes();
	if (Data.Attribute == UMobaAttributeSet::GetManaAttribute() ||
	    Data.Attribute == UMobaAttributeSet::GetMaxManaAttribute())
		RefreshSkills();
	else if (Data.Attribute != UMobaAttributeSet::GetHealthAttribute() &&
	         Data.Attribute != UMobaAttributeSet::GetMaxHealthAttribute())
		RefreshStats();
}

void UMobaHUDWidget::OnAbilityTagChanged(FGameplayTag Tag, int32 Count)
{
	if (auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer()))
		if (const auto* Def = PC->LocalHeroDefinition())
		{
			if (Tag == MobaTags::State_Ability_Recalling && Count > 0)
				PC->PlayLocalEffect(Def->RecallSound);
			else if (Tag == MobaTags::State_Dead && Count == 0 && !bDisplayedResult)
				PC->PlayLocalEffect(Def->ReviveSound);
		}
	RefreshSkills();
}

void UMobaHUDWidget::RefreshTimers()
{
	if (BattleNews && GetWorld() && GetWorld()->GetTimeSeconds() >= NewsDeadline)
		BattleNews->SetVisibility(ESlateVisibility::Collapsed);
	const auto* Match = Cast<AMobaGameState>(BoundGameState.Get());
	if (Match && Match->MatchResult.Phase == EMobaMatchPhase::HeroSelect && OwnState.IsValid())
		RefreshSelectionClock(*Match, *OwnState.Get());
	RefreshDock();
	UpdateScoreboard();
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
	bShowDeath = bRespawning && Remaining > 0 && !bDisplayedResult;
	// Keep the last complete second while fading out. Both counters use server time.
	if (bShowDeath)
	{
		const FString Seconds = FString::FromInt(FMath::CeilToInt(Remaining));
		SetLabel("RespawnCountdown", Seconds);
		SetLabel("PortraitSeconds", Seconds);
	}
	OnRespawnStateUpdated(bRespawning, Remaining);
	RefreshSkills();
}

void UMobaHUDWidget::RefreshMatchResult()
{
	const auto* Match = Cast<AMobaGameState>(BoundGameState.Get());
	const auto* Player = OwnState.Get();
	if (bDisplayedResult || !Match || Match->MatchResult.Phase != EMobaMatchPhase::Ended || !Player ||
	    !Player->GetTeamTag().IsValid() || !Match->MatchResult.WinningTeamTag.IsValid())
		return;
	bDisplayedResult = true;
	ShowScoreboard(false);
	if (ShopPanel)
		ShopPanel->SetVisibility(ESlateVisibility::Collapsed);
	const bool bWon = Player->GetTeamTag() == Match->MatchResult.WinningTeamTag;
	if (auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer()))
		if (const auto* Def = PC->LocalHeroDefinition())
			PC->PlayLocalEffect(bWon ? Def->VictorySound : Def->DefeatSound);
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
			FTimerManagerTimerParameters Animation;
			Animation.bLoop = Animation.bMaxOncePerFrame = true;
			GetWorld()->GetTimerManager().SetTimer(ResultAnimationTimer, this, &UMobaHUDWidget::AnimateMatchResult,
			                                       1.f / 60.f, Animation);
		}
		AnimateMatchResult();
	}
	if (RematchButton)
		RematchButton->SetVisibility(ESlateVisibility::Visible);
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

void UMobaHUDWidget::RequestRematch()
{
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer());
	if (PC && PC->IsLocalController() && GS && GS->MatchResult.Phase == EMobaMatchPhase::Ended)
		PC->Server_RequestRematch();
}

void UMobaHUDWidget::Announce(FGameplayTag EventType, FGameplayTag TeamTag)
{
	if (GetWorld())
	{
		NewsDeadline = GetWorld()->GetTimeSeconds() + 2.4;
		if (EventType == MobaTags::Announcement_FirstBlood || EventType == MobaTags::Announcement_Kill)
		{
			if (Feed.Num() == KillFeedSize)
				Feed.Pop(EAllowShrinking::No);
			Feed.Insert(FKillEntry{TeamTag, NewsDeadline + 5.6}, 0);
			RefreshKillFeed();
		}
		RefreshDock();
		UpdateScoreboard();
	}
	OnMatchAnnouncement(EventType, TeamTag);
}

void UMobaHUDWidget::NativeTick(const FGeometry& Geometry, float Delta)
{
	Super::NativeTick(Geometry, Delta);
	Lag.Update(HealthBar, DamageLagBar, Delta);
	if (auto* Trim = FindPart("QuickTrim"))
		Trim->SetRenderOpacity(bCanQuickBuy ? .82f + .18f * FMath::Cos(GetWorld()->GetTimeSeconds()*5.f) : .5f);
	if (bShowDeath || DeathOpacity > 0.f)
		SetDeathOpacity(FMath::FInterpConstantTo(DeathOpacity, bShowDeath ? 1.f : 0.f, Delta, 5.f));
	FormTransition.Tick(FindPart("FormLogo"), Delta);
}

void UMobaHUDWidget::SetDeathOpacity(float Opacity)
{
	if (DeathOpacity == Opacity)
		return;
	DeathOpacity = Opacity;
	static const FName Layers[] = {"DeathShade", "DeathBanner", "DeathCaption", "RespawnCountdown", "PortraitSeconds"};
	for (FName Id : Layers)
		if (auto* Part = FindPart(Id))
		{
			Part->SetVisibility(Opacity > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			Part->SetRenderOpacity(Opacity);
		}
	if (auto* Face = Cast<UImage>(FindPart("HeroPortrait")))
		Face->SetColorAndOpacity(FLinearColor::LerpUsingHSV(FLinearColor::White, FLinearColor(.12f, .13f, .16f), Opacity));
}
