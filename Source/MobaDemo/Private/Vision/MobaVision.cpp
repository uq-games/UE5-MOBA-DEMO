#include "Vision/MobaVision.h"
#include "EngineUtils.h"
#include "Engine/TriggerBox.h"
#include "Combat/MobaCollision.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "Components/BoxComponent.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

namespace
{
uint8 VisionBit(FGameplayTag Team)
{
	return Team == MobaTags::Team_Blue ? 1 : Team == MobaTags::Team_Red ? 2 : 0;
}
} // namespace

AMobaBushVolume::AMobaBushVolume()
{
	Region = CreateDefaultSubobject<UBoxComponent>(TEXT("Region"));
	SetRootComponent(Region);
	Region->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Region->SetCollisionResponseToAllChannels(ECR_Ignore);
	Region->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Region->SetCollisionResponseToChannel(ECC_MobaCreep, ECR_Overlap);
	Region->SetMaskFilterOnBodyInstance(MobaCollision::TriggerMask);
	Region->SetCanEverAffectNavigation(false);
}
void AMobaBushVolume::BeginPlay()
{
	Region->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Region->SetCollisionResponseToAllChannels(ECR_Ignore);
	Region->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Region->SetCollisionResponseToChannel(ECC_MobaCreep, ECR_Overlap);
	Region->SetMaskFilterOnBodyInstance(MobaCollision::TriggerMask);
	Super::BeginPlay();
	GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Bushes.Add(this);
}
void AMobaBushVolume::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto *V = GetWorld()->GetSubsystem<UMobaVisionSubsystem>())
		V->Bushes.Remove(this);
	Super::EndPlay(Reason);
}
bool AMobaBushVolume::Contains(const FVector &Location) const
{
	FVector Extent = Region->GetUnscaledBoxExtent();
	return FBox(-Extent, Extent).IsInsideOrOn(Region->GetComponentTransform().InverseTransformPosition(Location));
}
void UMobaVisionComponent::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Units.Add(this);
	if (GetOwner()->HasAuthority())
		BindASC();
}
void UMobaVisionComponent::BindASC()
{
	auto *ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	if (ASC == BoundASC.Get())
		return;
	if (BoundASC.IsValid())
		BoundASC->AbilityCommittedCallbacks.RemoveAll(this);
	BoundASC = ASC;
	if (ASC)
		ASC->AbilityCommittedCallbacks.AddUObject(this, &UMobaVisionComponent::Committed);
}
void UMobaVisionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto *V = GetWorld()->GetSubsystem<UMobaVisionSubsystem>())
		V->Units.Remove(this);
	if (BoundASC.IsValid())
	{
		BoundASC->AbilityCommittedCallbacks.RemoveAll(this);
		if (CurrentBushId >= 0 && BoundASC->GetAvatarActor() == GetOwner())
			UpdateBush(-1);
	}
	Super::EndPlay(Reason);
}
FGameplayTag UMobaVisionComponent::Team() const
{
	return IMobaTeamAgentInterface::Execute_GetMobaTeamTag(GetOwner());
}
bool UMobaVisionComponent::ProvidesVision() const
{
	const auto *Unit = Cast<IMobaCombatUnitInterface>(GetOwner());
	const auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	return Unit && !Unit->IsUnitDead() && VisionRadius > 0 && VisionBit(Team()) && GS &&
		   GS->MatchResult.Phase == EMobaMatchPhase::InProgress;
}
void UMobaVisionComponent::UpdateBush(int32 Id)
{
	auto *ASC = BoundASC.Get();
	if (!ASC || !GetOwner()->HasAuthority() || CurrentBushId == Id)
		return;
	const bool bWasInBush = CurrentBushId >= 0;
	CurrentBushId = Id;
	if (bWasInBush == (Id >= 0))
		return;
	if (Id >= 0)
		ASC->AddLooseGameplayTag(MobaTags::State_InBush, 1, EGameplayTagReplicationState::TagOnly);
	else
		ASC->RemoveLooseGameplayTag(MobaTags::State_InBush, 1, EGameplayTagReplicationState::TagOnly);
}
void UMobaVisionComponent::Committed(UGameplayAbility *Ability)
{
	Reveal();
}
void UMobaVisionComponent::Reveal()
{
	if (!GetOwner()->HasAuthority() || !BoundASC.IsValid())
		return;
	auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	auto *V = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	if (!GS || !V || !GS->RevealEffect || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	UpdateBush(V->BushAt(GetOwner()->GetActorLocation()));
	if (CurrentBushId < 0)
		return;
	BoundASC->ApplyGameplayEffectToSelf(GS->RevealEffect.GetDefaultObject(), 1, BoundASC->MakeEffectContext());
	V->Update();
}

void UMobaVisionSubsystem::OnWorldBeginPlay(UWorld &World)
{
	Super::OnWorldBeginPlay(World);
	// Legacy map markers duplicate the real bush volumes and pickups. The built-in
	// Trigger profile otherwise blocks new object channels at the edges of the lane.
	for (TActorIterator<ATriggerBox> It(&World); It; ++It)
		if (It->ActorHasTag(TEXT("HealPack")) || It->ActorHasTag(TEXT("Bush")))
			It->SetActorEnableCollision(false);
	if (World.GetNetMode() != NM_Client)
		World.GetTimerManager().SetTimer(Timer, this, &UMobaVisionSubsystem::Update, .1f, true);
}
void UMobaVisionSubsystem::Deinitialize()
{
	GetWorld()->GetTimerManager().ClearTimer(Timer);
	Units.Reset();
	Bushes.Reset();
	Super::Deinitialize();
}
int32 UMobaVisionSubsystem::BushAt(const FVector &Location) const
{
	int32 Id = -1;
	for (const auto &B : Bushes)
		if (B.IsValid() && B->Contains(Location) && (Id < 0 || B->BushId < Id))
			Id = B->BushId;
	return Id;
}
bool UMobaVisionSubsystem::IsActorVisibleToTeam(const AActor *Actor, FGameplayTag Team) const
{
	if (!IsValid(Actor))
		return false;
	const auto *Vision = Actor->FindComponentByClass<UMobaVisionComponent>();
	return !Vision || (Vision->TeamVisibilityMask & VisionBit(Team)) || Vision->Team() == Team;
}
bool UMobaVisionSubsystem::CanSee(const AActor *Source, const AActor *Target)
{
	if (!IsValid(Source) || !IsValid(Target))
		return false;
	if (!Source->HasAuthority() || !Source->Implements<UMobaTeamAgentInterface>())
		return true;
	FGameplayTag Team = IMobaTeamAgentInterface::Execute_GetMobaTeamTag(Source);
	if (!VisionBit(Team))
		return true;
	const auto *Unit = Cast<IMobaCombatUnitInterface>(Target);
	if (Unit && Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure))
		return true;
	const auto *V = Source->GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	return V && V->IsActorVisibleToTeam(Target, Team);
}

