#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "Engine/DeveloperSettings.h"
#include "NpzImporterSettings.generated.h"

UCLASS(Config=EditorPerProjectUserSettings, DefaultConfig, meta=(DisplayName="NPZ Importer"))
class NPZIMPORTER_API UNpzImporterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UNpzImporterSettings();

	virtual FName GetCategoryName() const override;
	virtual FName GetContainerName() const override;

#if WITH_EDITOR
	virtual FText GetSectionText() const override;
	virtual FText GetSectionDescription() const override;
#endif

	UPROPERTY(Config, EditAnywhere, Category="Blender", meta=(FilePathFilter="exe", DisplayName="Blender Executable Path"))
	FFilePath BlenderExecutablePath;

	UPROPERTY(Config, EditAnywhere, Category="Blender", meta=(DisplayName="SMPL-X Addon Package Or Directory", ToolTip="Path to the SMPL-X Blender addon zip or the smplx_blender_addon directory."))
	FFilePath SmplxAddonPath;

	UPROPERTY(Config, EditAnywhere, Category="Import", meta=(DisplayName="Show FBX Import Dialog", ToolTip="If enabled, Unreal will show the standard FBX import options dialog after NPZ conversion instead of importing automatically."))
	bool bShowImportDialog;

	UPROPERTY(Config, EditAnywhere, Category="Import", meta=(AllowedClasses="SkeletalMesh", DisplayName="Default Skeletal Mesh", ToolTip="Default skeletal mesh used for animation-only import when automatic import mode is enabled."))
	FSoftObjectPath DefaultSkeletalMesh;
};
