#pragma once

#include "Combat/MobaCombatAimInterface.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "MobaPlayerController.generated.h"

class AMobaSkillIndicator;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class UMobaCameraControlComponent;
class UMobaClickMoveComponent;
class UMobaHUDWidget;
class UMobaInputConfig;
struct FMobaAbilityInputBinding;

UCLASS()
class MOBADEMO_API AMobaPlayerController : public APlayerController, public IMobaCombatAimInterface
{
	GENERATED_BODY()

  public:
	AMobaPlayerController();
	const class UMobaHeroDefinition* LocalHeroDefinition() const;
	void PlayLocalEffect(const TSoftObjectPtr<class USoundBase>& Clip) const;
	UFUNCTION(Server, Reliable) void Server_RequestRematch();
	UFUNCTION(Client, Unreliable)
	void Client_Announce(FGameplayTag Event, FGameplayTag Team);
	UFUNCTION(Client, Unreliable) void Client_PlayFeedback(FSoftObjectPath Clip, FVector_NetQuantize Origin);
	UPROPERTY(EditDefaultsOnly) TSoftObjectPtr<class USoundBase> ShopSound;
	UPROPERTY(EditDefaultsOnly) TSoftObjectPtr<class USoundBase> LevelSound;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UParticleSystem> LevelBurst;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaDamageNumber> RewardNumber;
	UFUNCTION(Client, Unreliable)
	void Client_Reward(FVector_NetQuantize Location, int32 Gold, bool Leveled);

	UFUNCTION(Server, Reliable)
	void Server_DemoCommand(uint8 Action, int32 Value);
	UFUNCTION(Server, Reliable, BlueprintCallable)
	void Server_SelectHero(FName HeroId);
	UFUNCTION(Server, Reliable, BlueprintCallable) void Server_LockInHero();
	UFUNCTION(Server, Reliable, BlueprintCallable)
	void Server_StartSoloBotMatch(FName DesiredEnemyHeroId);
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Shop")
	void Server_PurchaseItem(FName ItemId);
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Shop")
	void Server_SellItem(int32 SlotIndex);
	void ToggleShop();
	void QuickBuy();
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ScoreboardAction;
	void OpenScoreboard();
	void CloseScoreboard();
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> QuickBuyAction;
	void ChannelMove();
	void MoveWhilePeeking();
	bool HasSkillPreview() const
	{
		return bHoldingCharge || ActivePreviewInputTag.IsValid();
	}
	bool HasBufferedInput() const { return Buffered.Tag.IsValid(); }
	void InterruptIdleAttack();
	virtual void SetPawn(APawn* InPawn) override;
	UFUNCTION(Server, Reliable)
	void Server_ChannelInput(APawn* Sender, uint8 Action, FVector_NetQuantize Point, FGameplayTag Input);
	bool bHoldingCharge = false;
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ShopAction;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel) override;
	virtual void UpdateCameraManager(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopAutoMove();

	virtual bool CursorPoint(const APawn& User, FVector& Point, AActor*& Target) const override;
	virtual AActor* GetCombatAimTarget() const override;
	virtual FVector GetCombatAimDirection(const APawn& Hero) const override;
	bool TraceCombatCursor(const APawn& Hero, FHitResult& Hit) const;

  protected:
	virtual void OnRep_PlayerState() override;
	void CheckSkillFeedback(FGameplayTag InputTag);
	double NextSkillFeedback = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UMobaCameraControlComponent> CameraControl;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<UMobaClickMoveComponent> ClickMove;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UMobaHUDWidget> BattleHUDClass;

	UPROPERTY(EditDefaultsOnly, Category = "Presentation")
	TSubclassOf<AMobaSkillIndicator> SkillIndicatorClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ZoomAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> StopMoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat")
	TObjectPtr<UMobaInputConfig> InputConfig;

  private:
	void BindAbilityInput(UEnhancedInputComponent& Input, const FMobaAbilityInputBinding& Binding);
	void ActivateAbilityInput(FGameplayTag InputTag);
	void StartPreview(FGameplayTag InputTag);
	void BeginHeldCharge();
	FTimerHandle ChargeRetry;
	struct FComboRequest
	{
		FGameplayTag Tag;
		FVector Direction = FVector::ZeroVector;
		FVector Point = FVector::ZeroVector;
		TWeakObjectPtr<AActor> Target;
		TWeakObjectPtr<APawn> Pawn;
		double Expires = 0;
		TWeakObjectPtr<class UMobaTargetedMontageAbility> Predecessor;
		double Contact = 0;
		double ConfirmBy = 0;
	};
	FComboRequest Buffered;
	FTimerHandle BufferTimer;
	bool bPlayingRequest = false;
	UPROPERTY(EditDefaultsOnly, Category="Input") TObjectPtr<UInputAction> ManualStrikeAction;
	void ManualStrike();
	void QueueCombo(FGameplayTag Tag);
	void TryCombo();
	void ClearCombo();
	void ReleaseCharge(FVector Point, FGameplayTag InputTag);
	void CommitPreview(FGameplayTag InputTag);
	void CancelPreview(FGameplayTag InputTag);
	void UpdateSkillPreview();
	double ChargePreviewStart = 0;
	float CommittingLockRange = 0;
	AActor* PreviewCandidate(const APawn& Hero, FVector Point, AActor* Direct, float Range) const;
	const APawn* GetLivingCameraTarget() const;

	// Legacy serialized slots used by the current controller Blueprint before
	// input migration.
	UPROPERTY()
	TObjectPtr<UInputAction> BasicAttackAction;

	UPROPERTY()
	TObjectPtr<UInputAction> SkillQAction;

	UPROPERTY(Transient)
	TObjectPtr<UMobaHUDWidget> BattleHUD;

	UPROPERTY(Transient)
	TObjectPtr<AMobaSkillIndicator> SkillIndicator;

	FGameplayTag ActivePreviewInputTag;
	TWeakObjectPtr<const APawn> PreviewPawn;
};
