#pragma once

#include "GameFramework/Actor.h"
#include "MobaDamageNumber.generated.h"

enum class EMobaNumberStyle : uint8
{
	Damage,
	Critical,
	Healing,
	Gold,
	Magic
};
class UMobaDamageNumberWidget;
class UWidgetComponent;

UCLASS(Blueprintable, NotPlaceable)
class MOBADEMO_API AMobaDamageNumber : public AActor
{
	GENERATED_BODY()

  public:
	AMobaDamageNumber();
	void ShowDamage(float Damage, EMobaNumberStyle Style = EMobaNumberStyle::Damage);

  protected:
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage Number")
	TObjectPtr<UWidgetComponent> NumberWidget;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage Number")
	TSubclassOf<UMobaDamageNumberWidget> DamageWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage Number", meta = (ClampMin = "0.01"))
	float DisplayDuration = 0.82f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage Number")
	float RiseDistance = 0.0f;

  private:
	FVector2D LaneOffset = FVector2D::ZeroVector;
};
