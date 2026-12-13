#pragma once

#include "Blueprint/UserWidget.h"
#include "MobaDamageNumberWidget.generated.h"

class UTextBlock;
enum class EMobaNumberStyle : uint8;

UCLASS(Abstract, Blueprintable)
class MOBADEMO_API UMobaDamageNumberWidget : public UUserWidget
{
	GENERATED_BODY()

  public:
	UFUNCTION(BlueprintImplementableEvent, Category = "Damage Number")
	void OnShowDamage(float DamageAmount);
	void Present(float DamageAmount, EMobaNumberStyle Style);

  protected:
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> DamageText;
};
