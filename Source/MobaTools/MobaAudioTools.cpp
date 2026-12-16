#include "MobaAudioTools.h"
#include "Presentation/MobaBattleAudio.h"
#include "Components/AudioComponent.h"
#include "ActiveSound.h"
#include "AudioDevice.h"
#include "AudioThread.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectIterator.h"
#include "EdGraph/EdGraphNode.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundNodeModulator.h"
#include "Sound/SoundNodeRandom.h"
#include "Sound/SoundNodeWavePlayer.h"
#include "Sound/SoundWave.h"

bool UMobaAudioTools::SystemAsset(UObject* Asset, float Value, float Extra, USoundClass* Ambient, bool Write)
{
	if (!Asset)
		return false;
	if (Write)
		Asset->Modify();
	if (auto* Track = Cast<USoundClass>(Asset))
	{
		auto& P = Track->Properties;
		if (Write)
		{
			P.Volume = Value;
			P.bIsUISound = Extra > 0;
			P.bIsMusic = false;
		}
		return P.Volume == Value && P.bIsUISound == (Extra > 0) && !P.bIsMusic;
	}
	if (auto* Range = Cast<USoundAttenuation>(Asset))
	{
		auto& A = Range->Attenuation;
		if (Write)
		{
			A.bAttenuate = A.bSpatialize = true;
			A.AttenuationShape = EAttenuationShape::Sphere;
			A.AttenuationShapeExtents = FVector(Value, 0, 0);
			A.FalloffDistance = Extra - Value;
		}
		return A.bAttenuate && A.bSpatialize && A.AttenuationShape == EAttenuationShape::Sphere &&
		       A.AttenuationShapeExtents.X == Value && A.FalloffDistance == Extra - Value;
	}
	if (auto* Limit = Cast<USoundConcurrency>(Asset))
	{
		auto& C = Limit->Concurrency;
		if (Write)
		{
			C.MaxCount = FMath::RoundToInt(Value);
			C.bLimitToOwner = false;
			C.ResolutionRule = EMaxConcurrentResolutionRule::PreventNew;
			C.RetriggerTime = Extra;
		}
		return C.MaxCount == FMath::RoundToInt(Value) && !C.bLimitToOwner &&
		       C.ResolutionRule == EMaxConcurrentResolutionRule::PreventNew && C.RetriggerTime == Extra;
	}
	if (auto* Mix = Cast<USoundMix>(Asset); Mix && Ambient)
	{
		if (Write)
		{
			Mix->FadeInTime = .035f;
			Mix->Duration = Value;
			Mix->FadeOutTime = .15f;
			Mix->SoundClassEffects.Reset();
			auto& D = Mix->SoundClassEffects.AddDefaulted_GetRef();
			D.SoundClassObject = Ambient;
			D.VolumeAdjuster = Extra;
		}
		return Mix->SoundClassEffects.Num() == 1 && Mix->SoundClassEffects[0].SoundClassObject == Ambient &&
		       Mix->SoundClassEffects[0].VolumeAdjuster == Extra && Mix->Duration == Value;
	}
	return false;
}

