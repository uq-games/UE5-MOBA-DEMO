#include "UI/MobaHUDWidget.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Hero/MobaHeroDefinition.h"
#include "Framework/MobaPlayerController.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "UI/MobaShopSlot.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Components/ProgressBar.h"
#include "UI/MobaHealPreview.h"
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
	Lag = {};
	if (auto* B = Cast<UButton>(GetWidgetFromName("SoloButton")))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::Solo);
	if (auto* B = Cast<UButton>(GetWidgetFromName("ShopButton")))
		B->OnClicked.AddUniqueDynamic(this, &UMobaHUDWidget::ToggleShop);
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
	if (APlayerController* Controller = GetOwningPlayer())
	{
		// OnRep_Pawn can call SetPawn with the already replicated value. Only this delegate compares OldPawn.
		Controller->OnPossessedPawnChanged.AddUniqueDynamic(this, &UMobaHUDWidget::BindHealSource);
		BindHealSource(nullptr, Controller->GetPawn());
		BindToPlayerState(Controller->GetPlayerState<AMobaPlayerState>());
	}
	if (UWorld* World = GetWorld())
	{
		World->GameStateSetEvent.AddUObject(this, &UMobaHUDWidget::BindGameState);
		BindGameState(World->GetGameState());
		World->GetTimerManager().SetTimer(RefreshTimer, this, &UMobaHUDWidget::RefreshTimers, 0.10f, true);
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

void UMobaHUDWidget::NativeDestruct()
{
	if (auto* Controller = GetOwningPlayer())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &UMobaHUDWidget::BindHealSource);
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.RemoveAll(this);
	HealSource.Reset();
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
	                 FName("ShopButton"), FName("LockHeroButton")})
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
	if (Attributes)
	{
		const float Values[] = {Attributes->GetAttackDamage(), Attributes->GetAbilityPower(), Attributes->GetArmor(),
		                        Attributes->GetMoveSpeed(), Attributes->GetCritChance() * 100.f};
		for (int32 I = 0; I < 5; ++I)
			Label9(*FString::Printf(TEXT("Stat%d"), I),
			       FString::FromInt(FMath::RoundToInt(Values[I])) + (I == 4 ? TEXT("%") : TEXT("")));
	}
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
	bShowDeath = bRespawning && Remaining > 0 && !bDisplayedResult;
	// Keep the last complete second while fading out. Both counters use server time.
	if (bShowDeath)
	{
		const FString Seconds = FString::FromInt(FMath::CeilToInt(Remaining));
		Label9("RespawnCountdown", Seconds);
		Label9("PortraitSeconds", Seconds);
	}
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
			// A client's estimate of the server clock can briefly put an effect in the future.
			// Cap only the UI snapshot. The authoritative GE and ability gates keep their own time.
			if (SlotState.CooldownDuration > 0.f)
				SlotState.CooldownRemaining =
				    FMath::Clamp(SlotState.CooldownRemaining, 0.f, SlotState.CooldownDuration);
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
				    FMath::Clamp(Charges->State.NextCharge - GameState->GetServerWorldTimeSeconds(), 0.,
				                 static_cast<double>(Charges->Period));
			}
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
		WalletText->SetText(FText::AsNumber(Data.Gold));
	Label9("LevelBadge", FString::FromInt(Data.Level));
	const auto* Next = PS->Inventory->Recommended();
	const bool Ready = Next && PS->Inventory->CanPurchase(Next->ItemId);
	bCanQuickBuy = Ready;
	if (auto* Button = Cast<UButton>(GetWidgetFromName("QuickBuyButton")))
	{
		Button->SetVisibility(Next ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Button->SetIsEnabled(Ready);
		Button->SetToolTipText(Next ? Next->Description : FText::GetEmpty());
		Button->SetBackgroundColor(FLinearColor::Transparent);
	}
	Picture("NextIcon", Next ? Next->Icon.Get() : nullptr);
	Label9("NextItem", Next ? FString::FromInt(PS->Inventory->EffectiveCost(Next->ItemId)) : FString());
	for (const FName Id : {FName("QuickRim"), FName("QuickKey"), FName("QuickPlate"), FName("QuickTrim")})
		if (auto* Art = GetWidgetFromName(Id))
			Art->SetVisibility(Next ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (auto* Rim = Cast<UImage>(GetWidgetFromName("QuickRim")))
		if (auto* Mat = Rim->GetDynamicMaterial())
			Mat->SetScalarParameterValue("Ready", Ready ? 1.f : 0.f);
	if (ExperienceBar)
		ExperienceBar->SetPercent(Data.NextLevelExp ? float(Data.Experience) / Data.NextLevelExp : 1.f);
	for (int32 i = 0; i < 6; ++i)
	{
		const auto* Item = Items.IsValidIndex(i) ? Rules->Find(Items[i]) : nullptr;
		Picture(*FString::Printf(TEXT("Bag%d"), i), Item ? Item->Icon.Get() : nullptr);
		if (auto* ItemSlot = Cast<UMobaShopSlot>(GetWidgetFromName(*FString::Printf(TEXT("Slot%d"), i))))
			ItemSlot->Present(Item, i, *PS->Inventory, bOpen);
	}
	if (bOpen)
	{
		for (int32 i = 0; i < Rules->Catalog.Num(); ++i)
			if (auto* ItemSlot = Cast<UMobaShopSlot>(GetWidgetFromName(*FString::Printf(TEXT("Buy%d"), i))))
				ItemSlot->Present(Rules->Catalog[i], INDEX_NONE, *PS->Inventory, true);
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
	if (GetWorld())
	{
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

void UMobaHUDWidget::NativeTick(const FGeometry& Geometry, float Delta)
{
	Super::NativeTick(Geometry, Delta);
	Lag.Update(HealthBar, DamageLagBar, Delta);
	if (auto* Trim = GetWidgetFromName("QuickTrim"))
		Trim->SetRenderOpacity(bCanQuickBuy ? .82f + .18f * FMath::Cos(GetWorld()->GetTimeSeconds()*5.f) : .5f);
	if (bShowDeath || DeathOpacity > 0.f)
	{
		DeathOpacity = FMath::FInterpConstantTo(DeathOpacity, bShowDeath ? 1.f : 0.f, Delta, 5.f);
		for (FName Id : {FName("DeathShade"), FName("DeathBanner"), FName("DeathCaption"),
		                 FName("RespawnCountdown"), FName("PortraitSeconds")})
			if (auto* Part = GetWidgetFromName(Id))
			{
				Part->SetVisibility(DeathOpacity > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
				Part->SetRenderOpacity(DeathOpacity);
			}
		if (auto* Face = Cast<UImage>(GetWidgetFromName("HeroPortrait")))
			Face->SetColorAndOpacity(FLinearColor::LerpUsingHSV(FLinearColor::White,
				FLinearColor(.12f,.13f,.16f), DeathOpacity));
	}
	if (BadgePulse > 0)
	{
		BadgePulse = FMath::Max(0.f, BadgePulse - Delta);
		if (auto* Icon = GetWidgetFromName("FormLogo"))
			Icon->SetRenderScale(FVector2D(1, 1) * (1 + .32f * FMath::Sin(PI * BadgePulse / .3f)));
	}
}
