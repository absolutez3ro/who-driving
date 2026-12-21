#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NightTools.generated.h"
class UWidget;
class USoundCue;
class USoundWave;
UCLASS()
class UNightTools : public UBlueprintFunctionLibrary
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable) static void CheckCopy(UBlueprint* BP,bool edit);
 UFUNCTION(BlueprintCallable) static TArray<UWidget*> Widgets(UBlueprint* BP);
 UFUNCTION(BlueprintCallable) static UObject* MakeFont();
 UFUNCTION(BlueprintCallable) static bool Wire(USoundCue* Cue, USoundWave* Wave);
 UFUNCTION(BlueprintCallable) static UWidget* NewImage(UBlueprint* BP,FName Name);
};
