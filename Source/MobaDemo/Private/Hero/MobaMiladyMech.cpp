#include "Hero/MobaMilady.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaLaneSpawner.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
using namespace MobaTags;
UMobaMechStats::UMobaMechStats()
{
	auto Add = [this](FGameplayAttribute Attr, FGameplayTag Key) {
		auto &Mod = Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = Attr;
		Mod.ModifierOp = EGameplayModOp::Override;
		FSetByCallerFloat Value;
		Value.DataTag = Key;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Value);
	};
	Add(UMobaAttributeSet::GetMaxHealthAttribute(), Data_Mech_Health);
	Add(UMobaAttributeSet::GetHealthAttribute(), Data_Mech_Health);
	Add(UMobaAttributeSet::GetAttackDamageAttribute(), Data_Mech_Attack);
}
AMobaMiladyMechCharacter::AMobaMiladyMechCharacter()
{
	UnitTypeTag = Unit_Summon_Mech;
	InheritedAttackRatio = 0;
	AIControllerClass = AMobaSummonAIController::StaticClass();
}
void AMobaMiladyMechCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
		return;
	auto *Hero = Cast<AMobaMilady>(SummonerActor.Get());
	if (!Hero || !Hero->GetAttributeSet())
		return;
	const float Power = Hero->GetAttributeSet()->GetAbilityPower();
	auto Spec = OwnedASC->MakeOutgoingSpec(UMobaMechStats::StaticClass(), 1, OwnedASC->MakeEffectContext());
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(Data_Mech_Health, 240.f + .35f * Power);
		Spec.Data->SetSetByCallerMagnitude(Data_Mech_Attack, 35.f + .25f * Power);
		OwnedASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
	for (TActorIterator<AMobaLaneSpawner> It(GetWorld()); It; ++It)
	{
		if (It->Team() != GetTeamTag())
			continue;
		TArray<TObjectPtr<AActor>> Route;
		const float Sign = GetTeamTag() == Team_Blue ? 1.f : -1.f;
		for (const auto &Goal : It->Route())
			if (Goal && (Goal->GetActorLocation().X - GetActorLocation().X) * Sign > 0)
				Route.Add(Goal);
		InitializeLane(GetTeamTag(), Route);
		break;
	}
}
AMobaSummonAIController::AMobaSummonAIController()
{
	AggroRadius = 1000;
	LeashDistance = 2200;
	AttackInterval = .86f;
	ThinkInterval = .15f;
}
AActor *AMobaSummonAIController::SelectPriorityTarget() const
{
	auto *Mech = Cast<AMobaMiladyMechCharacter>(GetPawn());
	if (!Mech)
		return nullptr;
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->OverlapMultiByObjectType(Hits, Mech->GetActorLocation(), FQuat::Identity, Objects,
										 FCollisionShape::MakeSphere(AggroRadius));
	AActor *Best = nullptr;
	float Nearest = AggroRadius;
	for (auto &Hit : Hits)
	{
		auto *Other = Hit.GetActor();
		if (!IMobaCombatUnitInterface::CanAttack(Mech, Other) || !UMobaVisionSubsystem::CanSee(Mech, Other))
			continue;
		auto *I = Cast<IAbilitySystemInterface>(Other);
		auto *OtherASC = I ? I->GetAbilitySystemComponent() : nullptr;
		if (OtherASC && OtherASC->HasMatchingGameplayTag(State_Mark_MiladyUlt))
			return Other;
		if (CastChecked<IMobaCombatUnitInterface>(Other)->GetUnitTypeTag().MatchesTag(Unit_Structure))
			continue;
		const float Dist = IMobaCombatUnitInterface::EdgeDistance(*Mech, *Other);
		if (Dist < Nearest)
		{
			Best = Other;
			Nearest = Dist;
		}
	}
	return Best;
}
