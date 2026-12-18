#include "Framework/MobaGameMode.h"
#include "Framework/MobaPlayerController.h"
#include "AI/MobaHeroAIController.h"
#include "Vision/MobaVision.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Structure/MobaTurretActor.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaLaneSpawner.h"
#include "Character/MobaHeroCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerStart.h"
#include "MobaGameplayTags.h"
#include "Hero/MobaHeroDefinition.h"
#include "Character/MobaSummonCharacter.h"
#include "AbilitySystem/MobaSummonManagerComponent.h"
#include "Kismet/GameplayStatics.h"
#include "AI/MobaNeutralCamp.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"

AMobaGameMode::AMobaGameMode()
{
	TeamPlayerStartTagAliases.Add(MobaTags::Team_Blue, TEXT("Team_Blue"));
	TeamPlayerStartTagAliases.Add(MobaTags::Team_Red, TEXT("Team_Red"));
}

APlayerStart* AMobaGameMode::FindTeamPlayerStart(const FGameplayTag& TeamTag) const
{
	if (!TeamTag.IsValid())
	{
		return nullptr;
	}

	const FName* Alias = TeamPlayerStartTagAliases.Find(TeamTag);
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (It->PlayerStartTag == TeamTag.GetTagName() || (Alias && !Alias->IsNone() && It->PlayerStartTag == *Alias))
		{
			return *It;
		}
	}
	return nullptr;
}

void AMobaGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId,
                             FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (Opponent.IsValid() && ErrorMessage.IsEmpty())
		ErrorMessage = TEXT("Solo match already in progress");
}

void AMobaGameMode::PostLogin(APlayerController* NewPlayer)
{
	if (!IsValid(NewPlayer))
	{
		return;
	}

	AMobaPlayerState* PS = NewPlayer->GetPlayerState<AMobaPlayerState>();
	if (IsValid(PS))
	{
		int32 BlueCount = 0;
		int32 RedCount = 0;

		if (IsValid(GameState))
		{
			for (APlayerState* ExistingPS : GameState->PlayerArray)
			{
				if (ExistingPS == PS)
				{
					continue;
				}

				const AMobaPlayerState* MobaPS = Cast<AMobaPlayerState>(ExistingPS);
				if (!IsValid(MobaPS))
				{
					continue;
				}

				if (MobaPS->GetTeamTag() == MobaTags::Team_Blue)
				{
					++BlueCount;
				}
				else if (MobaPS->GetTeamTag() == MobaTags::Team_Red)
				{
					++RedCount;
				}
			}
		}

		const FGameplayTag TeamTag = BlueCount <= RedCount ? MobaTags::Team_Blue : MobaTags::Team_Red;
		PS->SetTeamTag(TeamTag);

		// InitNewPlayer caches a start before the team is assigned; RestartPlayer prefers that cache.
		if (APlayerStart* TeamStart = FindTeamPlayerStart(TeamTag))
		{
			NewPlayer->StartSpot = TeamStart;
		}
	}

	Super::PostLogin(NewPlayer);
	// Dedicated servers may have started before the first human connects.
	if (HasActorBegunPlay())
		GetWorldTimerManager().SetTimerForNextTick(this, &AMobaGameMode::AutoSolo);
}

AActor* AMobaGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (!IsValid(Player))
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	const AMobaPlayerState* PS = Player->GetPlayerState<AMobaPlayerState>();
	if (!IsValid(PS))
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	if (APlayerStart* Start = FindTeamPlayerStart(PS->GetTeamTag()))
	{
		return Start;
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

void AMobaGameMode::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimerForNextTick(this, &AMobaGameMode::AutoSolo);
	if (auto* GS = GetGameState<AMobaGameState>())
	{
		GS->HeroSelectEndTime = GS->GetServerWorldTimeSeconds() + FMath::Max(1.f, SelectionSeconds);
		GetWorldTimerManager().SetTimer(SelectionTimer, this, &AMobaGameMode::SelectionTimeout,
		                                FMath::Max(1.f, SelectionSeconds), false);
		TryStartBattle();
	}
}

