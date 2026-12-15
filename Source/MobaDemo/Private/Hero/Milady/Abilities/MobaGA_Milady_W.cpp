#include "Hero/Milady/Abilities/MobaGA_Milady_W.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Hero/Milady/MobaSignalDevice.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Engine/OverlapResult.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

bool UMobaGA_Milady_W::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                          const FGameplayAbilityActorInfo* Info,
                                          const FGameplayTagContainer* SourceTags,
                                          const FGameplayTagContainer* TargetTags,
                                          FGameplayTagContainer* OptionalRelevantTags) const
{
	auto* Hero = Info ? Cast<AMobaMilady>(Info->AvatarActor.Get()) : nullptr;
	return Hero && (Hero->Charges->State.Current > 0) &&
	       Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, OptionalRelevantTags);
}
bool UMobaGA_Milady_W::ValidateCursor(AActor* Source)
{
	if (!Source->HasAuthority())
		return true;
	const FVector Origin = Source->GetActorLocation();
	const FVector Dir = (CursorLocation - Origin).GetSafeNormal2D();
	const float Length = FMath::Min<double>(FVector::Dist2D(CursorLocation, Origin), GetCastRange());
	for (float D = Length; D >= -25; D -= 25)
		if (MobaMiladyDrop::Project(GetWorld(), Origin + Dir * FMath::Max(0.f, D), CursorLocation) &&
		    FVector::Dist2D(Origin, CursorLocation) <= GetCastRange() + 1)
			return true;
	return false;
}
UAnimMontage* UMobaGA_Milady_W::PrepareAttack(AActor* Source)
{
	if (Source->HasAuthority())
		CastChecked<AMobaMilady>(Source)->Charges->Spend();
	return AttackMontage;
}
void UMobaGA_Milady_W::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaMilady>(Source);
	Impact(GameplayCue_Milady_Drop, CursorLocation, Preview.Radius);
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->OverlapMultiByObjectType(Hits, CursorLocation + FVector(0, 0, 70), FQuat::Identity, Objects,
	                                     FCollisionShape::MakeSphere(Preview.Radius));
	TSet<AActor*> Seen;
	for (const auto& Hit : Hits)
		if (auto* Enemy = Hit.GetActor(); CanHit(Hero, Enemy) && !Seen.Contains(Enemy))
		{
			Seen.Add(Enemy);
			ApplyTaggedDamage(Enemy, CalculateSkillDamage() + 20 * (Rank() - 1), false, false, true);
		}
	Hero->Deploy(CursorLocation, 2, ActivationEffect);
}
