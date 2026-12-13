#include "UI/MobaDamageNumberWidget.h"
#include "Components/TextBlock.h"

void UMobaDamageNumberWidget::Present(float DamageAmount)
{
 if (DamageText) DamageText->SetText(FText::AsNumber(FMath::RoundToInt(DamageAmount)));
 OnShowDamage(DamageAmount);
}
