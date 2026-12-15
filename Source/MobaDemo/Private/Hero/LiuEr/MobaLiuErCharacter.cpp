#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
float AMobaLiuErCharacter::GetEnergyRangeScale() const
{
	const auto* Stats = GetAttributeSet();
	return Stats ? 1.f + .25f * FMath::Clamp(Stats->GetEnergy() / 60.f, 0.f, 1.f) : 1.f;
}
void AMobaLiuErCharacter::AddEnergy(float Delta)
{
	if (auto* Stats = GetAttributeSet(); HasAuthority() && Stats && FMath::IsFinite(Delta))
		Stats->SetEnergy(FMath::Clamp(Stats->GetEnergy() + Delta, 0.f, Stats->GetMaxEnergy()));
}
void AMobaLiuErCharacter::ConsumeEnergy(float Amount)
{
	AddEnergy(-FMath::Max(0.f, Amount));
}
