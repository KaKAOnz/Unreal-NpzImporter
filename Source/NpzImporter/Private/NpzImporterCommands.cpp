#include "NpzImporterCommands.h"

#define LOCTEXT_NAMESPACE "FNpzImporterCommands"

FNpzImporterCommands::FNpzImporterCommands()
	: TCommands<FNpzImporterCommands>(
		TEXT("NpzImporter"),
		LOCTEXT("ContextDescription", "NPZ Importer"),
		NAME_None,
		FAppStyle::GetAppStyleSetName())
{
}

void FNpzImporterCommands::RegisterCommands()
{
	UI_COMMAND(ImportSmplxNpz, "Import SMPL-X NPZ...", "Convert an AMASS or split-field SMPL-X NPZ to FBX in Blender and import it into the project.", EUserInterfaceActionType::Button, FInputChord());
}

#undef LOCTEXT_NAMESPACE
