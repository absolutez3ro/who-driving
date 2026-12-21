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

static bool PreviewUI(float dt){
 if(!FParse::Param(FCommandLine::Get(),TEXT("ScrapReview")))return false;
 if(!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->GetWorld())return true;
 auto* world=GEngine->GameViewport->GetWorld();
 auto* pc=world->GetFirstPlayerController();
 if(!pc|| !world->HasBegunPlay())return true;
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
