#include "GLanguageSettings.h"

#include "Components/Button.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Kismet/KismetInternationalizationLibrary.h"

void UGLanguageSettings::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (LanguageButton)
	{
		LanguageButton->OnClicked.AddUniqueDynamic(this, &UGLanguageSettings::ToggleLanguage);
	}
}

void UGLanguageSettings::ToggleLanguage()
{
#if WITH_EDITOR
	if (GIsEditor)
	{
		// PIE has a separate preview language. Never switch the editor's own UI.
		auto& manager = FTextLocalizationManager::Get();
		const FString next = manager.IsGameLocalizationPreviewEnabled() ? TEXT("en") : TEXT("ru");
		manager.ConfigureGameLocalizationPreviewLanguage(next);
		manager.EnableGameLocalizationPreview(next);
		return;
	}
#endif
	const bool russian = UKismetInternationalizationLibrary::GetCurrentLanguage().StartsWith(TEXT("ru"));
	UKismetInternationalizationLibrary::SetCurrentLanguage(russian ? TEXT("en") : TEXT("ru"), true);
}
