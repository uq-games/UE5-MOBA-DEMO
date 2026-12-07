#include "UI/MobaHUDWidget.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "MobaGameplayTags.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "MobaBattleHUD"

namespace
{
	const FLinearColor ReadyColor(1.0f, 0.85f, 0.55f);
	const FLinearColor UnavailableColor(0.48f, 0.50f, 0.56f);
}

TSharedRef<SWidget> UMobaHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildNativeLayout();
	}
	return Super::RebuildWidget();
}

void UMobaHUDWidget::BuildNativeLayout()
{
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Canvas;
	Canvas->SetVisibility(ESlateVisibility::HitTestInvisible);

	auto MakePanel = [this, Canvas](FVector2D Anchor, FVector2D Position)
	{
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
		Panel->SetBrushColor(FLinearColor(0.018f, 0.025f, 0.040f, 0.94f));
		Panel->SetPadding(FMargin(16.0f, 8.0f));
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Panel);
		Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		Slot->SetAlignment(Anchor);
		Slot->SetPosition(Position);
		Slot->SetAutoSize(true);
		return Panel;
	};

	auto MakeText = [this](FName Name, int32 FontSize)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FontSize));
		Text->SetJustification(ETextJustify::Center);
		return Text;
	};

	ScoreText = MakeText(TEXT("ScoreText"), 19);
	MakePanel(FVector2D(0.5, 0.0), FVector2D(0, 18))->SetContent(ScoreText);
	RespawnText = MakeText(TEXT("RespawnText"), 25);
	UCanvasPanelSlot* RespawnSlot = Canvas->AddChildToCanvas(RespawnText);
	RespawnSlot->SetAnchors(FAnchors(0.5f, 0.35f));
	RespawnSlot->SetAlignment(FVector2D(0.5, 0.5));
	RespawnSlot->SetAutoSize(true);

	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
	Width->SetWidthOverride(240.0f);
	MakePanel(FVector2D(0.5, 1.0), FVector2D(0, -18))->SetContent(Width);
	UVerticalBox* Status = WidgetTree->ConstructWidget<UVerticalBox>();
	Width->SetContent(Status);

	SkillQText = MakeText(TEXT("SkillQText"), 15);
	Status->AddChildToVerticalBox(SkillQText);
	HealthText = MakeText(TEXT("HealthText"), 12);
	ManaText = MakeText(TEXT("ManaText"), 12);
	HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HealthBar"));
	ManaBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ManaBar"));
	HealthBar->SetFillColorAndOpacity(FLinearColor(0.37f, 0.82f, 0.35f));
	ManaBar->SetFillColorAndOpacity(FLinearColor(0.20f, 0.60f, 1.0f));
	Status->AddChildToVerticalBox(HealthText);
	Status->AddChildToVerticalBox(HealthBar);
	Status->AddChildToVerticalBox(ManaText);
	Status->AddChildToVerticalBox(ManaBar);
}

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
				CooldownBinding = ASC->RegisterGameplayTagEvent(MobaTags::Cooldown_Skill_Q, EGameplayTagEventType::NewOrRemoved)
					.AddUObject(this, &UMobaHUDWidget::OnCooldownTagChanged);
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
		if (CooldownBinding.IsValid())
		{
			ASC->UnregisterGameplayTagEvent(CooldownBinding, MobaTags::Cooldown_Skill_Q, EGameplayTagEventType::NewOrRemoved);
		}
	}
	AttributeBindings.Reset();
	CooldownBinding.Reset();
	OwnASC.Reset();
	OwnState.Reset();
}

