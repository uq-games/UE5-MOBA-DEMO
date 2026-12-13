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
	auto Font = DamageText->GetFont();
	Font.OutlineSettings.OutlineSize = 2;
	Font.OutlineSettings.OutlineColor = FLinearColor(.026f, .01f, .014f);
	FLinearColor Color(1.f, .57f, .27f);
	switch (Style)
	{
	case EMobaNumberStyle::Magic:
		Color = FLinearColor(.78f, .34f, 1.f);
		break;
	case EMobaNumberStyle::Critical:
		Font.Size = FMath::RoundToInt(Font.Size * 1.35f);
		Color = FLinearColor(1.f, .4f, .04f);
		break;
	case EMobaNumberStyle::Gold:
	case EMobaNumberStyle::Healing:
		Color = Style == EMobaNumberStyle::Gold ? FLinearColor(1, .77f, .09f) : FLinearColor(.16f, 1, .45f);
		DamageText->SetText(FText::FromString(FString::Printf(
		    TEXT("+%d%s"), Value, Style == EMobaNumberStyle::Gold ? TEXT(" G") : TEXT(""))));
		break;
	default:
		break;
	}
	DamageText->SetFont(Font);
	DamageText->SetColorAndOpacity(FSlateColor(Color));
}