void AMobaGameMode::AutoSolo()
{
	const bool Requested = UGameplayStatics::ParseOption(OptionsString, TEXT("Bot")) == "1" ||
	                       FParse::Param(FCommandLine::Get(), TEXT("SoloBot"));
	if (!Requested || UGameplayStatics::ParseOption(OptionsString, TEXT("Draft")) == "1")
		return;
	if (auto* PC = GetWorld()->GetFirstPlayerController())
		StartSolo(PC, FName(*UGameplayStatics::ParseOption(OptionsString, TEXT("EnemyHero"))));
}
void AMobaGameMode::StartSolo(APlayerController* Player, FName Enemy)
{
	auto* GS = GetGameState<AMobaGameState>();
	auto* PS = Player ? Player->GetPlayerState<AMobaPlayerState>() : nullptr;
	if (!HasAuthority() || !PS || !GS || GS->MatchResult.Phase != EMobaMatchPhase::HeroSelect || Opponent.IsValid() ||
	    GetWorld()->GetNumPlayerControllers() != 1 || PS->IsOnlyASpectator() || !PS->GetTeamTag().IsValid() ||
	    (!Enemy.IsNone() && !GS->Hero(Enemy)))
		return;
	FName Pick = PS->SelectedHeroId;
	if (Pick.IsNone())
		Pick = FName(*UGameplayStatics::ParseOption(OptionsString, TEXT("BlueHero")));
	if (!GS->Hero(Pick))
		Pick = "LiuEr";
	if (Enemy.IsNone())
		Enemy = FName(*UGameplayStatics::ParseOption(OptionsString, TEXT("EnemyHero")));
	if (Enemy.IsNone())
		Enemy = Pick == "LiuEr" ? "Hainuo" : "LiuEr";
	if (!GS->Hero(Pick) || !GS->Hero(Enemy))
		return;
	auto* AI = GetWorld()->SpawnActor<AMobaHeroAIController>();
	auto* Bot = AI ? AI->GetPlayerState<AMobaPlayerState>() : nullptr;
	if (!Bot)
	{
		if (AI)
			AI->Destroy();
		UE_LOG(LogTemp, Error, TEXT("Solo missing MobaPlayerState"));
		return;
	}
	Opponent = AI;
	Bot->SetIsABot(true);
	Bot->SetTeamTag(PS->GetTeamTag() == MobaTags::Team_Blue ? MobaTags::Team_Red : MobaTags::Team_Blue);
	Bot->Choose(Enemy, true);
	PS->Choose(Pick, true);
	TryStartBattle();
}

void AMobaGameMode::HandleStartingNewPlayer_Implementation(APlayerController* PC)
{
	auto* GS = GetGameState<AMobaGameState>();
	if (!GS || !PC)
		return;
	if (GS->MatchResult.Phase == EMobaMatchPhase::HeroSelect)
	{
		TryStartBattle();
		return;
	}
	if (GS->MatchResult.Phase == EMobaMatchPhase::InProgress)
	{
		auto* PS = PC->GetPlayerState<AMobaPlayerState>();
		if (PS && !PS->bHeroLockedIn)
			for (const auto& Def : GS->HeroCatalog)
				if (Def && GS->Hero(Def->HeroId))
				{
					PS->Choose(Def->HeroId, true);
					break;
				}
		Super::HandleStartingNewPlayer_Implementation(PC);
	}
}

bool AMobaGameMode::PlayerCanRestart_Implementation(APlayerController* PC)
{
	auto* GS = GetGameState<AMobaGameState>();
	return GS && GS->MatchResult.Phase == EMobaMatchPhase::InProgress && Super::PlayerCanRestart_Implementation(PC);
}

UClass* AMobaGameMode::GetDefaultPawnClassForController_Implementation(AController* Controller)
{
	const auto* PS = Controller ? Controller->GetPlayerState<AMobaPlayerState>() : nullptr;
	const auto* GS = GetGameState<AMobaGameState>();
	if (GS && PS)
		if (const auto* Def = GS->Hero(PS->SelectedHeroId))
			return Def->HeroPawnClass.Get();
	return Super::GetDefaultPawnClassForController_Implementation(Controller);
}

