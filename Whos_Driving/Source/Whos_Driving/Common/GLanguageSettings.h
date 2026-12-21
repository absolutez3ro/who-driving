#pragma once

#include "Blueprint/UserWidget.h"
#include "GLanguageSettings.generated.h"

/** Language selector shared by the main menu and pause settings. */
UCLASS(Abstract)
class WHOS_DRIVING_API UGLanguageSettings : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<class UButton> LanguageButton;

	UFUNCTION()
	void ToggleLanguage();
};
