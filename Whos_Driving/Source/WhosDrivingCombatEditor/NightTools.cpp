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


#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "K2Node_CallFunction.h"
#include "Kismet/KismetTextLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
void UNightTools::CheckCopy(UBlueprint* BP,bool edit){
 TArray<UEdGraph*> graphs;
 BP->GetAllGraphs(graphs);
 int count=0;
 const TArray<FString> upgradeLabels={TEXT("Wheels "),TEXT("Doors "),TEXT("SteeringWheel "),TEXT("Engine "),TEXT("Electrician "),TEXT("hp upgrade ($"),TEXT("Pistol damage ($"),TEXT("Pistol magazine capacity ($"),TEXT("Rifle damage ($"),TEXT("Rifle magazine capacity ($"),TEXT("repair everything($"),TEXT("Max speed upgrade"),TEXT("Acceleration upgrade"),TEXT("acceleration upgrade"),TEXT("Not enough money"),TEXT("Max level"),TEXT("nothing to repair"),TEXT("Vehicle destroyed"),TEXT("All players knocked out"),TEXT("Too slow!"),TEXT("unknown")};
 for(auto* g:graphs) {
 const auto nodes=g->Nodes;
 for(UEdGraphNode* n:nodes) if(n) for(auto* pin:n->Pins)
 if(pin && pin->Direction==EGPD_Input && pin->LinkedTo.IsEmpty() && (pin->PinType.PinCategory==TEXT("string") || pin->PinType.PinCategory==TEXT("text"))){
 auto s=pin->GetDefaultAsString();if(s.IsEmpty())continue;
 UE_LOG(LogTemp,Display,TEXT("LABEL %s %s %s %s %s %s"),*BP->GetName(),*g->GetName(),*n->GetName(),*pin->PinName.ToString(),*pin->PinType.PinCategory.ToString(),*s);
 if(!edit) continue;
 if(BP->GetName()==TEXT("WBP_Resources") && pin->DefaultTextValue.ToString()==TEXT("Repair parts: {Value}")){
  n->Modify();
  pin->DefaultTextValue=FText::AsCultureInvariant(TEXT("{Value}"));
  count++;
 }
 if(BP->GetName()==TEXT("WBP_GWeaponAmmo") && pin->DefaultValue==TEXT("/")){
  n->Modify();pin->DefaultValue=TEXT(" / ");count++;
 }
 if(BP->GetName()==TEXT("WBP_RepairWidget") && pin->DefaultValue==TEXT("$")){
  n->Modify();pin->DefaultValue=TEXT("   $");count++;
 }
 if((BP->GetName()==TEXT("WBP_Shop") || BP->GetName()==TEXT("WBP_Loss")) && pin->PinType.PinCategory==TEXT("string") && upgradeLabels.Contains(pin->DefaultValue)){
  FGraphNodeCreator<UK2Node_CallFunction> creator(*g);
  UK2Node_CallFunction* conv=creator.CreateNode();
  conv->SetFromFunction(UKismetTextLibrary::StaticClass()->FindFunctionByName(TEXT("Conv_TextToString")));
  conv->NodePosX=n->NodePosX-320;
  conv->NodePosY=n->NodePosY+104;
  creator.Finalize();
  auto* input=conv->FindPinChecked(TEXT("InText"));
  FString value=pin->DefaultValue;
  if(value==TEXT("repair everything($"))value=TEXT("Repair all ($");
  FGraphNodeCreator<UK2Node_CallFunction> maker(*g);
  auto* lit=maker.CreateNode();
  lit->SetFromFunction(UKismetSystemLibrary::StaticClass()->FindFunctionByName(TEXT("MakeLiteralText")));
  lit->NodePosX=n->NodePosX-650;
  lit->NodePosY=n->NodePosY+104;
  maker.Finalize();
  lit->GetReturnValuePin()->MakeLinkTo(input);
  lit->FindPinChecked(TEXT("Value"))->DefaultTextValue=FText::ChangeKey(TEXT("DrivingLabels"),FGuid::NewGuid().ToString(),FText::FromString(value));
  n->Modify();
  pin->DefaultValue.Empty();
  conv->GetReturnValuePin()->MakeLinkTo(pin);
  count++;
 }
 }
 }
 if(count>0)FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
 UE_LOG(LogTemp,Display,TEXT("TEXTUPDATES %s %d"),*BP->GetName(),count);
}


