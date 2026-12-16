#pragma once
#include "GameplayCueNotify_Actor.h"
#include "MobaGCN_Sigil.generated.h"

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
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaGoldenStaffActor> SupportClass;
	UPROPERTY(Transient) TObjectPtr<AMobaGoldenStaffActor> Support;
	TWeakObjectPtr<class USkeletalMeshComponent> Lifted;
	bool bPoleRising = false;
	TOptional<float> SavedClothBlend;
	void RestorePoleCloth();
	FVector OriginalLocation = FVector::ZeroVector;
	void RestoreMesh();
	void ClearSigil();
	virtual bool Recycle() override;
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Accent;
	UPROPERTY(Transient) TArray<TObjectPtr<class UParticleSystemComponent>> Particles;
	TWeakObjectPtr<AActor> Carrier;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> LoopVoice;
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
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaSkillIndicator> GuideClass;
	UPROPERTY(Transient) TObjectPtr<AMobaSkillIndicator> AnchorGuide;
	UPROPERTY(Transient) TObjectPtr<AMobaSkillIndicator> EnhancedGuide;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class USkeletalMesh> BeaconMesh;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> BeaconGlow;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> PulseMaterial;
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Beacon;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> BeaconMID;
	UPROPERTY(Transient) TObjectPtr<class AMobaVolumeFX> Volume;
	float ChargeDamage = 0;
	float BeaconPhase = 0.f;
	double LastVisualTime = 0;
	TWeakObjectPtr<USkeletalMeshComponent> ScaledBody;
	FVector InitialScale = FVector::OneVector;
	void AddCharge(float Amount)
	{
		if (ActiveStyle.IsValid() && FMath::IsFinite(Amount) && Amount > 0)
			ChargeDamage += Amount;
	}
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void ShrinkRing();
	double RingStart = 0;
	FTimerHandle RingTimer;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UDecalComponent> Inner;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UDecalComponent> OuterRing;
};
