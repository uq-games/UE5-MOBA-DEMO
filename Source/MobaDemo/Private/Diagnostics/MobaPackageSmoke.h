#pragma once

#if UE_BUILD_DEVELOPMENT
#include "Containers/Ticker.h"

// Passive, opt-in check of packaged clients and independent hosts. Never changes match state or synthesizes RPCs.
class FMobaPackageSmoke
{
public:
	void Start();
	void Stop();

private:
	bool Sample(float DeltaSeconds);
	bool Ready(class UWorld& World);
	bool ClientAssets(const class AMobaGameState& State);
	FTSTicker::FDelegateHandle Timer;
	double Started = 0;
	double StableFrom = 0;
	double ReportAt = 0;
	bool bAssetsReady = false;
	bool bDraining = false;
	bool bCaptured = false;
	bool bWaitingForPeers = false;
	FString WaitingFor = TEXT("network world");
};
#endif
