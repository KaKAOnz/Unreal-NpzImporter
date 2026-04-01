#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"
#include "Styling/AppStyle.h"

class FNpzImporterCommands : public TCommands<FNpzImporterCommands>
{
public:
	FNpzImporterCommands();

	virtual void RegisterCommands() override;

	TSharedPtr<FUICommandInfo> ImportSmplxNpz;
};
