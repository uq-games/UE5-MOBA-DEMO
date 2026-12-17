#include "Economy/MobaRecovery.h"
#include "Components/SphereComponent.h"
#include "Combat/MobaCollision.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Character/MobaHeroCharacter.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "Components/BoxComponent.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UMobaRecoveryEffect::UMobaRecoveryEffect()
{
	auto Add = [this](FGameplayAttribute Attribute, FGameplayTag Tag) {
		auto &Mod = Modifiers.AddDefaulted_GetRef();
		Mod.Attribute = Attribute;
		Mod.ModifierOp = EGameplayModOp::Additive;
		FSetByCallerFloat Data;
		Data.DataTag = Tag;
		Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Data);
	};
	Add(UMobaAttributeSet::GetHealthAttribute(), MobaTags::Data_Heal);
	Add(UMobaAttributeSet::GetManaAttribute(), MobaTags::Data_Mana);
}

bool UMobaRecoveryEffect::Restore(UAbilitySystemComponent *ASC, TSubclassOf<UGameplayEffect> Effect, float Health,
								  float Mana)
{
	if (!ASC || !ASC->IsOwnerActorAuthoritative() || !Effect || ASC->HasMatchingGameplayTag(MobaTags::State_Dead))
		return false;
	auto Spec = ASC->MakeOutgoingSpec(Effect, 1, ASC->MakeEffectContext());
	if (!Spec.IsValid())
		return false;
	Spec.Data->SetSetByCallerMagnitude(MobaTags::Data_Heal, FMath::Max(0.f, Health));
	Spec.Data->SetSetByCallerMagnitude(MobaTags::Data_Mana, FMath::Max(0.f, Mana));
	return ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data).WasSuccessfullyApplied();
}

AMobaFountainRegenVolume::AMobaFountainRegenVolume()
{
	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	SetRootComponent(Bounds);
	Bounds->SetMaskFilterOnBodyInstance(MobaCollision::TriggerMask);
	Bounds->InitBoxExtent(FVector(480, 480, 250));
	Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bounds->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Bounds->SetCanEverAffectNavigation(false);
	HealEffectClass = UMobaRecoveryEffect::StaticClass();
}

bool AMobaFountainRegenVolume::ContainsAlly(const AMobaPlayerState &PS) const
{
	const auto *Hero = Cast<AMobaHeroCharacter>(PS.GetPawn());
	return Hero && !Hero->IsDead() && TeamTag.IsValid() && TeamTag == PS.GetTeamTag() &&
		   FBox(-Bounds->GetUnscaledBoxExtent(), Bounds->GetUnscaledBoxExtent())
			   .IsInsideOrOn(Bounds->GetComponentTransform().InverseTransformPosition(Hero->GetActorLocation()));
}

void AMobaFountainRegenVolume::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && GetNetMode() != NM_Client)
		GetWorldTimerManager().SetTimer(Timer, this, &AMobaFountainRegenVolume::Pulse, .5f, true);
}
void AMobaFountainRegenVolume::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(Timer);
	Super::EndPlay(Reason);
}
void AMobaFountainRegenVolume::Pulse()
{
	auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	if (!HasAuthority() || !GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	for (APlayerState *Player : GS->PlayerArray)
	{
		auto *PS = Cast<AMobaPlayerState>(Player);
		if (!PS || !ContainsAlly(*PS))
			continue;
		auto *A = PS->GetAttributeSet();
		if (A && (A->GetHealth() < A->GetMaxHealth() || A->GetMana() < A->GetMaxMana()))
			UMobaRecoveryEffect::Restore(PS->GetAbilitySystemComponent(), HealEffectClass,
										 A->GetMaxHealth() * RegenPerSecond * .5f,
										 A->GetMaxMana() * RegenPerSecond * .5f);
	}
}

AMobaHealPackActor::AMobaHealPackActor()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Pickup = CreateDefaultSubobject<USphereComponent>(TEXT("Pickup"));
	Pickup->SetupAttachment(RootComponent);
	Pickup->InitSphereRadius(150.f);
	Pickup->SetCanEverAffectNavigation(false);
	Pickup->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Pickup->SetCollisionResponseToAllChannels(ECR_Ignore);
	Pickup->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Pickup->SetMaskFilterOnBodyInstance(MobaCollision::TriggerMask);
	HealEffectClass = UMobaRecoveryEffect::StaticClass();
}
void AMobaHealPackActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaHealPackActor, bIsAvailable);
}
void AMobaHealPackActor::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
		ResetPack();
	else
		OnRep_Availability();
}
void AMobaHealPackActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(Timer);
	Super::EndPlay(Reason);
}
void AMobaHealPackActor::ResetPack()
{
	if (!HasAuthority())
		return;
	bIsAvailable = true;
	OnRep_Availability();
	ForceNetUpdate();
	GetWorldTimerManager().SetTimer(Timer, this, &AMobaHealPackActor::Scan, .1f, true);
}
void AMobaHealPackActor::Scan()
{
	auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	if (!HasAuthority() || !bIsAvailable || !GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	for (APlayerState *Player : GS->PlayerArray)
	{
		auto *Hero = Player ? Cast<AMobaHeroCharacter>(Player->GetPawn()) : nullptr;
		if (!Hero || Hero->IsDead() || FVector::Dist(Hero->GetActorLocation(), GetActorLocation()) > Pickup->GetScaledSphereRadius())
			continue;
		auto *A = Hero->GetAttributeSet();
		if (!A || (A->GetHealth() >= A->GetMaxHealth() && A->GetMana() >= A->GetMaxMana()))
			continue;
		auto *ASC = Hero->GetAbilitySystemComponent();
		if (!UMobaRecoveryEffect::Restore(ASC, HealEffectClass, Health, Mana))
			continue;
		bIsAvailable = false;
		OnRep_Availability();
		ForceNetUpdate();
		FGameplayCueParameters Cue;
		Cue.RawMagnitude = 130;
		Cue.Location = GetActorLocation();
		ASC->ExecuteGameplayCue(MobaTags::GameplayCue_Pickup_Heal, Cue);
		GetWorldTimerManager().SetTimer(Timer, this, &AMobaHealPackActor::ResetPack, FMath::Max(RespawnDelay, .2f),
										false);
		return;
	}
}
void AMobaHealPackActor::OnRep_Availability()
{
	if (GetNetMode() == NM_DedicatedServer)
		return;
	for (auto &Actor : Visuals)
		if (IsValid(Actor))
			Actor->SetActorHiddenInGame(!bIsAvailable);
	OnAvailabilityChanged(bIsAvailable);
}
