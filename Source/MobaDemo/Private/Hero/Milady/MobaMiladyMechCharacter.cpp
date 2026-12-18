#include "Hero/Milady/MobaMiladyMechCharacter.h"
#include "Combat/MobaCollision.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaLaneSpawner.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/OverlapResult.h"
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
	// The W effect is applied just after FinishSpawning. Refresh the blackboard at both
	// tag edges so the mech never waits for another 150 ms service tick after wake-up.
	ActivationChanged = OwnedASC->RegisterGameplayTagEvent(State_Summon_Activating, EGameplayTagEventType::NewOrRemoved)
	                        .AddUObject(this, &AMobaMiladyMechCharacter::OnActivationChanged);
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
void AMobaMiladyMechCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ActivationChanged.IsValid() && OwnedASC)
	{
		OwnedASC->UnregisterGameplayTagEvent(ActivationChanged, State_Summon_Activating,
		                                      EGameplayTagEventType::NewOrRemoved);
		ActivationChanged.Reset();
	}
	Super::EndPlay(Reason);
}

void AMobaMiladyMechCharacter::OnActivationChanged(FGameplayTag, int32)
{
	if (HasAuthority() && !IsDead())
		if (auto* AI = Cast<AMobaSummonAIController>(GetController()))
			AI->FocusNow();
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
	const auto Objects = MobaCollision::CombatUnitObjects();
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
}
AActor* AMobaSummonAIController::SelectPriorityTarget() const
{
	auto* Mech = Cast<AMobaMiladyMechCharacter>(GetPawn());
	if (!Mech)
		return nullptr;
	TArray<FOverlapResult> Hits;
	const auto Objects = MobaCollision::CombatUnitObjects();
	GetWorld()->OverlapMultiByObjectType(Hits, Mech->GetActorLocation(), FQuat::Identity, Objects,
	                                     FCollisionShape::MakeSphere(AggroRadius));
	AActor* Best = nullptr;
	float Nearest = AggroRadius;
	for (auto& Hit : Hits)
	{
		auto* Other = Hit.GetActor();
		if (!IMobaCombatUnitInterface::CanAcquire(Mech, Other))
			continue;
		auto* I = Cast<IAbilitySystemInterface>(Other);
		auto* OtherASC = I ? I->GetAbilitySystemComponent() : nullptr;
		if (OtherASC && OtherASC->HasMatchingGameplayTag(State_Mark_MiladyUlt))
			return Other;
		const auto Type = CastChecked<IMobaCombatUnitInterface>(Other)->GetUnitTypeTag();
		if (Type.MatchesTag(Unit_Structure))
			continue;
		if (Type.MatchesTag(Unit_Neutral))
		{
			// A fresh camp beside the lane must not pull a passing wave backwards.
			// Explicit marks took precedence above. Assist only if this camp is fighting our side.
			const auto* Camp = Cast<APawn>(Other);
			const auto* Aim = Camp ? Cast<IMobaCombatAimInterface>(Camp->GetController()) : nullptr;
			const auto* Prey = Aim ? Aim->GetCombatAimTarget() : nullptr;
			if (!IsValid(Prey) || Mech->IsHostileTo(Prey))
				continue;
		}
		const float Dist = IMobaCombatUnitInterface::EdgeDistance(*Mech, *Other);
		if (Dist < Nearest)
		{
			Best = Other;
			Nearest = Dist;
		}
	}
	return Best;
}
