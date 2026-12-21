#include "NightTools.h"
#include "BaseWidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNodeWavePlayer.h"
#include "Sound/SoundWave.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/FileHelper.h"
TArray<UWidget*> UNightTools::Widgets(UBlueprint* BP) { return CastChecked<UBaseWidgetBlueprint>(BP)->GetAllSourceWidgets(); }
UWidget* UNightTools::NewImage(UBlueprint* BP,FName Name) {return CastChecked<UBaseWidgetBlueprint>(BP)->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),Name);}
bool UNightTools::Wire(USoundCue* Cue, USoundWave* Wave){
 for(auto& Node:Cue->AllNodes) if(auto* Player=Cast<USoundNodeWavePlayer>(Node)){
 Cue->Modify(); Player->Modify(); Player->SetSoundWave(Wave); Player->bLooping=true; Player->PostEditChange(); Cue->PostEditChange();return true;}
 return false;
}
UObject* UNightTools::MakeFont(){
 FString Base=TEXT("/Game/Widgets/Night/");
 auto* Font=NewObject<UFont>(CreatePackage(*(Base+TEXT("F_Exo2"))),TEXT("F_Exo2"),RF_Public|RF_Standalone);
 Font->FontCacheType=EFontCacheType::Runtime;
 auto& Fonts=Font->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
 Fonts.Reset();
 for(FString Weight : {TEXT("600SemiBold"),TEXT("700Bold"),TEXT("900Black_Italic")}){
 FString Name=TEXT("Exo2_")+Weight;
 auto* Face=NewObject<UFontFace>(CreatePackage(*(Base+Name)),*Name,RF_Public|RF_Standalone);
 TArray<uint8> Bytes;
 if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectSavedDir()/TEXT("Night")/(Name+TEXT(".ttf")))))return nullptr;
 Face->FontFaceData->SetData(MoveTemp(Bytes));
 Face->CacheSubFaces(); Face->LoadingPolicy=EFontLoadingPolicy::Inline;
 FAssetRegistryModule::AssetCreated(Face);Face->MarkPackageDirty();
 Fonts.Emplace_GetRef(FName(Weight[0]=='6'?TEXT("SemiBold"):Weight[0]=='7'?TEXT("Bold"):TEXT("BlackItalic"))).Font=FFontData(Face);
 }
  FAssetRegistryModule::AssetCreated(Font);Font->MarkPackageDirty();return Font;
}

