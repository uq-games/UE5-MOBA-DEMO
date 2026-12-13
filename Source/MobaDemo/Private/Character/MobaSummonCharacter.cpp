#include "Character/MobaSummonCharacter.h"
#include "Presentation/MobaStatusTimeline.h"
#include "AbilitySystem/MobaSummonManagerComponent.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"

AMobaSummonCharacter::AMobaSummonCharacter()
{
	UnitTypeTag = MobaTags::Unit_Summon;
	Vision->VisionRadius = 500.f;
	CorpseLifeSpan = .45f;
}
void AMobaSummonCharacter::InitializeSummon(AActor &Summoner, FGameplayTag Type)
{
	if (!HasAuthority())
		return;
	SummonerActor = &Summoner;
	UnitTypeTag = Type;
	InitializeLane(IMobaTeamAgentInterface::Execute_GetMobaTeamTag(&Summoner), {});
}
void AMobaSummonCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
		return;
	if (auto *Source = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(SummonerActor.Get()))
		if (InheritedAttackRatio > 0)
			OwnedAttributes->SetAttackDamage(
				Source->GetNumericAttribute(UMobaAttributeSet::GetAttackDamageAttribute()) * InheritedAttackRatio);
	if (AppearanceEffect)
		OwnedASC->ApplyGameplayEffectToSelf(AppearanceEffect.GetDefaultObject(), 1, OwnedASC->MakeEffectContext());
}
void AMobaSummonCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaSummonCharacter, SummonerActor);
}
AMobaSummonCharacter *UMobaSummonManagerComponent::SpawnTrackedSummon(TSubclassOf<AMobaSummonCharacter> Class,
																	  FTransform Transform, AActor *Summoner,
																	  FGameplayTag Type, int32 Limit, float LifeSeconds)
{
	auto *PS = Cast<AMobaPlayerState>(GetOwner());
	auto *Match = GetWorld()->GetGameState<AMobaGameState>();
	if (!PS || !PS->HasAuthority() || !IsValid(Summoner) || PS->GetPawn() != Summoner || !Class || !Match ||
		Match->MatchResult.Phase != EMobaMatchPhase::InProgress || !Type.MatchesTag(MobaTags::Unit_Summon) ||
		Limit < 1 || LifeSeconds <= 0 || Transform.ContainsNaN())
		return nullptr;
	Active.RemoveAll([](const auto &Weak) { return !Weak.IsValid(); });
	int32 Count = 0;
	for (auto &Weak : Active)
		if (!Weak->IsDead() && Weak->GetUnitTypeTag() == Type)
			++Count;
	while (Count >= Limit)
	{
		const int32 Index = Active.IndexOfByPredicate(
			[Type](auto &Weak) { return Weak.IsValid() && !Weak->IsDead() && Weak->GetUnitTypeTag() == Type; });
		if (Index == INDEX_NONE)
			break;
		auto *Old = Active[Index].Get();
		Active.RemoveAt(Index);
		Old->OnEvictedByCap();
		Old->Destroy();
		// Explosions can synchronously trigger more summon requests.
		Count = 0;
		for (const auto &Entry : Active)
			if (Entry.IsValid() && !Entry->IsDead() && Entry->GetUnitTypeTag() == Type)
				++Count;
	}
	auto *New = GetWorld()->SpawnActorDeferred<AMobaSummonCharacter>(
		Class, Transform, Summoner, PS->GetPawn(), ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!New)
		return nullptr;
	New->InitializeSummon(*Summoner, Type);
	New->FinishSpawning(Transform);
	New->SetLifeSpan(LifeSeconds);
	New->StatusTimeline->SetSummonLifetime(LifeSeconds);
	Active.Add(New);
	return New;
}
void UMobaSummonManagerComponent::Clear()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
		return;
	auto Previous = MoveTemp(Active);
	for (auto &Weak : Previous)
		if (Weak.IsValid())
		{
			Weak->OnMatchCleanup();
			Weak->Destroy();
		}
}
void UMobaSummonManagerComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Clear();
	Super::EndPlay(Reason);
}