void AMobaGameMode::SelectionTimeout()
{
	if (UGameplayStatics::ParseOption(OptionsString, TEXT("Draft")) == "1" &&
		GetWorld()->GetNumPlayerControllers() == 1)
	{
		StartSolo(GetWorld()->GetFirstPlayerController(), NAME_None);
		return;
	}
	bSelectionExpired = true;
	TryStartBattle();
}

void AMobaGameMode::TryStartBattle()
{
	auto* GS = GetGameState<AMobaGameState>();
	if (!HasAuthority() || !GS || GS->HeroSelectEndTime <= 0 || GS->MatchResult.Phase != EMobaMatchPhase::HeroSelect)
		return;
	const bool bSkip = (bAutoStartInPIE && GetWorld()->WorldType == EWorldType::PIE) ||
	                   UGameplayStatics::ParseOption(OptionsString, TEXT("SkipHeroSelect")) == TEXT("1");
	TArray<APlayerController*> Players;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* PC = It->Get();
		auto* PS = PC ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
		if (!PS || !PS->GetTeamTag().IsValid() || PS->IsOnlyASpectator())
			continue;
		if (!PS->bHeroLockedIn && (bSkip || bSelectionExpired))
		{
			FName Id = PS->SelectedHeroId;
			if (bSkip)
				Id = FName(*UGameplayStatics::ParseOption(
				    OptionsString, PS->GetTeamTag() == MobaTags::Team_Blue ? TEXT("BlueHero") : TEXT("RedHero")));
			if (!GS->Hero(Id))
				for (const auto& Def : GS->HeroCatalog)
					if (Def && GS->Hero(Def->HeroId))
					{
						Id = Def->HeroId;
						break;
					}
			if (GS->Hero(Id))
				PS->Choose(Id, true);
		}
		if (!PS->bHeroLockedIn || !GS->Hero(PS->SelectedHeroId))
			return;
		Players.Add(PC);
	}
	if (Players.IsEmpty() || (Players.Num() < 2 && !bSelectionExpired && !Opponent.IsValid()))
		return;
	GetWorldTimerManager().ClearTimer(SelectionTimer);
	GS->StartBattle();
	for (auto* PC : Players)
		if (!PC->GetPawn())
			RestartPlayer(PC);
	if (auto* AI = Opponent.Get())
	{
		RestartPlayer(AI);
		UE_LOG(LogTemp, Display, TEXT("Solo battle %s"), *GetNameSafe(AI->GetPawn()));
	}
	for (TActorIterator<AMobaLaneSpawner> It(GetWorld()); It; ++It)
		It->StartSpawning();
	for (TActorIterator<AMobaNeutralCampSpawner> It(GetWorld()); It; ++It)
		It->Schedule(It->InitialSpawnDelay);
	GetWorldTimerManager().SetTimer(IncomeTimer, this, &AMobaGameMode::PayIncome, 1.f, true);
}

void AMobaGameMode::RequestRematch()
{
	const auto* GS = GetGameState<AMobaGameState>();
	if (HasAuthority() && GS && GS->MatchResult.Phase == EMobaMatchPhase::Ended &&
	    !GetWorldTimerManager().IsTimerActive(RematchTimer))
		GetWorldTimerManager().SetTimer(RematchTimer, this, &AMobaGameMode::RestartArena, FMath::Max(.1f, RematchDelay),
		                                false);
}

void AMobaGameMode::RestartArena()
{
	// Non-seamless travel gives both players fresh PlayerStates, ASCs and world timers.
	const FString Map = UGameplayStatics::GetCurrentLevelName(this, true);
	const FString Package = FPackageName::GetLongPackagePath(GetWorld()->GetOutermost()->GetName()) / Map;
	// PIE shares the client process. Relative travel retains GameInstance's Listen option and PIE port.
	if (!GetWorld()->ServerTravel(
	        Package + (Opponent.IsValid() ? TEXT("?Bot=0?Draft=1?SkipHeroSelect=0") : TEXT("?listen?SkipHeroSelect=0")),
	        false))
		UE_LOG(LogTemp, Error, TEXT("Rematch travel rejected for %s"), *Package);
}

