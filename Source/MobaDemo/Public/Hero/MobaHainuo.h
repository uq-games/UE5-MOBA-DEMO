#pragma once
#include "Hero/MobaHeroSkill.h"
#include "Combat/MobaProjectileBase.h"
#include "GameplayCueNotify_Actor.h"
#include "MobaHainuo.generated.h"

UCLASS()
class MOBADEMO_API AMobaGCN_Sigil : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()
  public:
	AMobaGCN_Sigil(const FObjectInitializer& Init);
	virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	virtual bool OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> RingMaterial;
	UPROPERTY(EditDefaultsOnly) FLinearColor Color = FLinearColor(.05f, .68f, 1.f);
	UPROPERTY(EditDefaultsOnly) float Radius = 110;
	UPROPERTY(EditDefaultsOnly) bool bDoubleRing = true;
	UPROPERTY(EditDefaultsOnly) float CountdownSeconds = 0;
	UPROPERTY(EditDefaultsOnly)
	float LiftHeight = 0;
	TWeakObjectPtr<class USkeletalMeshComponent> Lifted;
	FVector OriginalLocation = FVector::ZeroVector;
	void RestoreMesh();
	void ClearSigil();
	virtual bool Recycle() override;
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Accent;
	UPROPERTY(Transient) TArray<TObjectPtr<class UParticleSystemComponent>> Particles;
	TWeakObjectPtr<AActor> Carrier;
	FVector AccentSize, AccentOffset;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Star;
	FGameplayTag ActiveStyle;
	FTimerHandle VisualTimer;
	float NextPulse = 0;
	int32 PulseIndex = 0;
	void UpdateVisuals();
	void StopLayers();
	void ClearAnchorGuide();
	void AlignAnchorGuide();
	TWeakObjectPtr<USceneComponent> GuideRoot;
	FDelegateHandle GuideTransformHandle;
	void UpdateAnchor(AActor* Target, const class UMobaCuePalette* Palette, bool bVisible);
	UPROPERTY(Transient) TObjectPtr<class UMaterialBillboardComponent> AnchorCore;
	UPROPERTY(Transient) TObjectPtr<UDecalComponent> AnchorGuide;
	TWeakObjectPtr<USkeletalMeshComponent> HiddenBody;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void ShrinkRing();
	double RingStart = 0;
	FTimerHandle RingTimer;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UDecalComponent> Inner;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UDecalComponent> OuterRing;
};

UCLASS()
class MOBADEMO_API AMobaHainuoAnchor : public AActor, public IMobaTeamAgentInterface, public IAbilitySystemInterface
{
	GENERATED_BODY()
  public:
	AMobaHainuoAnchor();
	virtual bool IsNetRelevantFor(const AActor* Viewer, const AActor* Target, const FVector& Location) const override;
	virtual FGameplayTag GetMobaTeamTag_Implementation() const override
	{
		return Team;
	}
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) FGameplayTag Team;
	UPROPERTY(BlueprintReadOnly) float RecordedHealth = 0;
	UPROPERTY(BlueprintReadOnly) double RecordedTimestamp = 0;
	FVector RecordedLocation;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAbilitySystemComponent> ASC;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UMobaVisionComponent> Sight;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> BeaconEffect;
};

UCLASS()
class MOBADEMO_API AMobaHainuo : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	AMobaHainuo();
	virtual void PossessedBy(AController* NewController) override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void ChangeForm(bool bClose, bool bDash = false, TSubclassOf<UGameplayEffect> Reduced = nullptr,
	                TSubclassOf<UGameplayEffect> Full = nullptr);
	void Record();
	bool Rewind();
	bool CanRecall() const;
	UPROPERTY(Replicated, BlueprintReadOnly) TObjectPtr<AMobaHainuoAnchor> Anchor;

  protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Staff;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Ranged;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Melee;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaHainuoAnchor> AnchorClass;

  private:
	void ClearAnchor();
	FActiveGameplayEffectHandle Form;
};

UCLASS()
class MOBADEMO_API AMobaHainuoBolt : public AMobaProjectileBase
{
	GENERATED_BODY()
  protected:
	virtual float ImpactDamage(AActor& Target, float Raw) override;

  public:
	AMobaHainuoBolt();
	struct FVolley
	{
		TMap<TWeakObjectPtr<AActor>, int32> Hits;
		int32 Credits = 0;
	};
	TSharedPtr<FVolley> Volley;
	float BonusMagic = 0;
	void SetVolley(TSharedPtr<FVolley> Context)
	{
		Volley = Context;
		SetMagic();
	}
	virtual void OnServerHit(AActor& Target, float Damage) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MarkEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaProjectileBase> Echo;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> EchoDamage;
};

UCLASS()
class MOBADEMO_API UMobaGA_Hainuo : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const override;
	virtual float GetCastRangeFor(const UAbilitySystemComponent& ASC) const override;
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

  protected:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                        const FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaProjectileBase> Shot;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MarkEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Haste;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Recall;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UAnimMontage> Sweep;

  private:
	virtual bool BeginSequence(AActor* Source) override;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> Slow;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> HalfHaste;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<AMobaHainuoBolt> ExtraShot;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> HalfMelee;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> FullMelee;
	FTimerHandle Pulse;
	void ResolveDomain();
	FActiveGameplayEffectHandle Protection;
};
