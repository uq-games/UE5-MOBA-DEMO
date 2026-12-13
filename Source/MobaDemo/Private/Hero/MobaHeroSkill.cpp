#include "Hero/MobaHeroSkill.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaSummonManagerComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Character/MobaSummonCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

UMobaHeroSkill::UMobaHeroSkill()
{
	SetAssetTags(FGameplayTagContainer(Ability_Combat_Interruptible));
	ActivationOwnedTags.AddTag(State_Combat_Casting);
	ActivationBlockedTags.AddTag(State_Combat_Casting);
}
bool UMobaHeroSkill::GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo &Out) const
{
	Out = Preview;
	return Out.Shape != EMobaAbilityPreviewType::None;
}
FActiveGameplayEffectHandle UMobaHeroSkill::Status(AActor *Target, TSubclassOf<UGameplayEffect> Effect) const
{
	auto *From = GetAbilitySystemComponentFromActorInfo();
	auto *To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!From || !To || !Effect || !HasAuthority(&CurrentActivationInfo))
		return {};
	auto Spec = From->MakeOutgoingSpec(Effect, 1, From->MakeEffectContext());
	return Spec.IsValid() ? From->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), To) : FActiveGameplayEffectHandle();
}
void UMobaHeroSkill::Impact(FGameplayTag Cue, FVector Position, float Radius) const
{
	auto *ASC = GetAbilitySystemComponentFromActorInfo();
	FGameplayCueParameters Params(ASC->MakeEffectContext());
	Params.Location = Position;
	Params.RawMagnitude = Radius;
	ASC->ExecuteGameplayCue(Cue, Params);
}
void UMobaHeroSkill::Consume(UAbilitySystemComponent &ASC, FGameplayTag Tag)
{
	ASC.RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Tag));
}
AActor *UMobaHeroSkill::PickTarget(AActor *Source, float Reach) const
{
	AActor *Best = nullptr;
	float Distance = Reach;
	for (auto *Candidate : FindActorsInAimSphere(Reach * .45f, Reach * .65f + 80.f))
	{
		if ((RequestedTarget.IsValid() && Candidate != RequestedTarget.Get()) || !CanHit(Source, Candidate) ||
			!UMobaVisionSubsystem::CanSee(Source, Candidate))
			continue;
		FVector Delta = Candidate->GetActorLocation() - Source->GetActorLocation();
		float Range = IMobaCombatUnitInterface::EdgeDistance(*Source, *Candidate);
		if (Range <= Distance && FVector::DotProduct(Delta.GetSafeNormal2D(), GetAttackDirection()) > .15f)
		{
			Distance = Range;
			Best = Candidate;
		}
	}
	return Best;
}
void AMobaLiuErCharacter::GrantGuard(FActiveGameplayEffectHandle Effect)
{
	auto *ASC = GetAbilitySystemComponent();
	auto *Stats = GetAttributeSet();
	if (!HasAuthority() || !Stats || !ASC || !Effect.IsValid())
		return;
	ReleaseGuard();
	Guard = Effect;
	RemainingGuard = 140.f + .8f * Stats->GetAttackDamage();
	Stats->SetShield(Stats->GetShield() + RemainingGuard);
	bCounterUsed = false;
	Stats->OnShieldAbsorbedDamage.AddUniqueDynamic(this, &AMobaLiuErCharacter::Absorbed);
	if (auto *Event = ASC->OnGameplayEffectRemoved_InfoDelegate(Guard))
		Event->AddWeakLambda(this, [this](const FGameplayEffectRemovalInfo &) { ReleaseGuard(); });
}
void AMobaLiuErCharacter::ReleaseGuard()
{
	if (!Guard.IsValid())
		return;
	const auto OldGuard = Guard;
	Guard.Invalidate();
	if (auto *Stats = GetAttributeSet())
	{
		Stats->OnShieldAbsorbedDamage.RemoveDynamic(this, &AMobaLiuErCharacter::Absorbed);
		Stats->SetShield(FMath::Max(0.f, Stats->GetShield() - RemainingGuard));
	}
	RemainingGuard = 0;
	if (auto *ASC = GetAbilitySystemComponent(); ASC && ASC->GetActiveGameplayEffect(OldGuard))
	{
		if (auto *Event = ASC->OnGameplayEffectRemoved_InfoDelegate(OldGuard))
			Event->RemoveAll(this);
		ASC->RemoveActiveGameplayEffect(OldGuard);
	}
}
void AMobaLiuErCharacter::HandleDeath(AActor *KillerActor)
{
	ReleaseGuard();
	Super::HandleDeath(KillerActor);
}
void AMobaLiuErCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseGuard();
	Super::EndPlay(Reason);
}
void AMobaLiuErCharacter::Absorbed(AActor *Victim, AActor *Attacker, float Amount)
{
	if (Victim != this || RemainingGuard <= 0 || Amount <= 0)
		return;
	RemainingGuard = FMath::Max(0.f, RemainingGuard - Amount);
	auto *ASC = GetAbilitySystemComponent();
	if (!bCounterUsed && CounterEffect && ASC && ASC->HasMatchingGameplayTag(State_Buff_LiuErShieldReactive) &&
		IsValid(Cast<AMobaHeroCharacter>(Attacker)) && IMobaCombatUnitInterface::CanAttack(Attacker, this))
	{
		bCounterUsed = true;
		ASC->ApplyGameplayEffectToSelf(CounterEffect.GetDefaultObject(), 1, ASC->MakeEffectContext());
	}
}
float UMobaGA_LiuEr::GetCastRangeFor(const UAbilitySystemComponent &ASC) const
{
	return GetCastRange() +
		   ((StartupInputTag == Ability_Attack_Basic && ASC.HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack))
				? 150.f
				: 0.f);
}
UAnimMontage *UMobaGA_LiuEr::PrepareAttack(AActor *Source)
{
	auto *ASC = GetAbilitySystemComponentFromActorInfo();
	bEnhanced = ASC->HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack);
	if (StartupInputTag == Ability_Attack_Basic)
	{
		if (bEnhanced && HasAuthority(&CurrentActivationInfo))
			Consume(*ASC, State_Buff_LiuErEnhancedAttack);
		if (bEnhanced && HeavyMontage)
			return HeavyMontage;
	}
	else if (HasAuthority(&CurrentActivationInfo))
	{
		Consume(*ASC, State_Buff_LiuErEnhancedAttack);
		Status(Source, EnhancedEffect);
	}
	return AttackMontage;
}
void UMobaHeroSkill::SafeDash(AMobaHeroCharacter &Hero, float MaxTravel)
{
	const FTransform Origin = Hero.GetActorTransform();
	auto *Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav)
		return;
	auto *Capsule = Hero.GetCapsuleComponent();
	const float Half = Capsule->GetScaledCapsuleHalfHeight();
	const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Half - 2.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(LiuErDash), false, &Hero);
	FVector Safe = Origin.GetLocation();
	for (float Travel = 15; Travel <= FMath::Min(MaxTravel, GetCastRange()); Travel += 15)
	{
		FVector Foot = Origin.GetLocation() + GetAttackDirection() * Travel;
		Foot.Z = Safe.Z - Half;
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Foot, Projected, FVector(15, 15, 50)) ||
			FVector::Dist2D(Foot, Projected.Location) > 8. || FMath::Abs(Foot.Z - Projected.Location.Z) > 32.)
			break;
		FVector Next(Foot.X, Foot.Y, Projected.Location.Z + Half + 2.);
		FHitResult Hit;
		if (GetWorld()->SweepSingleByProfile(Hit, Safe, Next, FQuat::Identity, Capsule->GetCollisionProfileName(),
											 Shape, Query))
			break;
		Safe = Next;
	}
	Hero.GetCharacterMovement()->StopMovementImmediately();
	Hero.SetActorLocation(Safe, false, nullptr, ETeleportType::TeleportPhysics);
	Hero.ForceNetUpdate();
}
void UMobaGA_LiuEr::Dash(AMobaLiuErCharacter &Hero)
{
	const FTransform Origin = Hero.GetActorTransform();
	SafeDash(Hero, 480.f);
	if (auto *PS = Hero.GetPlayerState<AMobaPlayerState>())
		PS->Summons->SpawnTrackedSummon(CloneClass, Origin, &Hero, Unit_Summon_Clone, 1, 3.5f);
}
void UMobaGA_LiuEr::ResolveHit_Implementation(AActor *Source)
{
	auto *Hero = Cast<AMobaLiuErCharacter>(Source);
	if (!Hero)
		return;
	if (StartupInputTag == Ability_Skill_Q)
		Hero->GrantGuard(Status(Hero, GuardEffect));
	else if (StartupInputTag == Ability_Skill_W)
		Dash(*Hero);
	else if (StartupInputTag == Ability_Attack_Basic)
	{
		if (auto *Target = PickTarget(Hero, GetCastRange() + (bEnhanced ? 150.f : 0.f)))
		{
			auto *ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
			bool bMarked = ASC && ASC->HasMatchingGameplayTag(State_Mark_LiuEr);
			if (bMarked)
				Consume(*ASC, State_Mark_LiuEr);
			ApplyDamageToTarget(Target, CalculateSkillDamage() * (bEnhanced ? 1.65f : 1.f) + (bMarked ? 110.f : 0.f));
		}
	}
	else if (StartupInputTag == Ability_Skill_E)
	{
		Impact(GameplayCue_LiuEr_Slam, GetAttackCenter(*Hero, Preview.ForwardOffset), Preview.Radius);
		for (auto *Target : FindActorsInAimSphere(Preview.ForwardOffset, Preview.Radius))
		{
			if (!CanHit(Hero, Target))
				continue;
			bool bStructure =
				CastChecked<IMobaCombatUnitInterface>(Target)->GetUnitTypeTag().MatchesTag(Unit_Structure);
			if (!ApplyDamageToTarget(Target, CalculateSkillDamage() * (bStructure ? .65f : 1.f)) || bStructure ||
				!CanHit(Hero, Target))
				continue;
			Status(Target, StunEffect);
			Status(Target, MarkEffect);
			if (auto *Pawn = Cast<ACharacter>(Target))
				Pawn->LaunchCharacter(FVector(0, 0, 460), false, true);
		}
	}
}
