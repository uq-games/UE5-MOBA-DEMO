#include "UI/MobaHUDWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "Hero/MobaHeroDefinition.h"
#include "MobaGameplayTags.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

void UMobaHUDWidget::Solo()
{
	if (auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer()); PC && PC->IsLocalController())
	{
		if (const auto* Def = PC->LocalHeroDefinition())
			PC->PlayLocalEffect(Def->LockSound);
		PC->Server_StartSoloBotMatch(NAME_None);
	}
}

void UMobaHUDWidget::LoadSelectionPortraits(const AMobaGameState& Match)
{
	// The catalog is class data. Bind the draft-only portraits once, outside the HUD refresh timer.
	static const FName ArtSlots[] = {TEXT("Art0"), TEXT("Art1"), TEXT("Art2")};
	const FString Folder = FPaths::ProjectContentDir() / TEXT("Slate/Selection");
	for (int32 I = 0; I < UE_ARRAY_COUNT(ArtSlots) && I < Match.HeroCatalog.Num(); ++I)
	{
		const auto* Hero = Match.HeroCatalog[I].Get();
		if (!Hero)
			continue;
		const FString Path = Folder / (Hero->HeroId.ToString() + TEXT(".png"));
		if (auto* Portrait = FImageUtils::ImportFileAsTexture2D(Path))
			SetPicture(ArtSlots[I], Portrait);
	}
}

void UMobaHUDWidget::SelectIndex(int32 Index)
{
	auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer());
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	if (PC && PC->IsLocalController() && GS && GS->HeroCatalog.IsValidIndex(Index) && GS->HeroCatalog[Index])
	{
		PC->PlayLocalEffect(GS->HeroCatalog[Index]->SelectSound);
		PC->Server_SelectHero(GS->HeroCatalog[Index]->HeroId);
	}
}
void UMobaHUDWidget::SelectFirst()
{
	SelectIndex(0);
}
void UMobaHUDWidget::SelectSecond()
{
	SelectIndex(1);
}
void UMobaHUDWidget::SelectThird()
{
	SelectIndex(2);
}
void UMobaHUDWidget::LockHero()
{
	if (auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer()); PC && PC->IsLocalController())
	{
		if (const auto* Def = PC->LocalHeroDefinition())
			PC->PlayLocalEffect(Def->LockSound);
		PC->Server_LockInHero();
	}
}

void UMobaHUDWidget::RefreshSelectionClock(const AMobaGameState& Match, const AMobaPlayerState& Player)
{
	const int32 Time = FMath::Max(0, FMath::CeilToInt(Match.HeroSelectEndTime - Match.GetServerWorldTimeSeconds()));
	bool bOpponent = false;
	for (const auto& State : Match.PlayerArray)
		if (auto* Other = Cast<AMobaPlayerState>(State); Other && Other != &Player)
			bOpponent = Other->bHeroLockedIn;
	SetLabel("SelectClock", FString::Printf(TEXT("%s方    /    %02d 秒    /    对手%s"),
	                                      Player.GetTeamTag() == MobaTags::Team_Blue ? TEXT("蓝") : TEXT("红"), Time,
	                                      bOpponent ? TEXT("已锁定") : TEXT("选择中")));
}

void UMobaHUDWidget::RefreshSelection()
{
	const auto* GS = Cast<AMobaGameState>(BoundGameState.Get());
	auto* Panel = FindPart(TEXT("HeroSelectPanel"));
	auto* PS = OwnState.Get();
	if (!GS || !PS || !Panel)
		return;
	if (GS->MatchResult.Phase != EMobaMatchPhase::HeroSelect)
	{
		if (Panel->GetVisibility() != ESlateVisibility::Collapsed)
		{
			Panel->SetVisibility(ESlateVisibility::Collapsed);
			if (SkillCooldown)
				SkillCooldown->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}
	if (!bLoadedPortraits)
	{
		LoadSelectionPortraits(*GS);
		bLoadedPortraits = true;
	}
	Panel->SetVisibility(ESlateVisibility::Visible);
	if (auto* SoloEntry = FindPart("SoloButton"))
		SoloEntry->SetIsEnabled(GS->PlayerArray.Num() == 1);
	RefreshSelectionClock(*GS, *PS);
	static const FName Titles[] = {TEXT("Title0"), TEXT("Title1"), TEXT("Title2")};
	const int32 N = GS->HeroCatalog.Num();
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Titles)); I++)
	{
		auto* Button = Cast<UButton>(FindPart(FName(*FString::Printf(TEXT("Hero%d"), I))));
		if (!Button)
			continue;
		const auto* Def = I < N ? GS->HeroCatalog[I].Get() : nullptr;
		Button->SetVisibility(Def ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!Def)
			continue;
		SetLabel(Titles[I], Def->DisplayName.ToString());
		Button->SetIsEnabled(!PS->bHeroLockedIn);
		Button->SetRenderTranslation(FVector2D((3 - N) * 145, 0));
		Button->SetBackgroundColor(FLinearColor::Transparent);
		if (auto* Rim = FindPart(*FString::Printf(TEXT("Focus%d"), I)))
			Rim->SetRenderOpacity(Def->HeroId == PS->SelectedHeroId ? 1.f : .52f);
	}
	const auto* Def = GS->Hero(PS->SelectedHeroId);
	if (auto* Lock = Cast<UButton>(FindPart(TEXT("LockHeroButton"))))
		Lock->SetIsEnabled(Def && !PS->bHeroLockedIn);
	SetLabel("LockLabel", PS->bHeroLockedIn ? TEXT("已锁定") : TEXT("锁定英雄"));
	// Preview the first card until a player makes a choice. Only a replicated selection can be locked.
	const auto* Preview = Def ? Def : (N ? GS->HeroCatalog[0].Get() : nullptr);
	if (!Preview)
		return;
	const FString Passive = Preview->PassiveDescription.ToString();
	SetLabel("PassiveDetails", Preview->DisplayName.ToString() + TEXT("    /    被动    ") + Passive);
	FString Details;
	for (const FGameplayTag& Key : MobaTags::SkillInputs())
		if (const auto* Info = Preview->AbilityDisplayMap.Find(Key))
		{
			if (!Details.IsEmpty())
				Details += TEXT("\n");
			Details += Key.ToString().Right(1) + TEXT("    ") + Info->Name.ToString() + TEXT("    ") +
			           Info->Description.ToString();
		}
	SetLabel("HeroDetails", Details);
}
