#include "UI/MobaDamageNumberWidget.h"
#include "Components/TextBlock.h"
#include "Presentation/MobaDamageNumber.h"

void UMobaDamageNumberWidget::Present(float DamageAmount, EMobaNumberStyle Style)
{
	if (!DamageText)
		return;
	const int32 Value = FMath::RoundToInt(DamageAmount);
	DamageText->SetText(FText::AsNumber(Value));
	OnShowDamage(DamageAmount);
	if (Style == EMobaNumberStyle::Damage)
		return;
	auto Font = DamageText->GetFont();
	Font.OutlineSettings.OutlineSize = 2;
	Font.OutlineSettings.OutlineColor = FLinearColor(.026f, .01f, .014f);
	if (Style == EMobaNumberStyle::Critical)
		Font.Size = FMath::RoundToInt(Font.Size * 1.35f);
	else
		DamageText->SetText(
		    FText::FromString(FString::Printf(TEXT("+%d%s"), Value, Style == EMobaNumberStyle::Gold ? TEXT(" G") : TEXT(""))));
	DamageText->SetFont(Font);
	DamageText->SetColorAndOpacity(
	    FSlateColor(Style == EMobaNumberStyle::Healing ? FLinearColor(.16f, 1, .45f) : FLinearColor(1, .72f, .09f)));
}
