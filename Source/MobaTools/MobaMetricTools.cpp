#include "MobaMetricTools.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "AI/MobaNeutralCamp.h"
#include "AI/MobaNeutralNodes.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "Character/MobaSummonCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/LightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/PackageMapClient.h"
#include "EngineUtils.h"
#include "Framework/MobaLaneSpawner.h"
#include "Framework/MobaGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "MobaTreeTools.h"
#include "FXSystemComponent.h"
#include "UObject/UObjectIterator.h"

bool UMobaMetricTools::DoesSupportWorldType(EWorldType::Type Type) const
{
	return Type == EWorldType::PIE;
}

void UMobaMetricTools::Commit(UGameplayAbility* Ability, bool bBot)
{
	if (Ability)
		(bBot ? BotAbility : OwnerAbility) = Ability->GetClass()->GetFName();
}

void UMobaMetricTools::Unhook()
{
	for (const auto& Weak : Listeners)
		if (auto* ASC = Weak.Get())
			ASC->AbilityCommittedCallbacks.RemoveAll(this);
	Listeners.Reset();
	FWorldDelegates::OnWorldTickStart.Remove(BeginHandle);
	FWorldDelegates::OnWorldTickEnd.Remove(EndHandle);
	BeginHandle.Reset();
	EndHandle.Reset();
}

void UMobaMetricTools::StopDamageProbe()
{
	if (auto* GM = DamageSource.Get())
		GM->OnUnitDamaged.RemoveAll(this);
	DamageSource.Reset();
	DamageSamples.Reset();
}

void UMobaMetricTools::ObserveDamage(AActor& Victim, AActor*, float Loss)
{
	if (auto* Events = DamageSamples.Find(&Victim); Events && Events->Num() < 256)
		Events->Add(Loss);
}

TArray<float> UMobaMetricTools::ReadDamage(AActor& Unit, bool bReset)
{
	auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>();
	if (!GM || Unit.GetWorld() != GetWorld())
		return {};
	if (DamageSource.Get() != GM)
	{
		StopDamageProbe();
		DamageSource = GM;
		GM->OnUnitDamaged.AddUObject(this, &UMobaMetricTools::ObserveDamage);
	}
	for (auto It = DamageSamples.CreateIterator(); It; ++It)
		if (!It.Key().IsValid())
			It.RemoveCurrent();
	auto& Values = DamageSamples.FindOrAdd(&Unit);
	if (bReset)
		Values.Reset();
	return Values;
}

void UMobaMetricTools::ActionStarted(UAnimMontage* Montage)
{
	if (IsValid(Montage))
		++Starts.FindOrAdd(Montage->GetName());
}

void UMobaMetricTools::StopActionProbe()
{
	if (auto* Anim = ObservedAnimation.Get())
		Anim->OnMontageStarted.RemoveDynamic(this, &UMobaMetricTools::ActionStarted);
	ObservedAnimation.Reset();
}

TMap<FString, int32> UMobaMetricTools::ActionStarts(ACharacter* Unit, bool bBegin)
{
	auto* World = IsValid(Unit) ? Unit->GetWorld() : nullptr;
	auto* Meter = World ? World->GetSubsystem<UMobaMetricTools>() : nullptr;
	auto* Anim = Meter && Unit->GetMesh() ? Unit->GetMesh()->GetAnimInstance() : nullptr;
	if (!Meter || !Anim)
		return {};
	Meter->StopActionProbe();
	if (bBegin)
	{
		Meter->Starts.Reset();
		Meter->ObservedAnimation = Anim;
		Anim->OnMontageStarted.AddUniqueDynamic(Meter, &UMobaMetricTools::ActionStarted);
	}
	return Meter->Starts;
}

void UMobaMetricTools::Deinitialize()
{
	StopActionProbe();
	StopDamageProbe();
	Unhook();
	Rows.Empty();
	Super::Deinitialize();
}

UMobaMetricTools* UMobaMetricTools::SampleWorld(UWorld* World)
{
	auto* Meter = IsValid(World) ? World->GetSubsystem<UMobaMetricTools>() : nullptr;
	if (!Meter || Meter->BeginHandle.IsValid())
		return nullptr;
	Meter->Rows.Reset(8192);
	Meter->BotAbility = Meter->OwnerAbility = NAME_None;
	if (World->GetNetMode() == NM_DedicatedServer)
		for (TActorIterator<AMobaHeroCharacter> It(World); It; ++It)
			if (auto* ASC = It->GetAbilitySystemComponent())
			{
				ASC->AbilityCommittedCallbacks.AddUObject(Meter, &UMobaMetricTools::Commit, !It->IsPlayerControlled());
				Meter->Listeners.Add(ASC);
			}
	Meter->Started = Meter->Previous = 0.;
	Meter->BeginHandle = FWorldDelegates::OnWorldTickStart.AddUObject(Meter, &UMobaMetricTools::BeginTick);
	Meter->EndHandle = FWorldDelegates::OnWorldTickEnd.AddUObject(Meter, &UMobaMetricTools::EndTick);
	return Meter;
}

