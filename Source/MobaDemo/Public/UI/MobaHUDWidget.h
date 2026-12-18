#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/MobaDamageLag.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "Styling/SlateColor.h"
#include "MobaHUDWidget.generated.h"

class AGameStateBase;
class AMobaPlayerState;
class UMobaAbilitySystemComponent;
class UProgressBar;
class UTextBlock;
struct FOnAttributeChangeData;

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaSkillSlotViewState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	FGameplayTag InputTag;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bGranted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bIsReady = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bIsOnCooldown = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float CooldownRemaining = 0.0f;
	UPROPERTY(BlueprintReadOnly) int32 CurrentCharges = 0;
	UPROPERTY(BlueprintReadOnly) int32 MaxCharges = 0;
	UPROPERTY(BlueprintReadOnly) float RechargeRemaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float CooldownDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bCanAffordCost = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bBlockedByOwnerState = false;
};

UCLASS(Abstract, Blueprintable)
class MOBADEMO_API UMobaHUDWidget : public UUserWidget
{
	GENERATED_BODY()

  public:
	UFUNCTION() void ToggleShop();
	UFUNCTION() void BuyRecommended();
	UFUNCTION() void Solo();
	void RefreshDock();
	void ShowScoreboard(bool Show);
	void UpdateScoreboard();
	FName TooltipHero;
	void DrawSkill(const FMobaSkillSlotViewState& View, const class UMobaHeroDefinition& Def);
	void Label9(FName Id, const FString& Value);
	TSet<FName> Cooling;
	void Picture(FName Id, UTexture2D* Texture);
	TArray<FGameplayTag> Feed;
	TArray<double> FeedExpiry;

	UFUNCTION(BlueprintCallable) void RequestRematch();
	UFUNCTION(BlueprintImplementableEvent) void OnMatchAnnouncement(FGameplayTag EventType, FGameplayTag TeamTag);
	void Announce(FGameplayTag EventType, FGameplayTag TeamTag);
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
	virtual void RefreshPassive(const class UMobaHeroDefinition& Definition, const UMobaAbilitySystemComponent& ASC);

	void RefreshEconomy();
	UFUNCTION(BlueprintImplementableEvent) void OnShopToggled(bool bOpen);
	UFUNCTION(BlueprintImplementableEvent) void OnEconomyUpdated(int32 Gold, int32 Level, int32 Experience, int32 Next);
	UFUNCTION(BlueprintImplementableEvent) void OnInventoryUpdated(const TArray<FName>& Items);
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> WalletText;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> ExperienceBar;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ShopPanel;
	void BindToPlayerState(AMobaPlayerState* PlayerState);

  protected:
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
	UPROPERTY(EditDefaultsOnly, Category = "UI|Skills") FGameplayTag FeaturedInputTag;
	UPROPERTY(EditDefaultsOnly, Category = "UI|Skills") FText ReadySkillLabel;
	UPROPERTY(EditDefaultsOnly, Category = "UI|Skills") FText BlockedSkillLabel;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float Delta) override;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> DamageLagBar;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> PendingHealBar;
	TWeakObjectPtr<class AMobaHeroCharacter> HealSource;
	UFUNCTION() void BindHealSource(APawn* Previous, APawn* Pawn);
	FMobaDamageLag Lag;
	bool bLastMelee = false;
	float BadgePulse = 0;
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
	TWeakObjectPtr<AGameStateBase> BoundGameState;
	TArray<TWeakObjectPtr<AMobaPlayerState>> ScorePlayers;
	TArray<TPair<FGameplayAttribute, FDelegateHandle>> AttributeBindings;
	FDelegateHandle AbilityTagBinding;
	FTimerHandle RefreshTimer;
};
