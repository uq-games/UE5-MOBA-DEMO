#pragma once
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "MobaVision.generated.h"

class UBoxComponent;
class UAbilitySystemComponent;
class UGameplayAbility;

UCLASS()
class MOBADEMO_API AMobaBushVolume : public AActor
{
	GENERATED_BODY()
  public:
	AMobaBushVolume();
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly) int32 BushId = 1;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Region;
	bool Contains(const FVector &Location) const;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};

UCLASS()
class MOBADEMO_API UMobaVisionComponent : public UActorComponent
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) float VisionRadius = 1100.f;
	bool bDynamicMarker = false;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly) int32 CurrentBushId = -1;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly) uint8 TeamVisibilityMask = 0;
	FGameplayTag Team() const;
	bool ProvidesVision() const;
	void UpdateBush(int32 Id);
	void Reveal();

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
	void Committed(UGameplayAbility *Ability);
	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	friend class UMobaVisionSubsystem;
	void BindASC();
};

UCLASS()
class MOBADEMO_API UMobaVisionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
  public:
	virtual void OnWorldBeginPlay(UWorld &World) override;
	virtual void Deinitialize() override;
	bool IsActorVisibleToTeam(const AActor *Actor, FGameplayTag Team) const;
	static bool CanSee(const AActor *Source, const AActor *Target);
	int32 BushAt(const FVector &Location) const;
	void Update();
	TSet<TWeakObjectPtr<UMobaVisionComponent>> Units;
	TSet<TWeakObjectPtr<AMobaBushVolume>> Bushes;

  private:
	FTimerHandle Timer;
	bool bUpdating = false;
};
