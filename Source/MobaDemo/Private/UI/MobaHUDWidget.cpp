#include "UI/MobaHUDWidget.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Hero/MobaHeroDefinition.h"
#include "Framework/MobaPlayerController.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "UI/MobaShopSlot.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Components/ProgressBar.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "MobaGameplayTags.h"

void UMobaHUDWidget::Solo()
{
	if (auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer()))
	{
		if (const auto* Def = PC->LocalHeroDefinition())
			PC->PlayLocalEffect(Def->LockSound);
		PC->Server_StartSoloBotMatch(NAME_None);
	}
}
void UMobaHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (auto* B = Cast<UButton>(GetWidgetFromName("SoloButton")))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::Solo);
	if (auto* B = Cast<UButton>(GetWidgetFromName("QuickBuyButton")))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::BuyRecommended);
	if (RematchButton)
		RematchButton->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::RequestRematch);
	if (auto* B = Cast<UButton>(GetWidgetFromName(TEXT("Hero0"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::SelectFirst);
	if (auto* B = Cast<UButton>(GetWidgetFromName(TEXT("Hero1"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::SelectSecond);
	if (auto* B = Cast<UButton>(GetWidgetFromName(TEXT("Hero2"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::SelectThird);
	if (auto* B = Cast<UButton>(GetWidgetFromName(TEXT("LockHeroButton"))))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::LockHero);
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
	if (RematchButton)
		RematchButton->OnClicked.RemoveAll(this);
	BoundGameState.Reset();
	UnbindRoster();
	UnbindPlayerState();
	for (FName Id : {FName("Hero0"), FName("Hero1"), FName("Hero2"), FName("SoloButton"), FName("QuickBuyButton"),
	                 FName("LockHeroButton")})
		if (auto* B = Cast<UButton>(GetWidgetFromName(Id)))
			B->OnClicked.RemoveAll(this);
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
	TooltipHero = NAME_None;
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
		MobaGameState->OnMatchResultChanged.AddUObject(this, &UMobaHUDWidget::RefreshMatchResult);
		MobaGameState->OnRosterChanged.AddUObject(this, &UMobaHUDWidget::BindRoster);
	}
	BindRoster();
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
	Label9("HPValue", FString::Printf(TEXT("%.0f / %.0f"), Health, MaxHealth));
	Label9("MPValue", FString::Printf(TEXT("%.0f / %.0f"), Mana, MaxMana));
	if (Attributes)
		Label9("StatsBar", FString::Printf(TEXT("攻  %.0f     法  %.0f     护  %.0f     速  %.0f     暴  %.0f%%"),
		       Attributes->GetAttackDamage(), Attributes->GetAbilityPower(), Attributes->GetArmor(),
		       Attributes->GetMoveSpeed(), Attributes->GetCritChance() * 100.f));
	OnAttributesUpdated(Health, MaxHealth, Mana, MaxMana);
	RefreshTimers();
}

void UMobaHUDWidget::OnAttributeChanged(const FOnAttributeChangeData&)
{
	RefreshAttributes();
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
	RefreshTimers();
}

void UMobaHUDWidget::RefreshTimers()
{
	if (BattleNews && GetWorld() && GetWorld()->GetTimeSeconds() >= NewsDeadline)
		BattleNews->SetVisibility(ESlateVisibility::Collapsed);
	RefreshSelection();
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
	if (RespawnCountdown)
		RespawnCountdown->SetText(bRespawning ? FText::AsNumber(FMath::CeilToInt(Remaining)) : FText::GetEmpty());
	OnRespawnStateUpdated(bRespawning, Remaining);

	const UMobaAbilitySystemComponent* ASC = OwnASC.Get();
	const auto* Match = Cast<AMobaGameState>(GameState);
	const auto* Def = Match && Player ? Match->Hero(Player->SelectedHeroId) : nullptr;
	if (Def && ASC)
		RefreshPassive(*Def, *ASC);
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
		if (ASC && ASC->GetAvatarActor() && GameState)
		{
			if (auto* Charges = ASC->GetAvatarActor()->FindComponentByClass<UMobaAbilityCharges>();
			    Charges && Charges->Input == InputTag)
			{
				SlotState.CurrentCharges = Charges->State.Current;
				SlotState.MaxCharges = Charges->Capacity;
				SlotState.RechargeRemaining =
				    FMath::Max(0., Charges->State.NextCharge - GameState->GetServerWorldTimeSeconds());
			}
		}
		if (Def)
		{
			const FString Key = InputTag == MobaTags::Ability_Utility_Recall ? TEXT("T") : InputTag.ToString().Right(1);
			if (auto* Text = Cast<UTextBlock>(GetWidgetFromName(FName(*(TEXT("Slot") + Key)))))
			{
				const auto* Info = Def->AbilityDisplayMap.Find(InputTag);
				FString Label = SlotState.bIsOnCooldown ? FString::Printf(TEXT("%.1fs"), SlotState.CooldownRemaining)
				                : Info                  ? Info->Name.ToString()
				                                        : FString();
				if (SlotState.MaxCharges > 0)
				{
					Label = FString::Printf(TEXT("%d/%d"), SlotState.CurrentCharges, SlotState.MaxCharges);
					if (SlotState.RechargeRemaining > 0)
						Label += FString::Printf(TEXT("  %.1fs"), SlotState.RechargeRemaining);
				}
				if (InputTag == MobaTags::Ability_Skill_Q && ASC &&
				    ASC->HasMatchingGameplayTag(MobaTags::State_Ability_MiladyQActive))
				{
					Label = TEXT("再次分裂");
					SlotState.bIsReady = true;
				}
				Text->SetText(FText::FromString(Key + TEXT("  ") + Label));
				Text->SetColorAndOpacity(
				    FSlateColor(SlotState.bIsReady ? FLinearColor(.95f, .81f, .5f) : FLinearColor(.5f, .61f, .7f)));
				if (Info)
					Text->SetToolTipText(Info->Description);
			}
		}
		else if (SkillCooldown && SlotState.InputTag == FeaturedInputTag)
		{
			const FText Label = SlotState.bIsOnCooldown ? FText::AsNumber(FMath::CeilToInt(SlotState.CooldownRemaining))
			                                            : (SlotState.bIsReady ? ReadySkillLabel : BlockedSkillLabel);
			SkillCooldown->SetText(Label);
		}
		if (Def && ASC)
			DrawSkill(SlotState, *Def);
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
			GetWorld()->GetTimerManager().SetTimer(ResultAnimationTimer, this, &UMobaHUDWidget::AnimateMatchResult,
			                                       1.f / 60.f, true);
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

void UMobaHUDWidget::ToggleShop()
{
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (!ShopPanel || !GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	const bool bOpen = ShopPanel->GetVisibility() == ESlateVisibility::Collapsed;
	ShopPanel->SetVisibility(bOpen ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	OnShopToggled(bOpen);
	RefreshEconomy();
}

void UMobaHUDWidget::RefreshEconomy()
{
	auto* PS = OwnState.Get();
	if (!PS || !PS->Inventory)
		return;
	const auto* Rules = PS->Inventory->Config();
	if (!Rules)
		return;
	const auto& Data = PS->Inventory->Wallet;
	const auto& Items = PS->Inventory->EquippedItems;
	const bool bOpen = ShopPanel && ShopPanel->GetVisibility() != ESlateVisibility::Collapsed;
	if (WalletText)
		WalletText->SetText(
		    FText::FromString(FString::Printf(TEXT("Lv %d     %d G     [B] 商店"), Data.Level, Data.Gold)));
	Label9("LevelBadge", FString::Printf(TEXT("Lv.%d"), Data.Level));
	const auto* Next = PS->Inventory->Recommended();
	const bool Ready = Next && Next->Cost <= Data.Gold;
	if (auto* Button = Cast<UButton>(GetWidgetFromName("QuickBuyButton")))
	{
		Button->SetVisibility(Next ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Button->SetIsEnabled(Ready);
		Button->SetBackgroundColor(Ready ? FLinearColor(.95f, .54f, .12f) : FLinearColor(.04f, .10f, .16f));
	}
	Picture("NextIcon", Next ? Next->Icon.Get() : nullptr);
	Label9("NextItem",
	       Next ? FString::Printf(TEXT("%s   %d G    [G]"), *Next->DisplayName.ToString(), Next->Cost) : FString());
	if (ExperienceBar)
		ExperienceBar->SetPercent(Data.NextLevelExp ? float(Data.Experience) / Data.NextLevelExp : 1.f);
	for (int32 i = 0; i < 6; ++i)
	{
		const auto* Item = Items.IsValidIndex(i) ? Rules->Find(Items[i]) : nullptr;
		Picture(*FString::Printf(TEXT("Bag%d"), i), Item ? Item->Icon.Get() : nullptr);
		if (auto* ItemSlot = Cast<UMobaShopSlot>(GetWidgetFromName(*FString::Printf(TEXT("Slot%d"), i))))
			ItemSlot->Present(Items.IsValidIndex(i) ? Rules->Find(Items[i]) : nullptr, i, Data.Gold, bOpen);
	}
	if (bOpen)
	{
		for (int32 i = 0; i < Rules->Catalog.Num(); ++i)
			if (auto* ItemSlot = Cast<UMobaShopSlot>(GetWidgetFromName(*FString::Printf(TEXT("Buy%d"), i))))
				ItemSlot->Present(Rules->Catalog[i], INDEX_NONE, Data.Gold, true);
	}
	OnEconomyUpdated(Data.Gold, Data.Level, Data.Experience, Data.NextLevelExp);
	OnInventoryUpdated(Items);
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
	if (BattleNews && GetWorld())
	{
		const FString Team = TeamTag == MobaTags::Team_Blue  ? TEXT("蓝方")
		                     : TeamTag == MobaTags::Team_Red ? TEXT("红方")
		                                                     : TEXT("野区");
		FString Message = TEXT("击败敌方英雄");
		if (EventType == MobaTags::Announcement_FirstBlood)
			Message = TEXT("拿下第一滴血");
		if (EventType == MobaTags::Announcement_Tower)
			Message = TEXT("摧毁敌方外塔");
		if (EventType == MobaTags::Announcement_Elite)
			Message = TEXT("击败魔眼");
		if (EventType == MobaTags::Announcement_Kill)
		{
			FString Winner, Defeated;
			if (auto* GS = Cast<AMobaGameState>(BoundGameState.Get()))
				for (auto& State : GS->PlayerArray)
					if (auto* PS = Cast<AMobaPlayerState>(State))
						if (auto* Def = GS->Hero(PS->SelectedHeroId))
							(PS->GetTeamTag() == TeamTag ? Winner : Defeated) = Def->DisplayName.ToString();
			if (!Winner.IsEmpty() && !Defeated.IsEmpty())
				Message = Winner + TEXT("  击败  ") + Defeated;
		}
		BattleNews->SetText(FText::FromString(Team + TEXT("   /   ") + Message));
		BattleNews->SetVisibility(ESlateVisibility::HitTestInvisible);
		NewsDeadline = GetWorld()->GetTimeSeconds() + 2.4;
		if (EventType == MobaTags::Announcement_FirstBlood || EventType == MobaTags::Announcement_Kill)
		{
			Feed.Insert(TeamTag, 0);
			FeedExpiry.Insert(NewsDeadline + 5.6, 0);
			if (Feed.Num() > 3)
			{
				Feed.Pop();
				FeedExpiry.Pop();
			}
		}
		RefreshDock();
	UpdateScoreboard();
	}
	OnMatchAnnouncement(EventType, TeamTag);
}
