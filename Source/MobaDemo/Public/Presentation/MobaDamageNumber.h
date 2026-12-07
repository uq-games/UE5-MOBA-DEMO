#pragma once

#include "GameFramework/Actor.h"
#include "MobaDamageNumber.generated.h"

class UWidgetComponent;

UCLASS(NotPlaceable)
class MOBADEMO_API AMobaDamageNumber : public AActor
{
	GENERATED_BODY()

public:
	AMobaDamageNumber();
	void ShowDamage(float Damage);

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Damage Number")
	TObjectPtr<UWidgetComponent> NumberWidget;
};
