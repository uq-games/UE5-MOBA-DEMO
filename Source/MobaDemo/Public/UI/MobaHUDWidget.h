#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/MobaDamageLag.h"
#include "UI/MobaFormBadge.h"
#include "UI/MobaSkillSlotViewState.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "MobaHUDWidget.generated.h"

class AGameStateBase;
class APlayerController;
class UWorld;
class AMobaGameState;
class AMobaPlayerState;
class UMobaHeroDefinition;
class UMobaAbilitySystemComponent;
class UProgressBar;
class UTextBlock;
struct FOnAttributeChangeData;

UCLASS(Abstract, Blueprintable)
class MOBADEMO_API UMobaHUDWidget : public UUserWidget
{
	GENERATED_BODY()

  public:
	UFUNCTION() void ToggleShop();
	UFUNCTION() void BuyRecommended();
	void ShowScoreboard(bool Show);
	UFUNCTION(BlueprintCallable) void RequestRematch();
	void Announce(FGameplayTag EventType, FGameplayTag TeamTag);
	void BindToPlayerState(AMobaPlayerState* PlayerState);

  private:
	UFUNCTION() void Solo();
	void RefreshDock();
	void UpdateScoreboard();
	FName TooltipHero;
	int32 LastClockSecond = INDEX_NONE;
	bool bLoadedPortraits = false;
	void RefreshStats();
	void SetDeathOpacity(float Opacity);
	void DrawSkill(const FMobaSkillSlotViewState& View, const UMobaHeroDefinition& Def);
	void RefreshSkills();
	void RefreshKillFeed();
	void RefreshSelectionClock(const AMobaGameState& Match, const AMobaPlayerState& Player);
	void LoadSelectionPortraits(const AMobaGameState& Match);
	void OnMatchPhaseChanged();

	// Own no widgets beyond the lifetime of the current tree.
	TMap<FName, TWeakObjectPtr<UWidget>> Parts;
	UWidget* FindPart(FName Id) const;
	void SetLabel(FName Id, const FString& Value);
	void SetPicture(FName Id, UTexture2D* Texture);
	// These names depend on the input slot, never on a mutable ability spec or a pawn.
	struct FSkillParts
	{
		FName Icon;
		FName Sweep;
		FName Frame;
		FName Counter;
		bool bCooling = false;
	};
	TMap<FGameplayTag, FSkillParts> SkillParts;
	struct FKillEntry
	{
		FGameplayTag Team;
		double Expires;
	};
	static constexpr int32 KillFeedSize = 3;
	TArray<FKillEntry, TInlineAllocator<KillFeedSize>> Feed;

  protected:
	UFUNCTION(BlueprintImplementableEvent) void OnMatchAnnouncement(FGameplayTag EventType, FGameplayTag TeamTag);
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<class UButton> RematchButton;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> BattleNews;
	double NewsDeadline = 0;
	UFUNCTION(BlueprintImplementableEvent)
	void OnHeroPassiveOrFormUpdated(FName HeroId, FGameplayTag State, int32 Stacks);
	UFUNCTION() void SelectFirst();
	UFUNCTION() void SelectSecond();
	UFUNCTION() void SelectThird();
	UFUNCTION() void LockHero();
	void SelectIndex(int32 Index);
	void RefreshSelection();
	virtual void RefreshPassive(const UMobaHeroDefinition& Definition, const UMobaAbilitySystemComponent& ASC);

	void RefreshEconomy();
	UFUNCTION(BlueprintImplementableEvent) void OnShopToggled(bool bOpen);
	UFUNCTION(BlueprintImplementableEvent) void OnEconomyUpdated(int32 Gold, int32 Level, int32 Experience, int32 Next);
	UFUNCTION(BlueprintImplementableEvent) void OnInventoryUpdated(const TArray<FName>& Items);
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> WalletText;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> ExperienceBar;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ShopPanel;

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnMatchEnded(bool bLocalPlayerWon, FGameplayTag WinningTeamTag);
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ResultBackdrop;
	UPROPERTY(EditDefaultsOnly, Category = "UI|Result", meta = (ClampMin = "0.0")) float ResultIntroDuration = 0.38f;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> VictoryPanel;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> DefeatPanel;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> BlueScore;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RedScore;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RespawnCountdown;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> SkillCooldown;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float Delta) override;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> DamageLagBar;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> PendingHealBar;
	TWeakObjectPtr<class AMobaHeroCharacter> HealSource;
	UFUNCTION() void BindHealSource(APawn* Previous, APawn* Pawn);
	FMobaDamageLag Lag;
	FMobaFormBadge FormTransition;
	float DeathOpacity = 0;
	bool bShowDeath = false;
	bool bCanQuickBuy = false;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI|Skills")
	TArray<FGameplayTag> TrackedSkillInputTags;

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnScoreUpdated(int32 BlueKills, int32 RedKills);

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnAttributesUpdated(float Health, float MaxHealth, float Mana, float MaxMana);

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnRespawnStateUpdated(bool bIsRespawning, float RemainingSeconds);

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnSkillSlotUpdated(const FMobaSkillSlotViewState& SlotState);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ManaBar;

  private:
	bool bDisplayedResult = false;
	void RefreshMatchResult();
	void AnimateMatchResult();
	TWeakObjectPtr<UWidget> ActiveResultPanel;
	double ResultStartTime = 0.0;
	FTimerHandle ResultAnimationTimer;
	void BindGameState(AGameStateBase* GameState);
	void UnbindGameState();
	void UnbindWorld();
	void BindRoster();
	void UnbindRoster();
	void UnbindPlayerState();
	void RefreshScore();
	void RefreshAttributes();
	void RefreshTimers();
	void OnAttributeChanged(const FOnAttributeChangeData& Data);
	void OnAbilityTagChanged(FGameplayTag Tag, int32 Count);

	TWeakObjectPtr<AMobaPlayerState> OwnState;
	TWeakObjectPtr<UMobaAbilitySystemComponent> OwnASC;
	TWeakObjectPtr<APlayerController> BoundController;
	TWeakObjectPtr<UWorld> BoundWorld;
	TWeakObjectPtr<AGameStateBase> BoundGameState;
	TArray<TWeakObjectPtr<AMobaPlayerState>> ScorePlayers;
	TArray<TPair<FGameplayAttribute, FDelegateHandle>> AttributeBindings;
	FDelegateHandle AbilityTagBinding;
	FTimerHandle RefreshTimer;
};