void UMobaMetricTools::BeginTick(UWorld* World, ELevelTick Type, float)
{
	if (World == GetWorld() && Type == LEVELTICK_All)
		Started = FPlatformTime::Seconds();
}

void UMobaMetricTools::EndTick(UWorld* World, ELevelTick Type, float)
{
	const double End = FPlatformTime::Seconds();
	if (World != GetWorld() || Type != LEVELTICK_All || !Started)
		return;
	FRow& R = Rows.AddDefaulted_GetRef();
	R.Frame = GFrameCounter;
	R.OwnerAbility = OwnerAbility;
	R.BotAbility = BotAbility;
	BotAbility = OwnerAbility = NAME_None;
	R.Time = World->GetTimeSeconds();
	R.WorldMs = 1000. * (End - Started);
	R.IntervalMs = Previous ? 1000. * (Started - Previous) : 0.;
	Previous = Started;
	Started = 0.;
	const bool bServer = World->GetNetMode() == NM_DedicatedServer;
	// Census after the timer stops. Match worlds by engine frame, never by array offset.
	for (TActorIterator<AMobaCharacterBase> It(World); It; ++It)
	{
		auto* Unit = *It;
		if (Unit->IsDead())
			continue;
		if (Unit->IsA<AMobaHeroCharacter>())
		{
			++R.Heroes;
			if (bServer)
				R.HeroAI += UMobaTreeTools::RunningTree(Unit, TEXT("BT_MobaHeroBot"));
			else if (Unit->IsA<AMobaLiuErCharacter>())
				R.StaffLOD = Unit->GetMesh()->GetPredictedLODLevel();
		}
		else if (Unit->IsA<AMobaNeutralCreepCharacter>())
		{
			++R.Neutrals;
			if (bServer)
				R.NeutralAI += UMobaTreeTools::RunningTree(Unit, TEXT("BT_MobaNeutralCreep"));
		}
		else if (Unit->IsA<AMobaMinionCharacter>())
		{
			Unit->IsA<AMobaSummonCharacter>() ? ++R.Mechs : ++R.Soldiers;
			if (bServer)
				R.LaneAI += UMobaTreeTools::RunningTree(Unit, TEXT("BT_MobaLaneMinion"));
		}
		if (!bServer && World->GetTimeSeconds() - Unit->GetMesh()->GetLastRenderTimeOnScreen() < .20)
			++R.OnScreen;
	}
	R.SampleMs = 1000. * (FPlatformTime::Seconds() - End);
}

TArray<FString> UMobaMetricTools::FinishSample()
{
	Unhook();
	TArray<FString> Lines;
	Lines.Reserve(Rows.Num() + 1);
	Lines.Add(TEXT("frame,time,tickMs,intervalMs,probeMs,heroes,soldiers,mechs,neutrals,botBT,laneBT,campBT,onScreen,liuErLOD,ownerCommit,botCommit"));
	for (const auto& R : Rows)
		Lines.Add(FString::Printf(TEXT("%llu,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%s"),
		                          R.Frame, R.Time, R.WorldMs, R.IntervalMs, R.SampleMs, R.Heroes, R.Soldiers,
		                          R.Mechs, R.Neutrals, R.HeroAI, R.LaneAI, R.NeutralAI, R.OnScreen, R.StaffLOD,
		                          *R.OwnerAbility.ToString(), *R.BotAbility.ToString()));
	Rows.Empty();
	return Lines;
}

TMap<FString, double> UMobaMetricTools::Population() const
{
	auto* World = GetWorld();
	TMap<FString, double> Stats;
	for (const auto* Key : {TEXT("actors"), TEXT("audio"), TEXT("playing"), TEXT("components"), TEXT("widgets"),
	                       TEXT("particles"), TEXT("decals"), TEXT("cosmeticMesh"), TEXT("lights")})
		Stats.Add(Key, 0);
	Stats.Add(TEXT("frame"), GFrameCounter);
	Stats.Add(TEXT("time"), World->GetTimeSeconds());
	Stats.Add(TEXT("processObjects"), GUObjectArray.GetObjectArrayNumMinusAvailable());
	Stats.Add(TEXT("processMiB"), FPlatformMemory::GetStats().UsedPhysical / 1048576.);
	Stats.Add(TEXT("dedicated"), World->GetNetMode() == NM_DedicatedServer);
	// Include audio created at locations with no owning actor, excluding inactive garbage.
	for (TObjectIterator<UAudioComponent> It; It; ++It)
		if (It->GetWorld() == World && It->IsRegistered())
		{
			++Stats[TEXT("audio")];
			Stats[TEXT("playing")] += It->IsPlaying();
		}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		++Stats[TEXT("actors")];
		const UClass* Native = It->GetClass();
		while (Native && !Native->HasAnyClassFlags(CLASS_Native))
			Native = Native->GetSuperClass();
		const bool bGame = Native && Native->GetPackage()->GetFName() == TEXT("/Script/MobaDemo");
		for (const auto* C : It->GetComponents())
		{
			if (!IsValid(C))
				continue;
			++Stats[TEXT("components")];
			Stats[TEXT("widgets")] += C->IsA<UWidgetComponent>();
			if (!bGame)
				continue;
			Stats[TEXT("particles")] += C->IsA<UFXSystemComponent>();
			Stats[TEXT("decals")] += C->IsA<UDecalComponent>();
			Stats[TEXT("lights")] += C->IsA<ULightComponent>();
			const auto* Character = Cast<AMobaCharacterBase>(*It);
			if ((C->IsA<UStaticMeshComponent>() || C->IsA<USkeletalMeshComponent>() || C->IsA<UPoseableMeshComponent>()) &&
			    !(Character && Character->GetMesh() == C))
			{
				++Stats[TEXT("cosmeticMesh")];
				if (World->GetNetMode() == NM_DedicatedServer)
					++Stats.FindOrAdd(Native->GetName() + TEXT(".") + C->GetName());
			}
		}
	}
	return Stats;
}