void AMobaGameMode::PayIncome()
{
	const auto* GS = GetGameState<AMobaGameState>();
	if (!HasAuthority() || !GS || !GS->Economy || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	for (APlayerState* Player : GS->PlayerArray)
	{
		if (auto* PS = Cast<AMobaPlayerState>(Player))
			PS->Inventory->Award(GS->Economy->PassiveGold, 0);
	}
}

static AMobaPlayerState* ResolveRewardOwner(AActor* Source)
{
	// Follow summoner ownership without awarding autonomous lane or structure kills.
	for (int32 Depth = 0; Depth < 4 && IsValid(Source); ++Depth, Source = Source->GetOwner())
	{
		if (auto* PS = Cast<AMobaPlayerState>(Source))
			return PS;
		if (auto* Hero = Cast<AMobaHeroCharacter>(Source))
			return Hero->GetPlayerState<AMobaPlayerState>();
		// Possession changes a pawn's Owner to the AI controller. The summon keeps the actual hero separately.
		if (auto* Summon = Cast<AMobaSummonCharacter>(Source))
		{
			auto* Summoner = Cast<AMobaHeroCharacter>(Summon->SummonerActor.Get());
			return Summoner ? Summoner->GetPlayerState<AMobaPlayerState>() : nullptr;
		}
		if (const auto* Unit = Cast<IMobaCombatUnitInterface>(Source))
		{
			const auto Type = Unit->GetUnitTypeTag();
			if (Type.MatchesTag(MobaTags::Unit_Minion) || Type.MatchesTag(MobaTags::Unit_Structure) ||
			    Type.MatchesTag(MobaTags::Unit_Neutral))
				return nullptr;
		}
	}
	return nullptr;
}

void AMobaGameMode::NotifyUnitDamaged(AActor& Victim, AActor* Attacker, float Damage)
{
	if (!HasAuthority())
		return;
	if (IsValid(Attacker) && IMobaTeamAgentInterface::AreHostile(Attacker, &Victim))
	{
		if (auto* V = Attacker->FindComponentByClass<UMobaVisionComponent>())
			V->Reveal();
		if (Damage > 0.f && Victim.IsA<AMobaHeroCharacter>())
		{
			auto* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Victim);
			if (ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Ability_Recovery) &&
			    (Attacker->IsA<AMobaDefensiveStructure>() || ResolveRewardOwner(Attacker)))
			{
				FGameplayTagContainer Recovery(MobaTags::Ability_Utility_Recovery);
				ASC->CancelAbilities(&Recovery);
			}
		}
	}
	OnUnitDamaged.Broadcast(Victim, Attacker, Damage);
}

