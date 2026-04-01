#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/UICommandList.h"
#include "Modules/ModuleManager.h"
#include "Widgets/Notifications/SNotificationList.h"

class FNpzImporterModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	void ImportNpzFileAsync(const FString& InputNpzPath, const FString& DestinationPath);
	TArray<UObject*> ImportNpzFileSync(const FString& InputNpzPath, const FString& DestinationPath, FString& OutError);

private:
	void RegisterMenus();
	void PluginButtonClicked();
	TArray<UObject*> ImportGeneratedFbx(const FString& InputNpzPath, const FString& OutputFbxPath, const FString& DestinationPath, bool bShowNotifications, FString* OutError = nullptr);
	void ShowNotification(const FString& Message, SNotificationItem::ECompletionState State) const;

	TSharedPtr<FUICommandList> PluginCommands;
};