TMap<FString, double> UMobaMetricTools::Channels(APlayerController* Observer, UWorld* Client,
                                                const TArray<AActor*>& Targets)
{
	auto* Conn = IsValid(Observer) ? Observer->GetNetConnection() : nullptr;
	auto* Remote = IsValid(Client) ? Client->GetNetDriver() : nullptr;
	if (!Conn || !Remote || !Remote->ServerConnection || Observer->GetNetMode() != NM_DedicatedServer ||
	    Client->GetNetMode() != NM_Client || Targets.Num() > 30)
		return {};
	const auto& ServerIDs = Observer->GetWorld()->GetNetDriver()->GetNetGuidCache();
	const auto& ClientIDs = Remote->GetNetGuidCache();
	if (!ServerIDs || !ClientIDs)
		return {};
	// Reconcile by NetGUID, not local Actor name, location or spawn order. Never assign a GUID here.
	TSet<FNetworkGUID> Copies;
	for (TActorIterator<AMobaCharacterBase> It(Client); It; ++It)
	{
		const auto ID = ClientIDs->GetNetGUID(*It);
		if (ID.IsValid())
			Copies.Add(ID);
	}
	uint32 Relevant = 0, Open = 0, Replica = 0, Known = 0, Closing = 0;
	for (int32 I = 0; I < Targets.Num(); ++I)
	{
		auto* Target = Targets[I];
		if (!IsValid(Target) || Target->GetWorld() != Observer->GetWorld())
			return {};
		const uint32 Bit = 1u << I;
		if (Target->IsNetRelevantFor(Observer, Observer->GetViewTarget(), Observer->GetFocalLocation()))
			Relevant |= Bit;
		if (const auto* Channel = Conn->FindActorChannelRef(Target))
		{
			if (Channel->Closing)
				Closing |= Bit;
			else
				Open |= Bit;
		}
		const auto ID = ServerIDs->GetNetGUID(Target);
		if (ID.IsValid())
		{
			Known |= Bit;
			if (Copies.Contains(ID))
				Replica |= Bit;
		}
	}
	return {{TEXT("frame"), double(GFrameCounter)}, {TEXT("relevant"), double(Relevant)}, {TEXT("open"), double(Open)},
	        {TEXT("replica"), double(Replica)}, {TEXT("known"), double(Known)}, {TEXT("closing"), double(Closing)},
	        {TEXT("bytes"), double(Conn->OutTotalBytes)}, {TEXT("packets"), double(Conn->OutTotalPackets)}};
}

bool UMobaMetricTools::HoldWaves(UWorld* Server, bool bPauseAI)
{
	if (!IsValid(Server) || Server->WorldType != EWorldType::PIE || Server->GetNetMode() != NM_DedicatedServer)
		return false;
	int32 Lanes = 0;
	for (TActorIterator<AMobaLaneSpawner> It(Server); It; ++It)
	{
		It->StopSpawning();
		++Lanes;
	}
	if (bPauseAI)
		for (TActorIterator<AMobaMinionCharacter> It(Server); It; ++It)
		{
			if (auto* AI = Cast<AAIController>(It->GetController()))
			{
				if (auto* Brain = AI->GetBrainComponent())
					Brain->StopLogic(TEXT("Isolate matched fog traffic"));
				AI->StopMovement();
			}
			It->GetCharacterMovement()->DisableMovement();
		}
	return Lanes == 2;
}

bool UMobaMetricTools::PositionCamp(AMobaNeutralCreepCharacter* Creep, FVector Point)
{
	if (!IsValid(Creep) || Creep->GetWorld()->WorldType != EWorldType::PIE || !Creep->HasAuthority())
		return false;
	auto* AI = Cast<AAIController>(Creep->GetController());
	if (!AI || !AI->GetBlackboardComponent() || !Creep->TeleportTo(Point, FRotator::ZeroRotator))
		return false;
	AI->StopMovement();
	Creep->SpawnHome = Creep->GetActorLocation();
	AI->GetBlackboardComponent()->SetValueAsVector(MobaBB::Home, Creep->SpawnHome);
	return true;
}
