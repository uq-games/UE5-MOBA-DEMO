#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/MobaDamageLag.h"
#include "UI/MobaFormBadge.h"
#include "MobaHealthBarWidget.generated.h"

class UAbilitySystemComponent;
class UMobaAttributeSet;
class UProgressBar;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UMobaStatusTimeline;
struct FGameplayTag;
struct FOnAttributeChangeData;

/**
 * 单位头顶血条/蓝条 UMG 基类，绑定到所属 ASC 的属性变化委托
 */
UCLASS()
class MOBADEMO_API UMobaHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

  public:
	void BindToAbilitySystem(UAbilitySystemComponent* InASC, const UMobaAttributeSet* InAttributeSet);
	void UnbindFromAbilitySystem();
	bool HasVisibleMark() const;

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float Delta) override;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> DamageLagBar;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> PendingHealBar;
	TWeakObjectPtr<class AMobaHeroCharacter> HealSource;
	FMobaDamageLag Lag;
	FMobaFormBadge FormTransition;
	virtual void NativeDestruct() override;

  protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnHealthChanged(float CurrentHealth, float MaxHealth);

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnManaChanged(float CurrentMana, float MaxMana);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthProgressBar;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ShieldProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ManaProgressBar;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Team")
	FLinearColor AlliedHealthColor = FLinearColor(0.30f, 0.85f, 0.38f);
	UPROPERTY(EditDefaultsOnly, Category = "UI|Team")
	FLinearColor EnemyHealthColor = FLinearColor(0.96f, 0.22f, 0.16f);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> StatusContainer;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> MarkBadgeContainer;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> EnergyContainer;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusLabel;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MarkBadgeText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> FormBadgeContainer;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> FormBadgeContainerEdge;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> EnhancedBadgeContainer;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> FrenzyBadgeContainer;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FormBadge;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> EnhancedBadge;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FrenzyBadge;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> StatusProgressBar;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> MarkEmblem;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> HealthSegmentOverlay;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UCanvasPanel> LevelBadgeContainer;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> LevelBadgeInk;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> LevelBadgeText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> EnergyProgressBar;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> LifeProgressBar;

  private:
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> PatienceProgressBar;
	TWeakObjectPtr<class AMobaNeutralCreepCharacter> Neutral;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> HeroName;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> HeartGauge;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> FormLogo;
	TWeakObjectPtr<AActor> BoundAvatar;
	TWeakObjectPtr<UWorld> BoundWorld;
	bool HasCurrentAvatar() const;
	void ReleaseBindings();
	void RefreshPatience();
	void RefreshStatus();
	void CollapseOverhead();
	void OnStatusTag(FGameplayTag Tag, int32 Count);
	void OnEnergy(const FOnAttributeChangeData&);
	TWeakObjectPtr<UMobaStatusTimeline> Timeline;
	FTimerHandle StatusTimer;
	float LastFateEnd = 0;
	float PulseStart = -1;

	void RefreshTeamColor();
	void RefreshLevel();
	TWeakObjectPtr<class UMobaInventoryComponent> LevelInventory;
	FTimerHandle TeamColorRetry;
	void HandleHealthAttributeChanged(const FOnAttributeChangeData& Data);
	void HandleManaAttributeChanged(const FOnAttributeChangeData& Data);
	void RefreshHealth();
	void RefreshMana();

	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	TWeakObjectPtr<const UMobaAttributeSet> BoundAttributeSet;

	FDelegateHandle HealthChangedHandle;
	FDelegateHandle MaxHealthChangedHandle;
	FDelegateHandle ManaChangedHandle;
	FDelegateHandle MaxManaChangedHandle;
};