void UMobaHUDWidget::BindGameState(AGameStateBase* GameState)
{
	if (AMobaGameState* Previous = Cast<AMobaGameState>(BoundGameState.Get()))
	{
		Previous->OnRosterChanged.RemoveAll(this);
	}
	BoundGameState = GameState;
	if (AMobaGameState* MobaGameState = Cast<AMobaGameState>(GameState))
	{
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
	if (ScoreText)
	{
		ScoreText->SetText(FText::Format(LOCTEXT("Score", "蓝方  {0}   :   {1}  红方"), BlueKills, RedKills));
	}
}

void UMobaHUDWidget::RefreshAttributes()
{
	const AMobaPlayerState* Player = OwnState.Get();
	const UMobaAttributeSet* Attributes = Player ? Player->GetAttributeSet() : nullptr;
	const auto UpdateBar = [](UProgressBar* Bar, UTextBlock* Label, const FText& Format, float Value, float Max)
	{
		if (Bar)
		{
			Bar->SetPercent(Max > 0.0f ? FMath::Clamp(Value / Max, 0.0f, 1.0f) : 0.0f);
		}
		if (Label)
		{
			Label->SetText(FText::Format(Format, FMath::RoundToInt(Value), FMath::RoundToInt(Max)));
		}
	};
	UpdateBar(HealthBar, HealthText, LOCTEXT("Health", "生命  {0} / {1}"),
		Attributes ? Attributes->GetHealth() : 0.0f, Attributes ? Attributes->GetMaxHealth() : 0.0f);
	UpdateBar(ManaBar, ManaText, LOCTEXT("Mana", "法力  {0} / {1}"),
		Attributes ? Attributes->GetMana() : 0.0f, Attributes ? Attributes->GetMaxMana() : 0.0f);
	RefreshTimers();
}

void UMobaHUDWidget::OnAttributeChanged(const FOnAttributeChangeData&)
{
	RefreshAttributes();
}

void UMobaHUDWidget::OnCooldownTagChanged(FGameplayTag, int32)
{
	RefreshTimers();
}

void UMobaHUDWidget::RefreshTimers()
{
	const AGameStateBase* GameState = BoundGameState.Get();
	if (GameState && !GameState->IsA<AMobaGameState>() && ScorePlayers.Num() != GameState->PlayerArray.Num())
	{
		BindRoster();
	}

	const AMobaPlayerState* Player = OwnState.Get();
	const bool bRespawning = Player && GameState && Player->GetRespawnEndTime() > 0.0;
	if (RespawnText)
	{
		RespawnText->SetVisibility(bRespawning ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bRespawning)
		{
			const int32 Seconds = FMath::CeilToInt(FMath::Max(0.0,
				Player->GetRespawnEndTime() - GameState->GetServerWorldTimeSeconds()));
			RespawnText->SetText(Seconds > 0 ? FText::Format(LOCTEXT("RespawnTime", "{0} 秒后复活"), Seconds)
				: LOCTEXT("Respawning", "复活中"));
		}
	}

	if (!SkillQText)
	{
		return;
	}
	const UMobaAbilitySystemComponent* ASC = OwnASC.Get();
	FText SkillLabel = LOCTEXT("Q", "Q");
	bool bReady = false;
	if (ASC && !bRespawning && ASC->GetAbilityByInputTag(MobaTags::Ability_Skill_Q))
	{
		if (ASC->HasMatchingGameplayTag(MobaTags::Cooldown_Skill_Q))
		{
			const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				FGameplayTagContainer(MobaTags::Cooldown_Skill_Q));
			float Remaining = 0.0f;
			for (float Time : ASC->GetActiveEffectsTimeRemaining(Query))
			{
				Remaining = FMath::Max(Remaining, Time);
			}
			SkillLabel = Remaining > 0.0f ? FText::FromString(FString::Printf(TEXT("Q   %.1fs"), Remaining))
				: LOCTEXT("QCooldown", "Q   冷却中");
		}
		else if (!ASC->CanAffordAbilityByInputTag(MobaTags::Ability_Skill_Q))
		{
			SkillLabel = LOCTEXT("QNoMana", "Q   法力不足");
		}
		else
		{
			bReady = !ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun)
				&& !ASC->HasMatchingGameplayTag(MobaTags::State_Dead);
		}
	}
	SkillQText->SetText(SkillLabel);
	SkillQText->SetColorAndOpacity(FSlateColor(bReady ? ReadyColor : UnavailableColor));
}

#undef LOCTEXT_NAMESPACE
