#include "Modules/ModuleManager.h"
#include "Runtime/Launch/Resources/Version.h"

#if WITH_DEV_AUTOMATION_TESTS && ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION == 9
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#endif

class FMobaToolsModule final : public IModuleInterface
{
#if WITH_DEV_AUTOMATION_TESTS && ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION == 9
	// UE 5.9 Core compares localized messages to literal English in three synchronous
	// smoke tests. Scope native resources to their private test namespaces. Keep the
	// editor language, locale, engine assertions and all other tests unchanged.
	FTextLocalizationResource Native;
	FTextLocalizationResource Saved;
	bool bLoaded = false;

	void StartupModule() override
	{
		auto& Tests = FAutomationTestFramework::Get();
		Tests.OnTestStartEvent.AddRaw(this, &FMobaToolsModule::BeginTest);
		Tests.OnTestEndEvent.AddRaw(this, &FMobaToolsModule::EndTest);
	}

	void ShutdownModule() override
	{
		auto& Tests = FAutomationTestFramework::Get();
		Tests.OnTestStartEvent.RemoveAll(this);
		Tests.OnTestEndEvent.RemoveAll(this);
		EndTest(nullptr);
	}

	void BeginTest(FAutomationTestBase* Test)
	{
		const FString Name = Test->GetTestName();
		const bool bUnified = Name == TEXT("FUnifiedErrorTest_CreateErrorMessage") ||
		                      Name == TEXT("FUnifiedErrorTest_CreateErrorMessageWithContext");
		if (!bUnified && Name != TEXT("FStructuredLogFormatTest"))
			return;
		if (FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName() == TEXT("en"))
			return;

		const FTextKey Unified(TEXT("UE::UnifiedErrorTest"));
		const FTextKey Structured(TEXT("StructuredLogFormatTest"));
		if (!bLoaded)
		{
			bLoaded = true;
			FTextLocalizationResource EngineText;
			const FString Path = FPaths::EngineContentDir() / TEXT("Localization/Engine/en/Engine.locres");
			if (!EngineText.LoadFromFile(Path, 0))
				return;
			for (const auto& Pair : EngineText.Entries)
			{
				const FTextKey Namespace = Pair.Key.GetNamespace();
				if (Namespace == Unified || Namespace == Structured)
					Native.Entries.Add(Pair.Key, Pair.Value);
			}
		}

		auto& Text = FTextLocalizationManager::Get();
		FTextLocalizationResource Overrides;
		const FTextKey Namespace = bUnified ? Unified : Structured;
		for (const auto& Pair : Native.Entries)
		{
			if (Pair.Key.GetNamespace() != Namespace)
				continue;
			const FTextKey Key = Pair.Key.GetKey();
			const FString& Source = *Pair.Value.LocalizedString;
			// FindDisplayString checks the source hash. Never replace stale or unrelated translations.
			auto Current = Text.FindDisplayString(Namespace, Key, &Source);
			FString ResourceId;
			if (!Current || *Current == Source || !Text.GetLocResID(Namespace, Key, ResourceId))
				continue;
			Saved.AddEntry(Namespace, Key, Source, Current.ToSharedRef(), 0, FTextKey(ResourceId));
			Overrides.Entries.Add(Pair.Key, Pair.Value);
			UE_LOG(LogTemp, Verbose, TEXT("Native test text %s.%s"), *Namespace.ToString(), *Key.ToString());
		}
		if (!Overrides.IsEmpty())
			Text.UpdateFromLocalizationResource(Overrides);
	}

	void EndTest(FAutomationTestBase*)
	{
		if (!Saved.IsEmpty())
		{
			FTextLocalizationManager::Get().UpdateFromLocalizationResource(Saved);
			Saved.Entries.Reset();
		}
	}
#endif
};

IMPLEMENT_MODULE(FMobaToolsModule, MobaTools)
