#include "UI/MobaFormBadge.h"
#include "Components/Widget.h"
#include "Materials/MaterialInstanceDynamic.h"

void FMobaFormBadge::SetForm(UMaterialInstanceDynamic* Material, bool bMelee)
{
	if (bLastMelee != bMelee)
		Remaining = Duration;
	bLastMelee = bMelee;
	if (Material)
		Material->SetScalarParameterValue(TEXT("Melee"), bMelee ? 1.f : 0.f);
}

void FMobaFormBadge::Tick(UWidget* Icon, float Delta)
{
	if (Remaining <= 0.f)
		return;
	Remaining = FMath::Max(0.f, Remaining - Delta);
	if (Icon)
	{
		const float Scale = 1.f + .32f * FMath::Sin(PI * Remaining / Duration);
		Icon->SetRenderScale(FVector2D(Scale, Scale));
	}
}

void FMobaFormBadge::Reset(UWidget* Icon)
{
	if (Remaining > 0.f && Icon)
		Icon->SetRenderScale(FVector2D(1., 1.));
	*this = {};
}
