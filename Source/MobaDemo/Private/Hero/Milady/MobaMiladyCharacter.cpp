#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "TimerManager.h"
#include "Hero/Common/MobaBotPlan.h"
#include "Combat/MobaCollision.h"
#include "Hero/Milady/MobaMiladyMechCharacter.h"
#include "Hero/Milady/MobaMiladyDroneActor.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaSummonManagerComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimMontage.h"
#include "Components/PointLightComponent.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;
namespace MobaMiladyDrop
{
bool Project(UWorld* World, FVector Point, FVector& Safe)
{
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FNavLocation Ground;
	if (!Nav || !Nav->ProjectPointToNavigation(Point, Ground, FVector(110, 110, 300)))
		return false;
	Safe = Ground.Location;
	return true;
}
static bool SpawnPoint(UWorld* World, FVector Point, FVector& Safe, float Extent = 115.f)
{
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FNavLocation Ground;
	if (!Nav || !Nav->ProjectPointToNavigation(Point, Ground, FVector(Extent, Extent, 350)))
		return false;
	if (World->OverlapAnyTestByObjectType(Ground.Location + FVector(0, 0, 74), FQuat::Identity,
	                                      MobaCollision::LivingUnitObjects(), FCollisionShape::MakeCapsule(30, 71)))
		return false;
	const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Ground.Location, FVector(0, 0, 12));
	if (!Path || !Path->IsValid() || Path->IsPartial())
		return false;
	Safe = Ground.Location;
	return true;
}
} // namespace MobaMiladyDrop
AMobaMilady::AMobaMilady()
{
	Charges = CreateDefaultSubobject<UMobaAbilityCharges>(TEXT("Charges"));
}
void AMobaMilady::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer && OverloadMotion)
		if (auto* Anim = GetMesh()->GetAnimInstance())
		{
			PulseSource = Anim;
			Anim->OnMontageStarted.AddUniqueDynamic(this, &AMobaMilady::BeginArmPulse);
		}
	if (!HasAuthority())
		return;
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnCombatReward.AddUObject(this, &AMobaMilady::Reward);
	if (auto* GS = GetWorld()->GetGameState<AMobaGameState>())
		GS->OnMatchResultChanged.AddUObject(this, &AMobaMilady::MatchChanged);
}
void AMobaMilady::BeginArmPulse(UAnimMontage* Montage)
{
	if (Montage != OverloadMotion || GetNetMode() == NM_DedicatedServer || !UMobaStatusTimeline::Visible(this))
		return;
	if (!ArmLight)
	{
		ArmLight = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
		ArmLight->SetupAttachment(GetMesh(), TEXT("robo_arm_07"));
		ArmLight->SetCastShadows(false);
		ArmLight->SetLightColor(FLinearColor(.55f,.1f,1.f));
		ArmLight->SetAttenuationRadius(125.f);
		ArmLight->SetIntensity(0);
		ArmLight->RegisterComponent();
	}
	GetWorldTimerManager().SetTimer(ArmTimer,this,&AMobaMilady::UpdateArmPulse,.02f,true);
}
void AMobaMilady::UpdateArmPulse()
{
	const auto* Anim = GetMesh()->GetAnimInstance();
	const float Time = Anim && Anim->Montage_IsPlaying(OverloadMotion) ? Anim->Montage_GetPosition(OverloadMotion) : 1.f;
	if (Time >= .34f || IsDead() || !UMobaStatusTimeline::Visible(this))
	{
		GetWorldTimerManager().ClearTimer(ArmTimer);
		ArmLight->SetIntensity(0);
		return;
	}
	ArmLight->SetIntensity(850.f * FMath::Clamp(FMath::Min(Time/.26f, (.34f-Time)/.08f),0.f,1.f));
}
void AMobaMilady::MatchChanged()
{
	auto* GS = GetWorld()->GetGameState<AMobaGameState>();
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
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnCombatReward.RemoveAll(this);
	if (auto* GS = GetWorld()->GetGameState<AMobaGameState>())
		GS->OnMatchResultChanged.RemoveAll(this);
}
void AMobaMilady::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(ArmTimer);
	if (auto* Anim = PulseSource.Get())
		Anim->OnMontageStarted.RemoveDynamic(this, &AMobaMilady::BeginArmPulse);
	PulseSource.Reset();
	Cleanup();
	Super::EndPlay(Reason);
}
void AMobaMilady::HandleDeath(AActor* Killer)
{
	if (HasAuthority())
	{
		bPendingSplit = false;
		if (auto* World = GetWorld())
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
			GetWorldTimerManager().SetTimer(PendingSplitTimer,
			                                FTimerDelegate::CreateWeakLambda(this,
			                                                                 [WeakHero]() {
				                                                                 if (auto* Hero = WeakHero.Get();
																				     Hero && Hero->HasAuthority() &&
																				     Hero->MainDrone.IsValid() &&
																				     Hero->IsTargetableForCombat() &&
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
	SplitOnAuthority();
}

void AMobaMilady::SplitOnAuthority()
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	auto* ASC = Cast<UMobaAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!HasAuthority() || !PS || PS->GetPawn() != this || !ASC || !IsTargetableForCombat() || IsHardMovementBlocked())
		return;
	if (MainDrone.IsValid() && MainDrone->GetOwner() == this &&
	    ASC->HasMatchingGameplayTag(State_Ability_MiladyQActive))
	{
		bPendingSplit = false;
		MainDrone->Split();
	}
	else if (!MainDrone.IsValid() && ASC->ActiveInput(Ability_Skill_Q) != nullptr)
	{
		bPendingSplit = true;
	}
}
void AMobaMilady::DroneEnded(AMobaMiladyDroneActor* Drone)
{
	if (MainDrone.Get(true) != Drone)
		return;
	MainDrone.Reset();
	if (auto* ASC = GetAbilitySystemComponent())
		ASC->RemoveLooseGameplayTag(State_Ability_MiladyQActive, 1, EGameplayTagReplicationState::TagOnly);
}
bool AMobaMilady::DamageEnemy(AActor* Enemy, float Amount)
{
	if (!HasAuthority() || !DamageEffect || !FMath::IsFinite(Amount) || Amount <= 0 ||
	    !IMobaCombatUnitInterface::CanAttack(this, Enemy))
		return false;
	auto* From = GetAbilitySystemComponent();
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
	if (!From || !To || From->HasMatchingGameplayTag(State_Match_Ended))
		return false;
	auto Context = From->MakeEffectContext();
	Context.AddInstigator(From->GetOwnerActor(), this);
	Context.AddSourceObject(GetClass());
	auto Spec = From->MakeOutgoingSpec(DamageEffect, 1, Context);
	if (!Spec.IsValid())
		return false;
	Spec.Data->AddDynamicAssetTag(Data_Damage_Magic);
	Spec.Data->SetSetByCallerMagnitude(Data_Damage, Amount);
	return From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To).WasSuccessfullyApplied();
}
bool AMobaMilady::Mine(AActor* Attacker) const
{
	const auto* Bot = Cast<AMobaMiladyMechCharacter>(Attacker);
	return Attacker == this || (Bot && Bot->SummonerActor.Get() == this);
}
void AMobaMilady::Deploy(FVector Point, int32 Count, TSubclassOf<UGameplayEffect> Activation)
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	if (!HasAuthority() || !PS || !Mech)
		return;
	for (int32 I = 0; I < Count; I++)
	{
		FVector Safe;
		FVector Candidate = Point + FVector(0, 92.f * (I - (Count - 1) * .5f), 0);
		bool bPlaced = MobaMiladyDrop::SpawnPoint(GetWorld(), Candidate, Safe) ||
		               MobaMiladyDrop::SpawnPoint(GetWorld(), Point, Safe, 320.f);
		for (int32 Slot = 0; !bPlaced && Slot < 16; ++Slot)
		{
			const FVector Offset = FVector(125 + 130 * (Slot / 8), 0, 0).RotateAngleAxis(45.f * Slot, FVector::UpVector);
			bPlaced = MobaMiladyDrop::SpawnPoint(GetWorld(), Point + Offset, Safe, 180.f);
		}
		if (!bPlaced)
			continue;
		FTransform Spawn(GetActorRotation(), Safe + FVector(0, 0, 74));
		auto* Bot = PS->Summons->SpawnTrackedSummon(Mech, Spawn, this, Unit_Summon_Mech, 5, 8);
		if (Bot && Activation)
		{
			auto* ASC = Bot->GetAbilitySystemComponent();
			ASC->ApplyGameplayEffectToSelf(Activation.GetDefaultObject(), 1, ASC->MakeEffectContext());
		}
	}
}
void AMobaMilady::Reward(AActor& Victim, AActor* Killer, FGameplayTag Type)
{
	if (!HasAuthority())
		return;
	bool bBonus = Marked.Get() == &Victim;
	if (bBonus)
	{
		BurstAt(Victim.GetActorLocation());
		ClearMark();
	}
	const bool bEligible = Type.MatchesTag(Unit_Hero) || Type.MatchesTag(Unit_Minion) || Type.MatchesTag(Unit_Neutral);
	const bool bPassive = bEligible && Mine(Killer) && IMobaTeamAgentInterface::AreHostile(this, &Victim);
	if (bBonus || bPassive)
		Deploy(Victim.GetActorLocation(), (bBonus ? 3 : 0) + (bPassive ? 1 : 0));
}
void AMobaMilady::Mark(AActor* Enemy, int32 UltRank, TSubclassOf<UGameplayEffect> Frenzy)
{
	auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>();
	auto* Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
	if (!HasAuthority() || !GM || !Target || !MagneticField || !IMobaCombatUnitInterface::CanAttack(this, Enemy))
		return;
	ClearMark();
	auto* ASC = GetAbilitySystemComponent();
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
	if (auto* PS = GetPlayerState<AMobaPlayerState>())
	{
		const auto Snapshot = PS->Summons->Active;
		for (const auto& Weak : Snapshot)
			if (auto* Bot = Cast<AMobaMiladyMechCharacter>(Weak.Get());
			    Bot && !Bot->IsDead() && FVector::Dist2D(Bot->GetActorLocation(), GetActorLocation()) <= 1200)
			{
				if (Frenzy)
				{
					auto* BotASC = Bot->GetAbilitySystemComponent();
					BotASC->ApplyGameplayEffectToSelf(Frenzy.GetDefaultObject(), 1, BotASC->MakeEffectContext());
				}
				if (auto* AI = Cast<AMobaSummonAIController>(Bot->GetController()))
					AI->FocusNow();
			}
	}
}
void AMobaMilady::Track(AActor& Victim, AActor* Attacker, float Amount)
{
	if (Marked.Get() == &Victim && Amount > 0)
		AccumulatedTotalDamage += Amount;
}
void AMobaMilady::ClearMark()
{
	GetWorldTimerManager().ClearTimer(MarkTimer);
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.RemoveAll(this);
	if (MarkHandle.IsValid() && Marked.IsValid())
		if (auto* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Marked.Get()))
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
	auto* Enemy = Marked.Get();
	const float Amount = AccumulatedTotalDamage * BurstRatio;
	ClearMark();
	if (!IMobaCombatUnitInterface::CanAttack(this, Enemy))
		return;
	FVector Where = Enemy->GetActorLocation();
	BurstAt(Where);
	if (DamageEnemy(Enemy, Amount) && (!IsValid(Enemy) || CastChecked<IMobaCombatUnitInterface>(Enemy)->IsUnitDead()))
		Deploy(Where, 3);
}

void AMobaMilady::BurstAt(FVector Where)
{
	auto* ASC = GetAbilitySystemComponent();
	FGameplayCueParameters Params(ASC->MakeEffectContext());
	Params.Location = Where;
	Params.RawMagnitude = 415;
	ASC->ExecuteGameplayCue(GameplayCue_Milady_UltDetonate, Params);
}

void AMobaMilady::RankBotActions(FMobaBotPlan& Plan) const
{
	if (Plan.bHasSupport && (Plan.bVersusHero || Plan.bBuilding) && Plan.Distance <= Plan.Range(Ability_Skill_E))
		Plan.Prefer(Ability_Skill_E);
	const bool bDeploy = Plan.Distance <= Plan.Range(Ability_Skill_W) && Charges && Charges->State.Current > 0;
	if (bDeploy && !Plan.bHasSupport)
		Plan.Prefer(Ability_Skill_W);
	if (!Plan.bBuilding && Plan.Distance < Plan.Range(Ability_Skill_Q))
		Plan.Prefer(Ability_Skill_Q, FMobaBotPlan::EFollowUp::PressAgain, .45f);
	if (bDeploy && Plan.bHasSupport)
		Plan.Prefer(Ability_Skill_W);
}
