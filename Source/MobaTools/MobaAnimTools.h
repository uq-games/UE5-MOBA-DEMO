#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MobaAnimTools.generated.h"

UCLASS()
class MOBATOOLS_API UMobaAnimTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
  public:
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool BuildHeroGraph(class UAnimBlueprint* Blueprint, const TArray<class UAnimSequence*>& Poses, FName Rig);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static TArray<FVector> SampleComponentTracks(class UAnimSequence* Clip, const TArray<FName>& Bones,
	                                           const TArray<float>& Seconds);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool ShapePose(class UAnimSequence* Source, class UAnimSequence* Copy, bool bPole);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool FitAction(class UAnimMontage* Montage, const TArray<class UAnimSequence*>& Clips,
	                     const TArray<float>& Windows, bool Loop, bool Upper, FName Event, float Contact,
	                     float BlendInSeconds = .09f, float BlendOutSeconds = .21f);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool RetargetTiming(class UAnimSequence* Source, class UAnimSequence* Copy,
	                           const TArray<float>& Times, float ShaftLimit);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool CheckStrike(class UAnimMontage* Montage, class UAnimSequence* Clip, FName Event,
	                        float Strike, float Duration, float InTime, float OutTime);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static FString DescribeHeroGraph(class UAnimBlueprint* Blueprint);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static void SizeShowcase(class APlayerController* Player);
	// Absolute center XY and painted size ZW, sampled after Slate has rendered the widget.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static FVector4 MeasureWidget(class UWidget* Widget);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool CaptureGame(class APlayerController* Player, const FString& Name);

	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static void PlayShowcase(class ULevelEditorPlaySettings* Settings);

	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool FitDomainRing(class UAnimSequence* Original, UAnimSequence* Copy);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool SequenceMontage(class UAnimMontage* Montage, const TArray<UAnimSequence*>& Clips,
	                            const TArray<float>& Times, bool Loop);

	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static void ConfigureProbe(AActor* Unit, FName Field, float Value);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static FVector SkillProbe(AActor* Unit, FName Input);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static TArray<float> DamageProbe(AActor* Unit, bool Reset);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool ConfigureLocomotion(class UAnimBlueprint* Blueprint, class UAnimSequence* Idle,
	                                class UAnimSequence* Jog);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static void ClickWidget(class UButton* Button);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool MapPointer(class UUserWidget* MapWidget, FVector2D UV, FName Action);
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool ClickMap(class UUserWidget* MapWidget, FVector2D UV);
};