void UMobaVisionSubsystem::Update()
{
	UWorld *World = GetWorld();
	if (bUpdating || World->GetNetMode() == NM_Client)
		return;
	TGuardValue<bool> Guard(bUpdating, true);
	struct FSource
	{
		FVector Point;
		float Radius;
		uint8 Bit;
		int32 Bush;
		bool bTrueSight;
	};
	TArray<FSource, TInlineAllocator<32>> Sources;
	TArray<TWeakObjectPtr<UMobaVisionComponent>> Snapshot = Units.Array();
	for (auto &Weak : Snapshot)
	{
		auto *Vision = Weak.Get();
		if (!Vision || !IsValid(Vision->GetOwner()))
			continue;
		Vision->BindASC();
		const FVector P = Vision->GetOwner()->GetActorLocation();
		auto *ASC = Vision->BoundASC.Get();
		if (!ASC)
			continue;
		if (Vision->GetOwner()->IsA<APawn>() || Vision->bDynamicMarker)
			Vision->UpdateBush(BushAt(P));
		if (Vision->ProvidesVision())
			Sources.Add({P, Vision->VisionRadius, VisionBit(Vision->Team()), Vision->CurrentBushId,
						 ASC->HasMatchingGameplayTag(MobaTags::State_Vision_TrueSight)});
	}
	for (auto &Weak : Snapshot)
	{
		auto *V = Weak.Get();
		if (!V || !IsValid(V->GetOwner()))
			continue;
		AActor *Actor = V->GetOwner();
		uint8 Mask = VisionBit(V->Team());
		const bool bVisibleInBush =
			V->CurrentBushId < 0 ||
			(V->BoundASC.IsValid() && V->BoundASC->HasMatchingGameplayTag(MobaTags::State_Revealed));
		for (const auto &S : Sources)
		{
			if ((Mask & S.Bit) || !(bVisibleInBush || S.Bush == V->CurrentBushId || S.bTrueSight))
				continue;
			if (FVector::DistSquared2D(Actor->GetActorLocation(), S.Point) <= FMath::Square(S.Radius))
				Mask |= S.Bit;
		}
		const uint8 Old = V->TeamVisibilityMask;
		V->TeamVisibilityMask = Mask;
		if (!Actor->IsA<APawn>() && !V->bDynamicMarker)
			continue;
		if (Mask & ~Old)
			Actor->ForceNetUpdate();
		// The legacy net driver otherwise keeps replicating an already open channel during RelevantTimeout.
		if (UNetDriver *Driver = World->GetNetDriver())
		{
			for (UNetConnection *Conn : Driver->ClientConnections)
			{
				auto *PC = Conn ? Conn->PlayerController.Get() : nullptr;
				const auto *PS = PC ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
				const uint8 Bit = PS ? VisionBit(PS->GetTeamTag()) : 0;
				if (!Bit || (Mask & Bit) || PC->GetPawn() == Actor)
					continue;
				if (auto *Channel = Conn->FindActorChannelRef(Actor); Channel && !Channel->Closing)
					Channel->Close(EChannelCloseReason::Relevancy);
			}
		}
	}
}
