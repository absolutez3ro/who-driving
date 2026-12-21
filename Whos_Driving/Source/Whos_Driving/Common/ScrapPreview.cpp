#include "CoreMinimal.h"
#include "Internationalization/Culture.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "Components/PanelWidget.h"
#include "UnrealClient.h"
#include "Containers/Ticker.h"
#include "Components/RetainerBox.h"
#include "GPlayerController.h"
#include "GVehicleCombatComponent.h"
#include "Whos_DrivingCharacter.h"
#include "Components/Button.h"
#include "GLanguageSettings.h"

static bool PreviewUI(float dt){
 if(!FParse::Param(FCommandLine::Get(),TEXT("ScrapReview")))return false;
 if(!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->GetWorld())return true;
 auto* world=GEngine->GameViewport->GetWorld();
 auto* pc=world->GetFirstPlayerController();
 if(!pc|| !world->HasBegunPlay())return true;
 if(FParse::Param(FCommandLine::Get(),TEXT("VisorReview"))){
  static int frames=0;
  if(++frames%10)return true;
  if(frames>540){FPlatformMisc::RequestExit(false);return false;}
  TArray<UUserWidget*> screens;
  UWidgetBlueprintLibrary::GetAllWidgetsOfClass(world,screens,UUserWidget::StaticClass(),true);
  FString view;
  for(auto* screen:screens){
   FString name=screen->GetName();
   if(name.Contains(TEXT("MainMenu")))view=TEXT("Home");
   if(name.Contains(TEXT("BaseWidget")))view=TEXT("Drive");
   if(name.Contains(TEXT("WBP_Shop")))view=TEXT("Garage");
   if(name.Contains(TEXT("FirstLaunch")) && frames>=180)screen->SetVisibility(ESlateVisibility::Collapsed);
  }
  if(view.IsEmpty())return true;
  const FString language = FInternationalization::Get().GetCurrentLanguage()->GetName();
  FString run; FParse::Value(FCommandLine::Get(),TEXT("Capture="),run);
  if (view == TEXT("Drive") && frames <= 220) {
   auto* driver=Cast<AGPlayerController>(pc);
   auto* ch=driver?driver->GetDriverCharacter():nullptr;
   auto* component=ch?ch->GetCombatComponent():nullptr;
   if (component){
    if(frames==100) component->ApplyDamage(1.f,pc);
    if(frames==120 || frames==150 || frames==180){
     const float ratio=frames==120?.55f:frames==150?.45f:.20f;
     component->RequestWindow(true);
     component->ApplyDamage(component->GetHealth()-component->maxHealth*ratio,pc);
    }
    if(frames==130 || frames==160 || frames==190) component->RequestWindow(false);
    float h=0,m=0;driver->GetCurrentHealth(h,m);
    UE_LOG(LogTemp,Display,TEXT("HUDVERIFY %d %s combat=%.2f/%.2f UI=%.2f/%.2f"),frames,*language,component->GetHealth(),component->maxHealth,h,m);
   }
  }
  if(frames==90||frames==110||frames==140||frames==170||frames==200||frames==270||frames==330){
   FString path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Optic")/(view+run+FString::FromInt(frames)+TEXT(".png")));
   FScreenshotRequest::RequestScreenshot(path,true,false);
  }
  if(frames==220 && view==TEXT("Drive")){
   auto* cls=LoadClass<UUserWidget>(nullptr,TEXT("/Game/Widgets/WBP_Pause.WBP_Pause_C"));
   for(auto* screen:screens)if(auto* panel=Cast<UPanelWidget>(screen->GetWidgetFromName(TEXT("pauseScaleBox")))){
    if(panel->GetChildrenCount()==0)panel->AddChild(CreateWidget<UUserWidget>(pc,cls));
    panel->GetChildAt(0)->SetVisibility(ESlateVisibility::Visible);panel->SetVisibility(ESlateVisibility::Visible);
   }
  }
  if(frames==280 && view==TEXT("Drive")){
   TArray<UUserWidget*> sub;
   UWidgetBlueprintLibrary::GetAllWidgetsOfClass(world,sub,UGLanguageSettings::StaticClass(),false);
   for(auto* section:sub) if(auto* button=Cast<UButton>(section->GetWidgetFromName(TEXT("LanguageButton")))){
    const FString prev=GGameUserSettingsIni;
    GGameUserSettingsIni=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Optic")/(run+TEXT("TestSettings.ini")));
    button->OnClicked.Broadcast();
    GGameUserSettingsIni=prev;
    UE_LOG(LogTemp,Display,TEXT("HUDLANG %s %s"),*language,*FInternationalization::Get().GetCurrentLanguage()->GetName());
    break;
   }
  }
  if(frames>=350 || (view!=TEXT("Drive") && frames>=210)){FPlatformMisc::RequestExit(false);return false;}

  return true;
 }
 static int tick=0;
 if(++tick<60||tick%24)return true;
 static TWeakObjectPtr<UUserWidget> current;
 static TWeakObjectPtr<UUserWidget> menu;
 if(!menu.IsValid()){
 TArray<UUserWidget*> all;
 UWidgetBlueprintLibrary::GetAllWidgetsOfClass(world,all,UUserWidget::StaticClass(),true);
 for(auto* w:all)if(w->GetName().Contains(TEXT("MainMenu")))menu=w;
 if(!menu.IsValid() && tick<360)return true;
 }
 static int step=0;
 static FString label=TEXT("Menu");
 FString locale=FInternationalization::Get().GetCurrentLanguage()->GetName();
 if(step%2==0){
 FString path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Night")/(locale+label+TEXT(".png")));
 UE_LOG(LogTemp,Display,TEXT("Review %s"),*path);
 FScreenshotRequest::RequestScreenshot(path,true,false);
 }else{
 if(current.IsValid())current->RemoveFromParent();
 static const TCHAR* views[]={TEXT("WBP_Loss"),TEXT("WBP_win"),TEXT("WBP_RaceFinish"),TEXT("WBP_Pause"),TEXT("WBP_FirstLaunch"),TEXT("Shop/WBP_Shop"),TEXT("BaseWidget")};
 if(step/2>=UE_ARRAY_COUNT(views)){FPlatformMisc::RequestExit(false);return false;}
 FString ref=views[step/2];label=FPaths::GetCleanFilename(ref);
 auto make=[pc](FString p){
 auto cls=LoadClass<UUserWidget>(nullptr,*(TEXT("/Game/Widgets/")+p+TEXT(".")+FPaths::GetCleanFilename(p)+TEXT("_C")));
 return CreateWidget<UUserWidget>(pc,cls);};
 auto* w=make(ref);
 if(w){
 current=w;w->AddToViewport(500);
 if(step<7){w->SetDesiredSizeInViewport(FVector2D(1200,800));w->SetPositionInViewport(FVector2D(360,140),false);}
 auto set=[](UUserWidget* dest,FName n,FString val){if(auto* txt=Cast<UTextBlock>(dest->GetWidgetFromName(n)))txt->SetText(FText::FromString(val));};
 if(step==1)set(w,TEXT("reasonText"),TEXT("ENGINE FAILURE"));
 if(step==5){set(w,TEXT("TimeText"),TEXT("02:41"));set(w,TEXT("RepairPartsText"),TEXT("PARTS   24"));set(w,TEXT("EnemyKillsText"),TEXT("KILLS   8"));set(w,TEXT("TotalMoneyText"),TEXT("$ 1 200"));}
 if(step==13){
 for(auto* item:{TEXT("hp_scalebox:WBP_HpBar"),TEXT("ammo_scalebox:WBP_GWeaponAmmo"),TEXT("timer_scalebox:WBP_RaceTimer"),TEXT("scrap_scalebox:WBP_Resources"),TEXT("skill_check_scalebox:WBP_RepairQTE")}){
 FString a,b;FString(item).Split(TEXT(":"),&a,&b);
 auto* panel=Cast<UPanelWidget>(w->GetWidgetFromName(FName(*a)));
 if(panel){auto* child=make(b);panel->AddChild(child);set(child,TEXT("TimerText"),TEXT("02:41"));set(child,TEXT("RepairPartsCountText"),TEXT("24"));set(child,TEXT("ammoText"),TEXT("12 / 60"));}
 }}
 }}
 ++step;return true;
}
static auto PreviewHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&PreviewUI));
