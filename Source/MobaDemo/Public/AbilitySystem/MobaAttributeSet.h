#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "MobaAttributeSet.generated.h"

#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

struct FGameplayEffectModCallbackData;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FMobaShieldAbsorbed, AActor*, Victim, AActor*, Attacker, float, Amount);

/**
 * MOBA 核心战斗属性集与 Meta 属性骨架
 */
UCLASS()
class MOBADEMO_API UMobaAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
  virtual void PostAttributeChange(const FGameplayAttribute &Attribute, float OldValue, float NewValue) override;
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CritChance, Category = "Attributes")
  FGameplayAttributeData CritChance;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, CritChance)
  UFUNCTION()
  void OnRep_CritChance(const FGameplayAttributeData &Previous);
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CritDamage, Category = "Attributes")
  FGameplayAttributeData CritDamage;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, CritDamage)
  UFUNCTION()
  void OnRep_CritDamage(const FGameplayAttributeData &Previous);
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Energy, Category = "Attributes")
  FGameplayAttributeData Energy;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, Energy)
  UFUNCTION()
  void OnRep_Energy(const FGameplayAttributeData &Previous);
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxEnergy, Category = "Attributes")
  FGameplayAttributeData MaxEnergy;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, MaxEnergy)
  UFUNCTION()
  void OnRep_MaxEnergy(const FGameplayAttributeData &Previous);
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_DamageReduction, Category = "Attributes")
  FGameplayAttributeData DamageReduction;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, DamageReduction)
  UFUNCTION()
  void OnRep_DamageReduction(const FGameplayAttributeData &Previous);
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_LifeSteal, Category = "Attributes")
  FGameplayAttributeData LifeSteal;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, LifeSteal)
  UFUNCTION()
  void OnRep_LifeSteal(const FGameplayAttributeData &Previous);

  UMobaAttributeSet();

  virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
  virtual void PreAttributeChange(const FGameplayAttribute &Attribute, float &NewValue) override;
  virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData &Data) override;

  UPROPERTY(BlueprintAssignable, Category = "Attributes")
  FMobaShieldAbsorbed OnShieldAbsorbedDamage;

  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Shield, Category = "Attributes")
  FGameplayAttributeData Shield;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, Shield)
  UFUNCTION()
  void OnRep_Shield(const FGameplayAttributeData &OldValue);

  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AbilityPower, Category = "Attributes")
  FGameplayAttributeData AbilityPower;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, AbilityPower)
  UFUNCTION()
  void OnRep_AbilityPower(const FGameplayAttributeData &OldValue);

  //~ Vital Attributes
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Attributes|Vital")
  FGameplayAttributeData Health;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, Health)

  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Attributes|Vital")
  FGameplayAttributeData MaxHealth;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, MaxHealth)

  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Mana, Category = "Attributes|Vital")
  FGameplayAttributeData Mana;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, Mana)

  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxMana, Category = "Attributes|Vital")
  FGameplayAttributeData MaxMana;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, MaxMana)

  //~ Combat Attributes
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AttackDamage, Category = "Attributes|Combat")
  FGameplayAttributeData AttackDamage;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, AttackDamage)

  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Armor, Category = "Attributes|Combat")
  FGameplayAttributeData Armor;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, Armor)

  //~ Movement Attributes
  UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MoveSpeed, Category = "Attributes|Movement")
  FGameplayAttributeData MoveSpeed;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, MoveSpeed)

  //~ Meta Attributes (纯服务端非同步计算通道，严禁加 Replicated)
  UPROPERTY(BlueprintReadOnly, Category = "Attributes|Meta")
  FGameplayAttributeData IncomingDamage;
  ATTRIBUTE_ACCESSORS(UMobaAttributeSet, IncomingDamage)

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldHealth);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth);

	UFUNCTION()
	void OnRep_Mana(const FGameplayAttributeData& OldMana);

	UFUNCTION()
	void OnRep_MaxMana(const FGameplayAttributeData& OldMaxMana);

	UFUNCTION()
	void OnRep_AttackDamage(const FGameplayAttributeData& OldAttackDamage);

	UFUNCTION()
	void OnRep_Armor(const FGameplayAttributeData& OldArmor);

	UFUNCTION()
	void OnRep_MoveSpeed(const FGameplayAttributeData& OldMoveSpeed);
};