void AMobaGameMode::HandleCombatReward(AActor& Victim, AActor* Killer, FGameplayTag UnitType)
{
	const auto* GS = GetGameState<AMobaGameState>();
	if (!HasAuthority() || !GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	auto* PS = ResolveRewardOwner(Killer);
	if (PS && UnitType.MatchesTag(MobaTags::Unit_Minion))
		++PS->LastHits;
	OnCombatReward.Broadcast(Victim, Killer, UnitType);
	FGameplayTag Event;
	if (UnitType.MatchesTag(MobaTags::Unit_Structure_Tower))
		Event = MobaTags::Announcement_Tower;
	if (UnitType.MatchesTag(MobaTags::Unit_Neutral_Elite))
		Event = MobaTags::Announcement_Elite;
	if (UnitType.MatchesTag(MobaTags::Unit_Hero))
	{
		Event = bFirstBlood ? MobaTags::Announcement_Kill : MobaTags::Announcement_FirstBlood;
		bFirstBlood = true;
	}
	if (Event.IsValid())
	{
		FGameplayTag Team = PS ? PS->GetTeamTag() : FGameplayTag();
		if (!Team.IsValid() && IsValid(Killer) && Killer->Implements<UMobaTeamAgentInterface>())
			Team = IMobaTeamAgentInterface::Execute_GetMobaTeamTag(Killer);
		for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			if (auto* PC = Cast<AMobaPlayerController>(It->Get()))
				PC->Client_Announce(Event, Team);
	}
	if (!PS || !PS->Inventory || !GS->Economy || !Victim.Implements<UMobaTeamAgentInterface>() ||
	    PS->GetTeamTag() == IMobaTeamAgentInterface::Execute_GetMobaTeamTag(&Victim))
		return;
	if (const auto* Reward = GS->Economy->Rewards.Find(UnitType))
	{
		const int32 Before = PS->Inventory->Wallet.Level;
		PS->Inventory->Award(Reward->Gold, Reward->Experience);
		if (auto* PC = Cast<AMobaPlayerController>(PS->GetOwner()))
			PC->Client_Reward(Victim.GetActorLocation(), Reward->Gold, PS->Inventory->Wallet.Level > Before);
	}
	if (auto* Creep = Cast<AMobaNeutralCreepCharacter>(&Victim))
	{
		if (auto* ASC = PS->GetAbilitySystemComponent())
		{
			for (const auto Effect : {Creep->KillBuffEffectClass, Creep->ManaRegenEffectClass})
				if (const auto* GE = Effect.GetDefaultObject())
					ASC->ApplyGameplayEffectToSelf(GE, 1, ASC->MakeEffectContext());
		}
	}
}

void AMobaGameMode::HandleUnitDied(AActor& Victim, AActor* KillerActor)
{
	const AMobaGameState* Match = GetGameState<AMobaGameState>();
	const auto* Unit = Cast<IMobaCombatUnitInterface>(&Victim);
	if (!HasAuthority() || !Match || Match->MatchResult.Phase == EMobaMatchPhase::Ended || !Unit || !Unit->IsUnitDead())
	{
		return;
	}
	const FGameplayTag Type = Unit->GetUnitTypeTag();
	AMobaPlayerState* KillerState = ResolveRewardOwner(KillerActor);
	HandleCombatReward(Victim, KillerActor, Type);
	if (Type.MatchesTag(MobaTags::Unit_Structure_Tower))
	{
		if (auto* Tower = Cast<AMobaDefensiveStructure>(&Victim))
			Tower->StopAttacking();
		for (TActorIterator<AMobaStructureBase> It(GetWorld()); It; ++It)
			It->RefreshProtectionState();
		return;
	}
	if (Type.MatchesTag(MobaTags::Unit_Structure_Nexus))
	{
		const FGameplayTag Team = IMobaTeamAgentInterface::Execute_GetMobaTeamTag(&Victim);
		EndMatch(Team == MobaTags::Team_Blue ? MobaTags::Team_Red : MobaTags::Team_Blue);
		return;
	}
	if (!Type.MatchesTag(MobaTags::Unit_Hero))
	{
		return;
	}
	AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(&Victim);
	AMobaPlayerState* VictimState = Hero ? Hero->GetPlayerState<AMobaPlayerState>() : nullptr;
	if (!HasAuthority() || !IsValid(VictimState) || VictimState->GetPawn() != Hero || !Hero->IsDead())
	{
		return;
	}

	VictimState->AddDeath();
	if (IsValid(KillerState) && KillerState != VictimState && VictimState->GetTeamTag().IsValid() &&
	    KillerState->GetTeamTag().IsValid() && KillerState->GetTeamTag() != VictimState->GetTeamTag())
	{
		KillerState->AddKill();
	}
	ScheduleHeroRespawn(*VictimState, *Hero, RespawnDelay);
}

void AMobaGameMode::EndMatch(const FGameplayTag& Winner)
{
	AMobaGameState* Match = GetGameState<AMobaGameState>();
	if (!HasAuthority() || !Match || !Winner.IsValid() || Match->MatchResult.Phase == EMobaMatchPhase::Ended)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(IncomeTimer);
	Match->EndMatch(Winner);
	for (APlayerState* Player : Match->PlayerArray)
		if (auto* PS = Cast<AMobaPlayerState>(Player))
			PS->Summons->Clear();
	for (TActorIterator<AMobaLaneSpawner> It(GetWorld()); It; ++It)
		It->StopSpawning();
	for (TActorIterator<AMobaDefensiveStructure> It(GetWorld()); It; ++It)
		It->StopAttacking();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!Cast<IMobaCombatUnitInterface>(*It))
			continue;
		if (auto* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(*It))
		{
			ASC->AddLooseGameplayTag(MobaTags::State_Match_Ended, 1, EGameplayTagReplicationState::TagOnly);
			ASC->CancelAllAbilities();
		}
		if (auto* Character = Cast<ACharacter>(*It))
			Character->GetCharacterMovement()->StopMovementImmediately();
	}
	for (auto& Timer : RespawnTimers)
	{
		GetWorldTimerManager().ClearTimer(Timer.Value);
		if (auto* Player = Timer.Key.Get())
			Player->SetRespawnEndTime(0);
	}
	RespawnTimers.Reset();
}