bool UMobaAudioTools::VariantGraph(USoundCue* Cue, const TArray<USoundWave*>& Waves, USoundClass* Track,
                                   USoundAttenuation* Range, USoundConcurrency* Limit, bool Loop, bool Write)
{
	if (!Cue || !Track || Waves.Num() < 2 || Waves.Num() > 4 || Waves.Contains(nullptr))
		return false;
	if (Write)
	{
		Cue->Modify();
		Cue->ResetGraph();
		Cue->SoundClassObject = Track;
		Cue->AttenuationSettings = Range;
		Cue->bOverrideAttenuation = false;
		Cue->bOverrideConcurrency = false;
		Cue->ConcurrencySet.Reset();
		if (Limit)
			Cue->ConcurrencySet.Add(Limit);
		Cue->VolumeMultiplier = 1.f;
		auto* Mod = Cue->ConstructSoundNode<USoundNodeModulator>();
		auto* Random = Cue->ConstructSoundNode<USoundNodeRandom>();
		Mod->GraphNode->NodePosX = -260;
		Random->GraphNode->NodePosX = -530;
		Cue->FirstNode = Mod;
		Mod->PitchMin = .94f;
		Mod->PitchMax = 1.06f;
		Mod->VolumeMin = .92f;
		Mod->VolumeMax = 1.04f;
		if (!Mod->ChildNodes.Num())
			Mod->InsertChildNode(0);
		Mod->ChildNodes[0] = Random;
		Random->bRandomizeWithoutReplacement = true;
		for (int32 I = 0; I < Waves.Num(); ++I)
		{
			auto* Player = Cue->ConstructSoundNode<USoundNodeWavePlayer>();
			Player->SetSoundWave(Waves[I]);
			Player->bLooping = Loop;
			Player->GraphNode->NodePosX = -940;
			Player->GraphNode->NodePosY = 170 * I - 100;
			if (I >= Random->ChildNodes.Num())
				Random->InsertChildNode(I);
			Random->ChildNodes[I] = Player;
		}
		Cue->LinkGraphNodesFromSoundNodes();
		Cue->PostEditChange();
	}
	const auto* Mod = Cast<USoundNodeModulator>(Cue->FirstNode);
	if (!Mod || Mod->ChildNodes.Num() != 1 || Mod->PitchMin != .94f || Mod->PitchMax != 1.06f ||
	    Mod->VolumeMin != .92f || Mod->VolumeMax != 1.04f || Cue->SoundClassObject != Track ||
	    Cue->AttenuationSettings != Range || Cue->bOverrideAttenuation || Cue->bOverrideConcurrency ||
	    Cue->ConcurrencySet.Num() != (Limit ? 1 : 0) || (Limit && !Cue->ConcurrencySet.Contains(Limit)))
		return false;
	const auto* Random = Cast<USoundNodeRandom>(Mod->ChildNodes[0]);
	if (!Random || !Random->bRandomizeWithoutReplacement || Random->ChildNodes.Num() != Waves.Num() ||
	    Random->Weights.Num() != Waves.Num())
		return false;
	for (int32 I = 0; I < Waves.Num(); ++I)
	{
		const auto* Player = Cast<USoundNodeWavePlayer>(Random->ChildNodes[I]);
		if (!Player || Player->GetSoundWave() != Waves[I] || Player->bLooping != Loop || Random->Weights[I] <= 0)
			return false;
	}
	return true;
}

int32 UMobaAudioTools::WorldComponents(AActor* Listener)
{
	if (!IsValid(Listener))
		return -1;
	int32 Count = 0;
	for (TObjectIterator<UAudioComponent> It; It; ++It)
		if (It->GetWorld() == Listener->GetWorld())
			++Count;
	return Count;
}

int32 UMobaAudioTools::ActiveVoices(AActor* Listener, FName Key)
{
	const auto* Bank = UMobaBattleAudio::Find(Listener);
	const auto* Clip = Bank ? Bank->Clips.Find(Key) : nullptr;
	auto* Device = Clip ? Listener->GetWorld()->GetAudioDeviceRaw() : nullptr;
	if (!Device || !Clip->Get())
		return -1;
	int32 Count = 0;
	FAudioThread::RunCommandOnAudioThread([Device, Sound = Clip->Get(), &Count]()
	{
		for (const auto* Voice : Device->GetActiveSounds())
			if (Voice && Voice->GetSound() == Sound)
				++Count;
	});
	FAudioCommandFence Fence;
	Fence.BeginFence();
	Fence.Wait();
	return Count;
}

int32 UMobaAudioTools::SwarmVolley(const TArray<AActor*>& Mechs)
{
	int32 Submitted = 0;
	for (auto* Unit : Mechs)
		if (IsValid(Unit) && Unit->GetNetMode() == NM_Client && UMobaBattleAudio::Play(Unit, "MechHit"))
			++Submitted;
	return Submitted;
}
