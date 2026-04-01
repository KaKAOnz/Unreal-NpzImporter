#include "NpzImporterSettings.h"

#define LOCTEXT_NAMESPACE "NpzImporterSettings"

UNpzImporterSettings::UNpzImporterSettings()
{
	CategoryName = TEXT("Plugins");
	SectionName = TEXT("NPZ Importer");
	bShowImportDialog = true;
	DefaultSkeletalMesh = FSoftObjectPath(TEXT("/NpzImporter/SKM_SMPLX.SKM_SMPLX"));
}

FName UNpzImporterSettings::GetCategoryName() const
{
	return CategoryName;
}

FName UNpzImporterSettings::GetContainerName() const
{
	return TEXT("Project");
}

#if WITH_EDITOR
FText UNpzImporterSettings::GetSectionText() const
{
	return LOCTEXT("SectionText", "NPZ Importer");
}

FText UNpzImporterSettings::GetSectionDescription() const
{
	return LOCTEXT("SectionDescription", "Configures Blender paths and FBX import behavior used by the NPZ importer.");
}
#endif

#undef LOCTEXT_NAMESPACE