void AMobaGameMode::ScheduleHeroRespawn(AMobaPlayerState& Player, AMobaHeroCharacter& Hero, float Delay)
{
	if (!GameState)
	{
		return;
	}

	Delay = FMath::Max(Delay, 0.1f);
	const TWeakObjectPtr<AMobaPlayerState> WeakPlayer(&Player);
	const TWeakObjectPtr<AMobaHeroCharacter> WeakHero(&Hero);
	FTimerHandle& Timer = RespawnTimers.FindOrAdd(WeakPlayer);
	GetWorldTimerManager().SetTimer(
	    Timer, FTimerDelegate::CreateUObject(this, &AMobaGameMode::TryCompleteRespawn, WeakPlayer, WeakHero), Delay,
	    false);
	Player.SetRespawnEndTime(GameState->GetServerWorldTimeSeconds() + Delay);
}

void AMobaGameMode::TryCompleteRespawn(TWeakObjectPtr<AMobaPlayerState> WeakPlayer,
                                       TWeakObjectPtr<AMobaHeroCharacter> WeakHero)
{
	RespawnTimers.Remove(WeakPlayer);
	AMobaPlayerState* Player = WeakPlayer.Get();
	if (!Player)
	{
		return;
	}

	AMobaHeroCharacter* Hero = WeakHero.Get();
	if (Hero && Player->GetPawn() == Hero && IsValid(Hero->GetController()) && Hero->IsDead())
	{
		const APlayerStart* Start = FindTeamPlayerStart(Player->GetTeamTag());
		if (!Start || !Hero->RespawnAt(*Start))
		{
			ScheduleHeroRespawn(*Player, *Hero, 1.0f);
			return;
		}
	}
	Player->SetRespawnEndTime(0.0);
}

void AMobaGameMode::Logout(AController* Exiting)
{
	if (AMobaPlayerState* Player = Exiting ? Exiting->GetPlayerState<AMobaPlayerState>() : nullptr)
	{
		Player->Summons->Clear();
		FTimerHandle Timer;
		if (RespawnTimers.RemoveAndCopyValue(TWeakObjectPtr<AMobaPlayerState>(Player), Timer))
		{
			GetWorldTimerManager().ClearTimer(Timer);
			Player->SetRespawnEndTime(0.0);
		}
	}
	Super::Logout(Exiting);
}

void AMobaGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(IncomeTimer);
	for (auto& Entry : RespawnTimers)
	{
		GetWorldTimerManager().ClearTimer(Entry.Value);
	}
	RespawnTimers.Reset();
	GetWorldTimerManager().ClearTimer(SelectionTimer);
	GetWorldTimerManager().ClearTimer(RematchTimer);
	Super::EndPlay(EndPlayReason);
}
