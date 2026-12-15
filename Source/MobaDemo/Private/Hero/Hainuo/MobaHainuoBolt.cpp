#include "Hero/Hainuo/MobaHainuoBolt.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Structure/MobaTurretActor.h"
#include "EngineUtils.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Economy/MobaRecovery.h"
#include "Engine/OverlapResult.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
using namespace MobaTags;
void AMobaHainuoBolt::MarkFate(AActor* Source, AActor* Target, TSubclassOf<UGameplayEffect> Effect)
{
	auto* From = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Source);
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!From || !To || !Effect || !IMobaCombatUnitInterface::CanAttack(Source, Target) ||
	    CastChecked<IMobaCombatUnitInterface>(Target)->GetUnitTypeTag().MatchesTag(Unit_Structure))
		return;
	To->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(State_Mark_Hainuo));
	auto Spec = From->MakeOutgoingSpec(Effect, 1, From->MakeEffectContext());
	if (Spec.IsValid())
		From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To);
}
AMobaHainuoBolt::AMobaHainuoBolt()
{
	// M_StarCurrent is translucent. Keep Nanite for opaque assets, use the staff's
	// fallback mesh for the flying spear and echo only.
	Body->bDisallowNanite = true;
}

float AMobaHainuoBolt::ImpactDamage(AActor& Target, float Raw)
{
	if (!Volley)
		return Raw;
	int32& Count = Volley->Hits.FindOrAdd(&Target);
	if (Count++ > 0)
		return Raw * .3f;
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Target);
	if (To && To->HasMatchingGameplayTag(State_Mark_Hainuo) && Volley->Credits < 5)
		if (auto* From = Cast<UMobaAbilitySystemComponent>(
		        UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner())))
		{
			++Volley->Credits;
			From->ModifyCooldownByTag(Cooldown_Skill_Q, -.2f);
		}
	return Raw;
}
void AMobaHainuoBolt::OnServerHit(AActor& Target, float Damage)
{
	if (Volley)
	{
		MarkFate(GetOwner(), &Target, MarkEffect);
		return;
	}
	if (BonusMagic <= 0 || !EchoDamage || !IMobaCombatUnitInterface::CanAttack(GetOwner(), &Target))
		return;
	auto* From = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Target);
	if (!From || !To)
		return;
	auto Spec = From->MakeOutgoingSpec(EchoDamage, 1, From->MakeEffectContext());
	if (!Spec.IsValid())
		return;
	Spec.Data->AddDynamicAssetTag(Data_Damage_Magic);
	Spec.Data->SetSetByCallerMagnitude(Data_Damage, BonusMagic);
	From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To);
}
