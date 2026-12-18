#include "MobaNetTools.h"

#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/MobaHeroCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Framework/MobaPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

bool UMobaNetTools::EmulateWeakLink(UWorld* World)
{
#if DO_ENABLE_NET_TEST
	if (IsValid(World) && World->WorldType == EWorldType::PIE)
	{
		if (auto* Driver = World->GetNetDriver())
		{
			FPacketSimulationSettings Settings;
			Settings.PktLag = 90;
			Settings.PktLagVariance = 15;
			Settings.PktLoss = 2;
			Driver->SetPacketSimulationSettings(Settings);
			return true;
		}
	}
#endif
	return false;
}

TMap<FString, double> UMobaNetTools::ReadLink(AMobaPlayerController* Controller)
{
	TMap<FString, double> Result;
	const auto* Driver = IsValid(Controller) ? Controller->GetWorld()->GetNetDriver() : nullptr;
	if (!Driver)
		return Result;
	const auto* Connection = Controller->GetNetMode() == NM_Client ? Driver->ServerConnection.Get()
	                                                              : Controller->GetNetConnection();
	if (!IsValid(Connection))
		return Result;
#if DO_ENABLE_NET_TEST
	const auto& S = Connection->PacketSimulationSettings;
	Result.Add(TEXT("lag"), S.PktLag);
	Result.Add(TEXT("variance"), S.PktLagVariance);
	Result.Add(TEXT("loss"), S.PktLoss);
	Result.Add(TEXT("other"), S.PktLossMinSize | S.PktLossMaxSize | S.PktOrder | S.PktDup | S.PktLagMin |
	                           S.PktLagMax | S.PktIncomingLagMin | S.PktIncomingLagMax | S.PktIncomingLoss |
	                           S.PktJitter | S.PktFrameDelay | S.PktIncomingFrameDelay | S.PktBufferBloatInMS |
	                           S.PktIncomingBufferBloatInMS);
#endif
	Result.Add(TEXT("rttMs"), Connection->AvgLag * 1000.);
	Result.Add(TEXT("rawMs"), Connection->RawPingInSeconds * 1000.);
	Result.Add(TEXT("jitterMs"), Connection->GetAverageJitterInMS());
	Result.Add(TEXT("outBytes"), Connection->OutTotalBytes);
	Result.Add(TEXT("outPackets"), Connection->OutTotalPackets);
	Result.Add(TEXT("outLost"), Connection->OutTotalPacketsLost);
	Result.Add(TEXT("inBytes"), Connection->InTotalBytes);
	Result.Add(TEXT("inPackets"), Connection->InTotalPackets);
	Result.Add(TEXT("inLost"), Connection->InTotalPacketsLost);
	return Result;
}

TMap<FString, double> UMobaNetTools::ReadCombat(AMobaPlayerController* Controller)
{
	TMap<FString, double> Result;
	const auto* Hero = IsValid(Controller) ? Cast<AMobaHeroCharacter>(Controller->GetPawn()) : nullptr;
	const auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	if (!ASC)
		return Result;
	Result.Add(TEXT("buffered"), Controller->HasBufferedInput());
	Result.Add(TEXT("busy"), ASC->CombatBusy());
	Result.Add(TEXT("recovery"), Hero->RecoveryClip != nullptr);
	Result.Add(TEXT("moving"), Hero->MovingBySkill());
	const auto* Animation = Hero->GetMesh() ? Hero->GetMesh()->GetAnimInstance() : nullptr;
	if (const auto* Clip = Animation ? Animation->GetCurrentActiveMontage() : nullptr)
		if (const auto* Active = Animation->GetActiveInstanceForMontage(Clip))
			Result.Add(Clip->GetName(), Active->GetInstanceID());
	const auto* Movement = Hero->GetCharacterMovement();
	if (Hero->GetLocalRole() == ROLE_AutonomousProxy && Movement && Movement->HasPredictionData_Client())
		Result.Add(TEXT("savedMoves"), Movement->GetPredictionData_Client_Character()->SavedMoves.Num());
	return Result;
}
