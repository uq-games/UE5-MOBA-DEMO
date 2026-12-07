#pragma once

#include "Blueprint/UserWidget.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "MobaHUDWidget.generated.h"

class AGameStateBase;
class AMobaPlayerState;
class UMobaAbilitySystemComponent;
class UProgressBar;
class UTextBlock;
struct FOnAttributeChangeData;

UCLASS(Blueprintable)
class MOBADEMO_API UMobaHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void BindToPlayerState(AMobaPlayerState* PlayerState);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ScoreText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HealthText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ManaText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SkillQText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> RespawnText;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ManaBar;

private:
	void BuildNativeLayout();
	void BindGameState(AGameStateBase* GameState);
	void BindRoster();
	void UnbindRoster();
	void UnbindPlayerState();
	void RefreshScore();
	void RefreshAttributes();
	void RefreshTimers();
	void OnAttributeChanged(const FOnAttributeChangeData& Data);
	void OnCooldownTagChanged(FGameplayTag Tag, int32 Count);

	TWeakObjectPtr<AMobaPlayerState> OwnState;
	TWeakObjectPtr<UMobaAbilitySystemComponent> OwnASC;
	TWeakObjectPtr<AGameStateBase> BoundGameState;
	TArray<TWeakObjectPtr<AMobaPlayerState>> ScorePlayers;
	TArray<TPair<FGameplayAttribute, FDelegateHandle>> AttributeBindings;
	FDelegateHandle CooldownBinding;
	FTimerHandle RefreshTimer;
};
