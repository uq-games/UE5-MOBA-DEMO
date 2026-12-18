#include "MobaAnimTools.h"
#include "Components/Button.h"
#include "Components/Widget.h"
#include "Blueprint/UserWidget.h"
#include "Widgets/SWidget.h"
#include "Editor.h"
#include "Editor/UnrealEdEngine.h"
#include "UnrealEdGlobals.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "Async/Async.h"

void UMobaAnimTools::ClickWidget(UButton* Button)
{
	if (IsValid(Button) && Button->GetIsEnabled())
		Button->OnClicked.Broadcast();
}

bool UMobaAnimTools::MapPointer(UUserWidget* MapWidget, FVector2D UV, FName Action)
{
	if (!IsValid(MapWidget) || !MapWidget->IsVisible() || MapWidget->GetWorld()->WorldType != EWorldType::PIE)
		return false;
	const auto Widget = MapWidget->GetCachedWidget();
	if (!Widget.IsValid())
		return false;
	const FGeometry Geo = MapWidget->GetCachedGeometry();
	const FVector2D Screen = Geo.LocalToAbsolute(UV * FVector2D(Geo.GetLocalSize()));
	TSet<FKey> Held;
	if (Action != "Release")
		Held.Add(EKeys::LeftMouseButton);
	if (Action == "Move")
		Held.Add(EKeys::RightMouseButton);
	const FPointerEvent Pointer(0, Screen, Screen, Held,
	                            Action == "Move" ? EKeys::RightMouseButton : EKeys::LeftMouseButton, 0,
	                            FModifierKeysState());
	if (Action == "Drag")
		return Widget->OnMouseMove(Geo, Pointer).IsEventHandled();
	if (Action == "Release")
		return Widget->OnMouseButtonUp(Geo, Pointer).IsEventHandled();
	return Widget->OnMouseButtonDown(Geo, Pointer).IsEventHandled();
}

bool UMobaAnimTools::ClickMap(UUserWidget* MapWidget, FVector2D UV)
{
	if (!IsValid(MapWidget) || !MapWidget->IsVisible())
		return false;
	const auto Widget = MapWidget->GetCachedWidget();
	if (!Widget.IsValid())
		return false;
	const FGeometry Geo = MapWidget->GetCachedGeometry();
	const FVector2D Screen = Geo.LocalToAbsolute(UV * FVector2D(Geo.GetLocalSize()));
	TSet<FKey> Held{EKeys::LeftMouseButton};
	const FPointerEvent Down(0, Screen, Screen, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
	const bool bHandled = Widget->OnMouseButtonDown(Geo, Down).IsEventHandled();
	Held.Reset();
	const FPointerEvent Up(0, Screen, Screen, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
	return Widget->OnMouseButtonUp(Geo, Up).IsEventHandled() && bHandled;
}

void UMobaAnimTools::PlayShowcase(ULevelEditorPlaySettings* Settings)
{
	if (!Settings || !GUnrealEd)
		return;
	Settings->NewWindowWidth = 1920;
	Settings->NewWindowHeight = 1080;
	Settings->SetClientWindowSize(FIntPoint(1920, 1080));
	FRequestPlaySessionParams Params;
	Params.WorldType = EPlaySessionWorldType::PlayInEditor;
	Params.EditorPlaySettings = Settings;
	GUnrealEd->RequestPlaySession(Params);
}

// Account for the PIE window chrome without cropping or resampling game pixels.
void UMobaAnimTools::SizeShowcase(APlayerController* Player)
{
	auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
	if (!Local || !Local->ViewportClient || Player->GetWorld()->WorldType != EWorldType::PIE)
		return;
	auto Window = Local->ViewportClient->GetWindow();
	auto Viewport = Local->ViewportClient->GetGameViewportWidget();
	if (Window && Viewport)
	{
		const FVector2D Current(Viewport->GetCachedGeometry().GetDrawSize());
		const FVector2D Target(1920, 1080);
		if (Current.X > 0 && Current.Y > 0 && !Current.Equals(Target, .01))
		{
			// Resize() would add the title and border a second time.
			const FVector2D Outer(Window->GetSizeInScreen());
			Window->ReshapeWindow(Window->GetPositionInScreen(), Outer + Target - Current);
		}
	}
}

FVector4 UMobaAnimTools::MeasureWidget(UWidget* Widget)
{
	if (!IsValid(Widget))
		return FVector4(0, 0, 0, 0);

	const FGeometry& Geometry = Widget->GetPaintSpaceGeometry();
	const FVector2D Size(Geometry.GetLocalSize());
	const FVector2D Center(Geometry.LocalToAbsolute(Size * .5));
	const FVector2D Extent(Geometry.GetAbsoluteSize());
	return FVector4(Center.X, Center.Y, Extent.X, Extent.Y);
}

bool UMobaAnimTools::CaptureGame(APlayerController* Player, const FString& Name)
{
	auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
	if (!Local || !Local->ViewportClient || FPaths::GetCleanFilename(Name) != Name)
		return false;
	auto Viewport = Local->ViewportClient->GetGameViewportWidget();
	TArray<FColor> Pixels;
	FIntVector Size;
	if (!Viewport || !FSlateApplication::Get().TakeScreenshot(Viewport.ToSharedRef(), Pixels, Size) ||
	    Pixels.Num() == 0 || Pixels.Num() != Size.X * Size.Y)
		return false;
	for (auto& Pixel : Pixels)
		Pixel.A = 255;
	const FString Path = FPaths::ProjectSavedDir() / "Screenshots/WindowsEditor" / (Name + ".png");
	// Keep PNG compression off the game thread during sub-second movement samples.
	Async(EAsyncExecution::ThreadPool,
	      [Path, Size, Pixels = MoveTemp(Pixels)]()
	      {
		      TArray64<uint8> Bytes;
		      FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Bytes);
		      if (!FFileHelper::SaveArrayToFile(Bytes, *Path))
			      UE_LOG(LogTemp, Error, TEXT("Cannot save %s"), *Path);
	      });
	return true;
}
