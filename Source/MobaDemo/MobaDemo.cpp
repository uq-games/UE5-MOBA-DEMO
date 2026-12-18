#include "Modules/ModuleManager.h"

#if UE_BUILD_DEVELOPMENT
#include "Private/Diagnostics/MobaPackageSmoke.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

class FMobaGameModule final : public FDefaultGameModuleImpl
{
public:
	void StartupModule() override
	{
		if ((FPlatformProperties::RequiresCookedData() || IsRunningDedicatedServer()) &&
		    FParse::Param(FCommandLine::Get(), TEXT("MobaPackageSmoke")))
			Probe.Start();
	}

	void ShutdownModule() override
	{
		Probe.Stop();
	}

private:
	FMobaPackageSmoke Probe;
};
IMPLEMENT_PRIMARY_GAME_MODULE(FMobaGameModule, MobaDemo, "MobaDemo");
#else
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, MobaDemo, "MobaDemo");
#endif
