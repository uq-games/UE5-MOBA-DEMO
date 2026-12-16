#include "Hero/Milady/MobaMiladyMechCharacter.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaLaneSpawner.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/OverlapResult.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
using namespace MobaTags;
UMobaMechStats::UMobaMechStats()
{
	auto Add = [this](FGameplayAttribute Attr, FGameplayTag Key) {
		auto& Mod = Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = Attr;
		Mod.ModifierOp = EGameplayModOp::Override;
		FSetByCallerFloat Value;
		Value.DataTag = Key;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Value);
	};
	Add(UMobaAttributeSet::GetMaxHealthAttribute(), Data_Mech_Health);
	Add(UMobaAttributeSet::GetHealthAttribute(), Data_Mech_Health);
	Add(UMobaAttributeSet::GetAttackDamageAttribute(), Data_Mech_Attack);
	Add(UMobaAttributeSet::GetMoveSpeedAttribute(), Data_Mech_MoveSpeed);
}
AMobaMiladyMechCharacter::AMobaMiladyMechCharacter()
{
	UnitTypeTag = Unit_Summon_Mech;
	InheritedAttackRatio = 0;
	GetCapsuleComponent()->InitCapsuleSize(29.f, 72.f);
	GetCharacterMovement()->bUseRVOAvoidance = true;
	GetCharacterMovement()->AvoidanceConsiderationRadius = 120.f;
	GetCharacterMovement()->AvoidanceWeight = .38f;
	AIControllerClass = AMobaSummonAIController::StaticClass();
}
void AMobaMiladyMechCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
		return;
	auto* Hero = Cast<AMobaMilady>(SummonerActor.Get());
	if (!Hero || !Hero->GetAttributeSet())
		return;
	const float Power = Hero->GetAttributeSet()->GetAbilityPower();
	auto Spec = OwnedASC->MakeOutgoingSpec(UMobaMechStats::StaticClass(), 1, OwnedASC->MakeEffectContext());
	if (Spec.IsValid())
	{
		const int32 Level = UMobaGameplayAbility::HeroLevel(Hero->GetAbilitySystemComponent());
		Spec.Data->SetSetByCallerMagnitude(Data_Mech_Health, 500 + 107.1f * Level + 1.1f * Power);
		Spec.Data->SetSetByCallerMagnitude(Data_Mech_MoveSpeed, 450 + .1f * Power);
		Spec.Data->SetSetByCallerMagnitude(Data_Mech_Attack, 120 + 17.1f * Level + .25f * Power);
		OwnedASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
	for (TActorIterator<AMobaLaneSpawner> It(GetWorld()); It; ++It)
	{
		if (It->Team() != GetTeamTag())
			continue;
		TArray<TObjectPtr<AActor>> Route;
		const float Sign = GetTeamTag() == Team_Blue ? 1.f : -1.f;
		for (const auto& Goal : It->Route())
			if (IsValid(Goal) && (Goal->GetActorLocation().X - GetActorLocation().X) * Sign > 0)
				Route.Add(Goal);
		InitializeLane(GetTeamTag(), Route);
		break;
	}
}
void AMobaMiladyMechCharacter::HandleDeath(AActor* Killer)
{
	if (HasAuthority())
		bKilledByEnemy = true;
	Super::HandleDeath(Killer);
}
void AMobaMiladyMechCharacter::LifeSpanExpired()
{
	TriggerMechSelfDestruct();
	Super::LifeSpanExpired();
}
void AMobaMiladyMechCharacter::TriggerMechSelfDestruct()
{
	auto* Hero = Cast<AMobaMilady>(SummonerActor.Get());
	if (!HasAuthority() || bKilledByEnemy || bMatchEndingCleanup || bExploded || IsDead() || !IsValid(Hero) ||
	    !Hero->GetAttributeSet() || !Hero->GetController() ||
	    Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(State_Match_Ended))
		return;
	bExploded = true;
	const float Damage = 200 + .3f * Hero->GetAttributeSet()->GetAbilityPower();
	FGameplayCueParameters Params(OwnedASC->MakeEffectContext());
	Params.Location = GetActorLocation();
	Params.RawMagnitude = 240;
	Hero->GetAbilitySystemComponent()->ExecuteGameplayCue(GameplayCue_Milady_MechExplode, Params);
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, Objects,
	                                     FCollisionShape::MakeSphere(240));
	TSet<AActor*> Seen;
	for (const auto& Hit : Hits)
		if (auto* Enemy = Hit.GetActor(); Enemy && !Seen.Contains(Enemy))
		{
			Seen.Add(Enemy);
			Hero->DamageEnemy(Enemy, Damage);
		}
}
AMobaSummonAIController::AMobaSummonAIController()
{
	AggroRadius = 1000;
	LeashDistance = 2200;
	AttackInterval = .86f;
	ThinkInterval = .15f;
}
AActor* AMobaSummonAIController::SelectPriorityTarget() const
{
	auto* Mech = Cast<AMobaMiladyMechCharacter>(GetPawn());
	if (!Mech)
		return nullptr;
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->OverlapMultiByObjectType(Hits, Mech->GetActorLocation(), FQuat::Identity, Objects,
	                                     FCollisionShape::MakeSphere(AggroRadius));
	AActor* Best = nullptr;
	float Nearest = AggroRadius;
	for (auto& Hit : Hits)
	{
		auto* Other = Hit.GetActor();
		if (!IMobaCombatUnitInterface::CanAttack(Mech, Other) || !UMobaVisionSubsystem::CanSee(Mech, Other))
			continue;
		auto* I = Cast<IAbilitySystemInterface>(Other);
		auto* OtherASC = I ? I->GetAbilitySystemComponent() : nullptr;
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
