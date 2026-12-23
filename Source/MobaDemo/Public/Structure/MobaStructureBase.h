#pragma once

#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "AbilitySystemInterface.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "MobaStructureBase.generated.h"

class UCapsuleComponent;
class UStaticMeshComponent;
class UWidgetComponent;
class UMobaAbilitySystemComponent;
class UMobaAttributeSet;
class UGameplayEffect;
class UParticleSystem;

UCLASS(Abstract, Blueprintable)
class MOBADEMO_API AMobaStructureBase : public AActor,
                                        public IAbilitySystemInterface,
                                        public IMobaTeamAgentInterface,
                                        public IMobaCombatUnitInterface
{
	GENERATED_BODY()
  public:
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UMobaStatusTimeline> StatusTimeline;
	AMobaStructureBase();
	UWidgetComponent* GetHealthBarComponent() const { return HealthBar.Get(); }
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vision") TObjectPtr<class UMobaVisionComponent> Vision;
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual FGameplayTag GetMobaTeamTag_Implementation() const override
	{
		return TeamTag;
	}
	virtual bool IsUnitDead() const override
	{
		return bDestroyed;
	}
	virtual void HandleUnitDeath(AActor* Killer) override;
	virtual bool IsTargetableForCombat() const override;
	virtual float GetCombatRadius() const override;
	virtual FGameplayTag GetUnitTypeTag() const override
	{
		return UnitTypeTag;
	}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	void RefreshProtectionState();

  protected:
	bool RestoreTower(float Health);
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TSoftObjectPtr<class USoundBase> DestructionSound;
	virtual void BeginPlay() override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Structure")
	TObjectPtr<UCapsuleComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Structure")
	TObjectPtr<UStaticMeshComponent> StructureMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Structure")
	TObjectPtr<UWidgetComponent> HealthBar;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS")
	TObjectPtr<UMobaAbilitySystemComponent> ASC;
	UPROPERTY()
	TObjectPtr<UMobaAttributeSet> Attributes;
	UPROPERTY(EditDefaultsOnly, Category = "GAS")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffect;
	UPROPERTY(EditDefaultsOnly, Category = "GAS")
	TSubclassOf<UGameplayEffect> ProtectedEffectClass;
	UPROPERTY(EditAnywhere, ReplicatedUsing = OnRep_TeamTag, BlueprintReadOnly, Category = "Team")
	FGameplayTag TeamTag;
	UPROPERTY(EditDefaultsOnly, Category = "Structure")
	FGameplayTag UnitTypeTag;
	UPROPERTY(EditInstanceOnly, Category = "Structure")
	TArray<TObjectPtr<AMobaStructureBase>> PrerequisiteStructures;
	UPROPERTY(EditInstanceOnly, Category = "Structure")
	TArray<TObjectPtr<AActor>> MapVisuals;
	UPROPERTY(EditDefaultsOnly, Category = "Structure")
	TObjectPtr<UParticleSystem> DestructionBurst;
	UFUNCTION(BlueprintImplementableEvent)
	void OnStructureDestroyed();
	UFUNCTION(BlueprintImplementableEvent)
	void OnTeamTagUpdated(FGameplayTag NewTeam);

  private:
	UFUNCTION()
	void OnRep_TeamTag();
	UFUNCTION()
	void OnRep_Destroyed();
	UPROPERTY(ReplicatedUsing = OnRep_Destroyed)
	bool bDestroyed = false;
	bool bLooseProtection = false;
	FActiveGameplayEffectHandle Protection;
};
