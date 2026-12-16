#include "Presentation/MobaBattleAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

const UMobaBattleAudio* UMobaBattleAudio::Find(const UObject* Context)
{
	const auto* World = IsValid(Context) ? Context->GetWorld() : nullptr;
	auto* GS = World && World->GetNetMode() != NM_DedicatedServer ? World->GetGameState<AMobaGameState>() : nullptr;
	return GS ? GS->BattleAudio.Get() : nullptr;
}

UAudioComponent* UMobaBattleAudio::Play(AActor* Source, FName Key, float Gain, bool bAttach)
{
	if (const auto* Bank = Find(Source))
		if (const auto* Clip = Bank->Clips.Find(Key))
			return Emit(Source, *Clip, Source->GetActorLocation(), Gain, bAttach);
	return nullptr;
}

UAudioComponent* UMobaBattleAudio::At(AActor* Source, FName Key, FVector Where, float Gain)
{
	if (const auto* Bank = Find(Source))
		if (const auto* Clip = Bank->Clips.Find(Key))
			return Emit(Source, *Clip, Where, Gain);
	return nullptr;
}

UAudioComponent* UMobaBattleAudio::Emit(AActor* Source, const TSoftObjectPtr<USoundBase>& Clip, FVector Where,
                                       float Gain, bool bAttach)
{
	auto* World = IsValid(Source) ? Source->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || Clip.IsNull() || Where.ContainsNaN() ||
	    !World->AllowAudioPlayback() || !World->GetAudioDeviceRaw())
		return nullptr;
	auto* Sound = Clip.LoadSynchronous();
	if (!Sound)
		return nullptr;
	if (const auto* Bank = Find(Source); Bank && Bank->HeavyEvents.Contains(Sound->GetFName()))
		if (auto* Mix = Bank->ImpactDuck.LoadSynchronous())
			UGameplayStatics::PushSoundMixModifier(World, Mix);

	UAudioComponent* Voice = nullptr;
	if (bAttach && Source->GetRootComponent())
		Voice = UGameplayStatics::SpawnSoundAttached(Sound, Source->GetRootComponent(), NAME_None, FVector::ZeroVector,
		                                            EAttachLocation::KeepRelativeOffset, true, Gain);
	else if (Sound->GetSoundClass() && Sound->GetSoundClass()->Properties.bIsUISound)
		Voice = UGameplayStatics::SpawnSound2D(World, Sound, Gain);
	else
		Voice = UGameplayStatics::SpawnSoundAtLocation(World, Sound, Where, FRotator::ZeroRotator, Gain);
	if (Voice)
		UE_LOG(LogTemp, Verbose, TEXT("P15 VOICE %s%s %s %s"), *World->StreamingLevelsPrefix, *World->GetName(),
		       *Sound->GetName(), *Source->GetName());
	return Voice;
}
