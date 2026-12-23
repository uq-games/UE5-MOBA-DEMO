#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UWidget;

// A repeated status refresh must not restart the transition. Each Slate consumer
// has its own clock and releases the transform when the widget is reused.
struct MOBADEMO_API FMobaFormBadge
{
	void SetForm(UMaterialInstanceDynamic* Material, bool bMelee);
	void Tick(UWidget* Icon, float Delta);
	void Reset(UWidget* Icon);

private:
	static constexpr float Duration = .3f;
	bool bLastMelee = false;
	float Remaining = 0.f;
};
