#include "Hero/MobaMilady.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaSummonManagerComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimMontage.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "NavigationSystem.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;
namespace
{
bool ProjectDrop(UWorld *World, FVector Point, FVector &Safe)
{
	auto *Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FNavLocation Ground;
	if (!Nav || !Nav->ProjectPointToNavigation(Point, Ground, FVector(110, 110, 300)))
		return false;
	Safe = Ground.Location;
	return true;
}
} // namespace
AMobaMilady::AMobaMilady()
{
	Charges = CreateDefaultSubobject<UMobaAbilityCharges>(TEXT("Charges"));
}
void AMobaMilady::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
		return;
	if (auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnCombatReward.AddUObject(this, &AMobaMilady::Reward);
	if (auto *GS = GetWorld()->GetGameState<AMobaGameState>())
		GS->OnMatchResultChanged.AddUObject(this, &AMobaMilady::MatchChanged);
}
void AMobaMilady::MatchChanged()
{
	auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	if (GS && GS->MatchResult.Phase == EMobaMatchPhase::Ended)
		Cleanup();
}
void AMobaMilady::Cleanup()
{
	if (!HasAuthority())
		return;
	bPendingSplit = false;
	if (auto* World = GetWorld())
		World->GetTimerManager().ClearTimer(PendingSplitTimer);
	ClearMark();
	Charges->Stop();
	if (MainDrone.IsValid())
		MainDrone->Destroy();
	if (auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnCombatReward.RemoveAll(this);
	if (auto *GS = GetWorld()->GetGameState<AMobaGameState>())
		GS->OnMatchResultChanged.RemoveAll(this);
}
void AMobaMilady::EndPlay(const EEndPlayReason::Type Reason)
{
	Cleanup();
	Super::EndPlay(Reason);
}
void AMobaMilady::HandleDeath(AActor *Killer)
{
	if (HasAuthority())
	{
		bPendingSplit = false;
		if (auto *World = GetWorld())
			World->GetTimerManager().ClearTimer(PendingSplitTimer);
		if (MainDrone.IsValid())
			MainDrone->Destroy();
	}
	Super::HandleDeath(Killer);
}
void AMobaMilady::Fly(FVector Direction, float Power)
{
	if (!HasAuthority() || !DroneClass || MainDrone.IsValid())
		return;
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	MainDrone = GetWorld()->SpawnActor<AMobaMiladyDroneActor>(DroneClass, GetActorLocation() + FVector(0, 0, 130),
															  Direction.Rotation(), Params);
	if (MainDrone.IsValid())
	{
		MainDrone->Launch(1040, false, Power);
		GetAbilitySystemComponent()->AddLooseGameplayTag(State_Ability_MiladyQActive, 1,
														 EGameplayTagReplicationState::TagOnly);
		if (bPendingSplit)
		{
			bPendingSplit = false;
			TWeakObjectPtr<AMobaMilady> WeakHero(this);
			GetWorldTimerManager().SetTimer(
			    PendingSplitTimer,
			    FTimerDelegate::CreateWeakLambda(this, [WeakHero]() {
				    if (auto *Hero = WeakHero.Get();
				        Hero && Hero->HasAuthority() && Hero->MainDrone.IsValid() && Hero->IsTargetableForCombat() &&
				        !Hero->IsHardMovementBlocked())
				    {
					    Hero->MainDrone->Split();
				    }
			    }),
			    0.08f, false);
		}
	}
}
void AMobaMilady::Server_SplitDrone_Implementation()
{
	auto *PS = GetPlayerState<AMobaPlayerState>();
	auto *ASC = Cast<UMobaAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!HasAuthority() || !PS || PS->GetPawn() != this || !ASC || !IsTargetableForCombat() || IsHardMovementBlocked())
		return;
	if (MainDrone.IsValid() && MainDrone->GetOwner() == this && ASC->HasMatchingGameplayTag(State_Ability_MiladyQActive))
	{
		bPendingSplit = false;
		MainDrone->Split();
	}
	else if (!MainDrone.IsValid() && ASC->ActiveInput(Ability_Skill_Q) != nullptr)
	{
		bPendingSplit = true;
	}
}
void AMobaMilady::DroneEnded(AMobaMiladyDroneActor *Drone)
{
	if (MainDrone.Get(true) != Drone)
		return;
	MainDrone.Reset();
	if (auto *ASC = GetAbilitySystemComponent())
		ASC->RemoveLooseGameplayTag(State_Ability_MiladyQActive, 1, EGameplayTagReplicationState::TagOnly);
}
bool AMobaMilady::DamageEnemy(AActor *Enemy, float Amount)
{
	if (!HasAuthority() || !DamageEffect || !FMath::IsFinite(Amount) || Amount <= 0 ||
	    !IMobaCombatUnitInterface::CanAttack(this, Enemy))
		return false;
	auto *From = GetAbilitySystemComponent();
	auto *To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
	if (!From || !To || From->HasMatchingGameplayTag(State_Match_Ended))
		return false;
	auto Context = From->MakeEffectContext();
	Context.AddInstigator(From->GetOwnerActor(), this);
	auto Spec = From->MakeOutgoingSpec(DamageEffect, 1, Context);
	if (!Spec.IsValid())
		return false;
	Spec.Data->AddDynamicAssetTag(Data_Damage_Magic);
	Spec.Data->SetSetByCallerMagnitude(Data_Damage, Amount);
	return From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To).WasSuccessfullyApplied();
}
bool AMobaMilady::Mine(AActor *Attacker) const
{
	const auto *Bot = Cast<AMobaMiladyMechCharacter>(Attacker);
	return Attacker == this || (Bot && Bot->SummonerActor.Get() == this);
}
void AMobaMilady::Deploy(FVector Point, int32 Count, TSubclassOf<UGameplayEffect> Activation)
{
	auto *PS = GetPlayerState<AMobaPlayerState>();
	if (!HasAuthority() || !PS || !Mech)
		return;
	for (int32 I = 0; I < Count; I++)
	{
		FVector Safe;
		FVector Candidate = Point + FVector(0, 92.f * (I - (Count - 1) * .5f), 0);
		if (!ProjectDrop(GetWorld(), Candidate, Safe) && !ProjectDrop(GetWorld(), Point, Safe))
			continue;
		FTransform Spawn(GetActorRotation(), Safe + FVector(0, 0, 74));
		auto *Bot = PS->Summons->SpawnTrackedSummon(Mech, Spawn, this, Unit_Summon_Mech, 5, 8);
		if (Bot && Activation)
		{
			auto *ASC = Bot->GetAbilitySystemComponent();
			ASC->ApplyGameplayEffectToSelf(Activation.GetDefaultObject(), 1, ASC->MakeEffectContext());
		}
	}
}
void AMobaMilady::Reward(AActor &Victim, AActor *Killer, FGameplayTag Type)
{
	if (!HasAuthority())
		return;
	bool bBonus = Marked.Get() == &Victim;
	if (bBonus)
		ClearMark();
	const bool bEligible = Type.MatchesTag(Unit_Hero) || Type.MatchesTag(Unit_Minion) || Type.MatchesTag(Unit_Neutral);
	const bool bPassive = bEligible && Mine(Killer) && IMobaTeamAgentInterface::AreHostile(this, &Victim);
	if (bBonus || bPassive)
		Deploy(Victim.GetActorLocation(), (bBonus ? 3 : 0) + (bPassive ? 1 : 0));
}
void AMobaSignalDevice::OnServerHit(AActor &Target, float Damage)
{
	auto *Hero = Cast<AMobaMilady>(GetOwner());
	if (!HasAuthority() || !Hero || !Hero->GetAbilitySystemComponent() ||
	    Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(State_Match_Ended))
		return;
	Hero->Mark(&Target, FMath::RoundToInt(Damage), Frenzy);
	if (!UMobaGameplayAbility::CanApplyCrowdControl(&Target))
		return;
	auto *To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Target);
	for (const auto &Control : {StunEffect, Slow})
		if (Control)
			To->ApplyGameplayEffectToSelf(Control.GetDefaultObject(), 1,
			                              Hero->GetAbilitySystemComponent()->MakeEffectContext());
}
void AMobaMilady::Mark(AActor *Enemy, int32 UltRank, TSubclassOf<UGameplayEffect> Frenzy)
{
	auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>();
	auto *Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
	if (!HasAuthority() || !GM || !Target || !MagneticField || !IMobaCombatUnitInterface::CanAttack(this, Enemy))
		return;
	ClearMark();
	auto *ASC = GetAbilitySystemComponent();
	auto Spec = ASC->MakeOutgoingSpec(MagneticField, 1, ASC->MakeEffectContext());
	if (!Spec.IsValid())
		return;
	MarkHandle = ASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target);
	if (!MarkHandle.IsValid())
		return;
	Marked = Enemy;
	TickDamage = 80 + 40 * (UltRank - 1) + .04f * GetAttributeSet()->GetAbilityPower();
	BurstRatio = UltRank == 1 ? .25f : (UltRank == 2 ? .37f : .50f);
	TicksLeft = 6;
	AccumulatedTotalDamage = 0;
	GM->OnUnitDamaged.AddUObject(this, &AMobaMilady::Track);
	GetWorldTimerManager().SetTimer(MarkTimer, this, &AMobaMilady::FieldTick, .5f, true);
	if (auto *PS = GetPlayerState<AMobaPlayerState>())
	{
		const auto Snapshot = PS->Summons->Active;
		for (const auto &Weak : Snapshot)
			if (auto *Bot = Cast<AMobaMiladyMechCharacter>(Weak.Get());
			    Bot && !Bot->IsDead() && FVector::Dist2D(Bot->GetActorLocation(), GetActorLocation()) <= 1200)
			{
				if (Frenzy)
				{
					auto *BotASC = Bot->GetAbilitySystemComponent();
					BotASC->ApplyGameplayEffectToSelf(Frenzy.GetDefaultObject(), 1, BotASC->MakeEffectContext());
				}
				if (auto *AI = Cast<AMobaSummonAIController>(Bot->GetController()))
					AI->FocusNow();
			}
	}
}
void AMobaMilady::Track(AActor &Victim, AActor *Attacker, float Amount)
{
	if (Marked.Get() == &Victim && Amount > 0)
		AccumulatedTotalDamage += Amount;
}
void AMobaMilady::ClearMark()
{
	GetWorldTimerManager().ClearTimer(MarkTimer);
	if (auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.RemoveAll(this);
	if (MarkHandle.IsValid() && Marked.IsValid())
		if (auto *ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Marked.Get()))
			ASC->RemoveActiveGameplayEffect(MarkHandle);
	MarkHandle.Invalidate();
	Marked.Reset();
}
void AMobaMilady::FieldTick()
{
	if (!Marked.IsValid())
	{
		ClearMark();
		return;
	}
	DamageEnemy(Marked.Get(), TickDamage);
	if (Marked.IsValid() && --TicksLeft == 0)
		Detonate();
}
void AMobaMilady::Detonate()
{
	auto *Enemy = Marked.Get();
	const float Amount = AccumulatedTotalDamage * BurstRatio;
	ClearMark();
	if (!IMobaCombatUnitInterface::CanAttack(this, Enemy))
		return;
	FVector Where = Enemy->GetActorLocation();
	auto *ASC = GetAbilitySystemComponent();
	FGameplayCueParameters Params(ASC->MakeEffectContext());
	Params.Location = Where;
	Params.RawMagnitude = 240;
	ASC->ExecuteGameplayCue(GameplayCue_Milady_UltDetonate, Params);
	if (DamageEnemy(Enemy, Amount) && (!IsValid(Enemy) || CastChecked<IMobaCombatUnitInterface>(Enemy)->IsUnitDead()))
		Deploy(Where, 3);
}
bool UMobaGA_Milady::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *Info,
										const FGameplayTagContainer *SourceTags,
										const FGameplayTagContainer *TargetTags,
										FGameplayTagContainer *OptionalRelevantTags) const
{
	auto *Hero = Info ? Cast<AMobaMilady>(Info->AvatarActor.Get()) : nullptr;
	return Hero && (StartupInputTag != Ability_Skill_W || Hero->Charges->State.Current > 0) &&
		   Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, OptionalRelevantTags);
}
bool UMobaGA_Milady::UsesCursorData() const
{
	return StartupInputTag == Ability_Skill_W || StartupInputTag == Ability_Skill_E;
}
bool UMobaGA_Milady::ValidateCursor(AActor *Source)
{
	if (StartupInputTag == Ability_Skill_E)
	{
		auto *Enemy = RequestedTarget.Get();
		return CanHit(Source, Enemy) && UMobaVisionSubsystem::CanSee(Source, Enemy) &&
			   FVector::Dist2D(Source->GetActorLocation(), Enemy->GetActorLocation()) <= GetCastRange();
	}
	if (!Source->HasAuthority())
		return true;
	const FVector Origin = Source->GetActorLocation();
	const FVector Dir = (CursorLocation - Origin).GetSafeNormal2D();
	const float Length = FMath::Min<double>(FVector::Dist2D(CursorLocation, Origin), GetCastRange());
	for (float D = Length; D >= -25; D -= 25)
		if (ProjectDrop(GetWorld(), Origin + Dir * FMath::Max(0.f, D), CursorLocation) &&
			FVector::Dist2D(Origin, CursorLocation) <= GetCastRange() + 1)
			return true;
	return false;
}
UAnimMontage *UMobaGA_Milady::PrepareAttack(AActor *Source)
{
	if (Source->HasAuthority() && StartupInputTag == Ability_Skill_W)
		CastChecked<AMobaMilady>(Source)->Charges->Spend();
	return AttackMontage;
}
void UMobaGA_Milady::ResolveHit_Implementation(AActor *Source)
{
	auto *Hero = CastChecked<AMobaMilady>(Source);
	if (StartupInputTag == Ability_Skill_Q)
		Hero->Fly(GetAttackDirection(), CalculateSkillDamage() + 10 * (Rank() - 1));
	if (StartupInputTag == Ability_Skill_W)
	{
		Impact(GameplayCue_Milady_Drop, CursorLocation, Preview.Radius);
		TArray<FOverlapResult> Hits;
		FCollisionObjectQueryParams Objects(ECC_Pawn);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		GetWorld()->OverlapMultiByObjectType(Hits, CursorLocation + FVector(0, 0, 70), FQuat::Identity, Objects,
											 FCollisionShape::MakeSphere(Preview.Radius));
		TSet<AActor *> Seen;
		for (const auto &Hit : Hits)
			if (auto *Enemy = Hit.GetActor(); CanHit(Hero, Enemy) && !Seen.Contains(Enemy))
			{
				Seen.Add(Enemy);
				ApplyTaggedDamage(Enemy, CalculateSkillDamage() + 20 * (Rank() - 1), false, false, true);
			}
		Hero->Deploy(CursorLocation, 2, ActivationEffect);
	}
	if (StartupInputTag == Ability_Skill_E && ValidateCursor(Source))
	{
		auto *Enemy = RequestedTarget.Get();
		AMobaProjectileBase::Launch(*Hero, Signal, Hero->GetActorLocation(), GetAttackDirection(), Enemy,
		                            DamageEffectClass, Rank());
	}
}
