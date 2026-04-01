#include "NpzImporterModule.h"

#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "Async/Async.h"
#include "DesktopPlatformModule.h"
#include "Factories/FbxFactory.h"
#include "Factories/FbxImportUI.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/FileManager.h"
#include "Interfaces/IMainFrameModule.h"
#include "LevelEditor.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "NpzImporterCommands.h"
#include "NpzImporterSettings.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "FNpzImporterModule"

namespace NpzImporter
{
	const FString DestinationPath = TEXT("/Game/Imported/SMPLX");
	const FString DefaultSkeletonAssetPath = TEXT("/NpzImporter/SK_SMPLX.SK_SMPLX");
	const FName MenuOwner = TEXT("NpzImporter");
	const TCHAR* PluginName = TEXT("NpzImporter");
	const TCHAR* BlenderScriptRelativePath = TEXT("Scripts/export_smplx_zombie.py");
	const TCHAR* SettingsPath = TEXT("Project Settings > Plugins > NPZ Importer");
}

struct FResolvedNpzImporterPaths
{
	FString BlenderExecutablePath;
	FString SmplxAddonPath;
	FString BlenderScriptPath;
};

static FString QuoteArg(const FString& Value)
{
	return FString::Printf(TEXT("\"%s\""), *Value);
}

static FString GetPluginScriptPath()
{
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(NpzImporter::PluginName);
	if (!Plugin.IsValid())
	{
		return FString();
	}

	return FPaths::ConvertRelativePathToFull(Plugin->GetBaseDir() / NpzImporter::BlenderScriptRelativePath);
}

static FString ExtractActionableBlenderError(const FString& StdOut, const FString& StdErr)
{
	TArray<FString> CandidateLines;
	(StdErr + TEXT("\n") + StdOut).ParseIntoArrayLines(CandidateLines, false);

	for (int32 Index = CandidateLines.Num() - 1; Index >= 0; --Index)
	{
		const FString Line = CandidateLines[Index].TrimStartAndEnd();
		if (Line.StartsWith(TEXT("ERROR:")))
		{
			return Line.RightChop(6).TrimStartAndEnd();
		}
	}

	return FString();
}

static bool ResolveConfiguredPaths(const UNpzImporterSettings& Settings, FResolvedNpzImporterPaths& OutPaths, FString& OutError)
{
	const FString ConfiguredBlenderExecutablePath = Settings.BlenderExecutablePath.FilePath.TrimStartAndEnd();
	const FString ConfiguredSmplxAddonPath = Settings.SmplxAddonPath.FilePath.TrimStartAndEnd();

	OutPaths.BlenderExecutablePath = ConfiguredBlenderExecutablePath.IsEmpty()
		? FString()
		: FPaths::ConvertRelativePathToFull(ConfiguredBlenderExecutablePath);
	OutPaths.SmplxAddonPath = ConfiguredSmplxAddonPath.IsEmpty()
		? FString()
		: FPaths::ConvertRelativePathToFull(ConfiguredSmplxAddonPath);
	OutPaths.BlenderScriptPath = GetPluginScriptPath();

	if (OutPaths.BlenderExecutablePath.IsEmpty())
	{
		OutError = FString::Printf(TEXT("Blender executable path is not configured. Set it in %s."), NpzImporter::SettingsPath);
		return false;
	}

	if (!FPaths::FileExists(OutPaths.BlenderExecutablePath))
	{
		OutError = FString::Printf(TEXT("Configured Blender executable was not found: %s. Update %s."), *OutPaths.BlenderExecutablePath, NpzImporter::SettingsPath);
		return false;
	}

	if (OutPaths.SmplxAddonPath.IsEmpty())
	{
		OutError = FString::Printf(TEXT("SMPL-X addon path is not configured. Set it in %s."), NpzImporter::SettingsPath);
		return false;
	}

	if (!FPaths::FileExists(OutPaths.SmplxAddonPath) && !FPaths::DirectoryExists(OutPaths.SmplxAddonPath))
	{
		OutError = FString::Printf(TEXT("Configured SMPL-X addon path was not found: %s. Update %s."), *OutPaths.SmplxAddonPath, NpzImporter::SettingsPath);
		return false;
	}

	if (OutPaths.BlenderScriptPath.IsEmpty())
	{
		OutError = TEXT("Could not resolve the NpzImporter plugin directory.");
		return false;
	}

	if (!FPaths::FileExists(OutPaths.BlenderScriptPath))
	{
		OutError = FString::Printf(TEXT("Blender script not found in plugin: %s"), *OutPaths.BlenderScriptPath);
		return false;
	}

	return true;
}

static bool ExecuteBlenderScript(const FResolvedNpzImporterPaths& Paths, const FString& ScriptArguments, int32& OutReturnCode, FString& OutStdOut, FString& OutStdErr, FString& OutError)
{
	const FString BlenderArgs = FString::Printf(
		TEXT("--background --python %s -- %s --addon-path %s"),
		*QuoteArg(Paths.BlenderScriptPath),
		*ScriptArguments,
		*QuoteArg(Paths.SmplxAddonPath));

	const bool bExecOk = FPlatformProcess::ExecProcess(*Paths.BlenderExecutablePath, *BlenderArgs, &OutReturnCode, &OutStdOut, &OutStdErr);
	if (bExecOk && OutReturnCode == 0)
	{
		return true;
	}

	const FString ActionableError = ExtractActionableBlenderError(OutStdOut, OutStdErr);
	OutError = ActionableError.IsEmpty()
		? FString::Printf(TEXT("Blender exited with code %d. Check the Output Log for details."), OutReturnCode)
		: ActionableError;
	return false;
}

static USkeleton* ResolveDefaultSkeleton(const UNpzImporterSettings& Settings, FString& OutError)
{
	if (!Settings.DefaultSkeletalMesh.IsNull())
	{
		USkeletalMesh* DefaultSkeletalMesh = Cast<USkeletalMesh>(Settings.DefaultSkeletalMesh.TryLoad());
		if (DefaultSkeletalMesh == nullptr)
		{
			OutError = FString::Printf(TEXT("Default Skeletal Mesh could not be loaded: %s"), *Settings.DefaultSkeletalMesh.ToString());
			return nullptr;
		}

		USkeleton* MeshSkeleton = DefaultSkeletalMesh->GetSkeleton();
		if (MeshSkeleton == nullptr)
		{
			OutError = FString::Printf(TEXT("Default Skeletal Mesh has no Skeleton: %s"), *Settings.DefaultSkeletalMesh.ToString());
			return nullptr;
		}

		return MeshSkeleton;
	}

	USkeleton* FallbackSkeleton = Cast<USkeleton>(StaticLoadObject(USkeleton::StaticClass(), nullptr, *NpzImporter::DefaultSkeletonAssetPath));
	if (FallbackSkeleton == nullptr)
	{
		OutError = FString::Printf(TEXT("No default SMPL-X skeleton could be resolved. Configure Default Skeletal Mesh in %s."), NpzImporter::SettingsPath);
	}

	return FallbackSkeleton;
}

void FNpzImporterModule::StartupModule()
{
	FNpzImporterCommands::Register();
	PluginCommands = MakeShared<FUICommandList>();
	PluginCommands->MapAction(
		FNpzImporterCommands::Get().ImportSmplxNpz,
		FExecuteAction::CreateRaw(this, &FNpzImporterModule::PluginButtonClicked));

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FNpzImporterModule::RegisterMenus));
}

void FNpzImporterModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(NpzImporter::MenuOwner);
	PluginCommands.Reset();
	FNpzImporterCommands::Unregister();
}

void FNpzImporterModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(NpzImporter::MenuOwner);

	const FNpzImporterCommands& Commands = FNpzImporterCommands::Get();
	UToolMenu* Menu = UToolMenus::Get()->ExtendMenu(TEXT("LevelEditor.MainMenu.Tools"));
	FToolMenuSection& Section = Menu->FindOrAddSection(TEXT("NpzImporter"));
	Section.AddMenuEntryWithCommandList(Commands.ImportSmplxNpz, PluginCommands);
}

void FNpzImporterModule::PluginButtonClicked()
{
	const UNpzImporterSettings* Settings = GetDefault<UNpzImporterSettings>();
	FResolvedNpzImporterPaths Paths;
	FString Message;
	if (!ResolveConfiguredPaths(*Settings, Paths, Message))
	{
		UE_LOG(LogTemp, Error, TEXT("%s"), *Message);
		ShowNotification(Message, SNotificationItem::CS_Fail);
		return;
	}

	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (DesktopPlatform == nullptr)
	{
		const FString DesktopPlatformMessage = TEXT("Desktop platform module unavailable; cannot open file picker.");
		UE_LOG(LogTemp, Error, TEXT("%s"), *DesktopPlatformMessage);
		ShowNotification(DesktopPlatformMessage, SNotificationItem::CS_Fail);
		return;
	}

	void* ParentWindowHandle = nullptr;
	if (FModuleManager::Get().IsModuleLoaded(TEXT("MainFrame")))
	{
		IMainFrameModule& MainFrameModule = FModuleManager::LoadModuleChecked<IMainFrameModule>(TEXT("MainFrame"));
		if (MainFrameModule.GetParentWindow().IsValid() && MainFrameModule.GetParentWindow()->GetNativeWindow().IsValid())
		{
			ParentWindowHandle = MainFrameModule.GetParentWindow()->GetNativeWindow()->GetOSWindowHandle();
		}
	}

	TArray<FString> SelectedFiles;
	const bool bPickedFile = DesktopPlatform->OpenFileDialog(
		ParentWindowHandle,
		TEXT("Import AMASS / SMPL-X NPZ"),
		FPaths::ProjectDir(),
		TEXT(""),
		TEXT("NumPy Zip (*.npz)|*.npz"),
		EFileDialogFlags::None,
		SelectedFiles);

	if (!bPickedFile || SelectedFiles.Num() == 0)
	{
		UE_LOG(LogTemp, Display, TEXT("SMPL-X NPZ import canceled."));
		return;
	}

	const FString InputNpzPath = SelectedFiles[0];
	ImportNpzFileAsync(InputNpzPath, NpzImporter::DestinationPath);
	return;
}

void FNpzImporterModule::ImportNpzFileAsync(const FString& InputNpzPath, const FString& DestinationPath)

{
	const UNpzImporterSettings* Settings = GetDefault<UNpzImporterSettings>();
	FResolvedNpzImporterPaths Paths;
	FString ResolveError;
	if (!ResolveConfiguredPaths(*Settings, Paths, ResolveError))
	{
		UE_LOG(LogTemp, Error, TEXT("%s"), *ResolveError);
		ShowNotification(ResolveError, SNotificationItem::CS_Fail);
		return;
	}

	const FString OutputFbxPath = FPaths::ChangeExtension(InputNpzPath, TEXT("fbx"));
	IFileManager::Get().Delete(*OutputFbxPath, false, true, true);

	ShowNotification(TEXT("Converting AMASS / SMPL-X NPZ with Blender..."), SNotificationItem::CS_Pending);

	Async(EAsyncExecution::ThreadPool, [this, Paths, InputNpzPath, OutputFbxPath, DestinationPath]()
	{
		int32 ReturnCode = INDEX_NONE;
		FString StdOut;
		FString StdErr;
		FString LocalError;
		const bool bExecOk = ExecuteBlenderScript(
			Paths,
			FString::Printf(TEXT("--input %s --output %s"), *QuoteArg(InputNpzPath), *QuoteArg(OutputFbxPath)),
			ReturnCode,
			StdOut,
			StdErr,
			LocalError);

		AsyncTask(ENamedThreads::GameThread, [this, InputNpzPath, OutputFbxPath, DestinationPath, bExecOk, StdOut = MoveTemp(StdOut), StdErr = MoveTemp(StdErr), LocalError = MoveTemp(LocalError)]() mutable
		{
			FString Message = LocalError;
			if (!bExecOk || !FPaths::FileExists(OutputFbxPath))
			{
				if (bExecOk && !FPaths::FileExists(OutputFbxPath))
				{
					Message = FString::Printf(TEXT("Blender finished but did not write the expected FBX file: %s"), *OutputFbxPath);
				}
				else
				{
					Message = FString::Printf(TEXT("Blender conversion failed: %s"), *Message);
				}
				UE_LOG(LogTemp, Error, TEXT("%s"), *Message);
				if (!StdOut.IsEmpty())
				{
					UE_LOG(LogTemp, Error, TEXT("Blender stdout:\n%s"), *StdOut);
				}
				if (!StdErr.IsEmpty())
				{
					UE_LOG(LogTemp, Error, TEXT("Blender stderr:\n%s"), *StdErr);
				}
				ShowNotification(Message, SNotificationItem::CS_Fail);
				return;
			}

			UE_LOG(LogTemp, Display, TEXT("Generated FBX: %s"), *OutputFbxPath);
			ShowNotification(TEXT("Importing generated FBX into Unreal..."), SNotificationItem::CS_Pending);
			ImportGeneratedFbx(InputNpzPath, OutputFbxPath, DestinationPath, true);
		});
	});
}

TArray<UObject*> FNpzImporterModule::ImportNpzFileSync(const FString& InputNpzPath, const FString& DestinationPath, FString& OutError)
{
	const UNpzImporterSettings* Settings = GetDefault<UNpzImporterSettings>();
	FResolvedNpzImporterPaths Paths;
	if (!ResolveConfiguredPaths(*Settings, Paths, OutError))
	{
		return {};
	}

	const FString OutputFbxPath = FPaths::ChangeExtension(InputNpzPath, TEXT("fbx"));
	IFileManager::Get().Delete(*OutputFbxPath, false, true, true);

	int32 ReturnCode = INDEX_NONE;
	FString StdOut;
	FString StdErr;
	if (!ExecuteBlenderScript(
		Paths,
		FString::Printf(TEXT("--input %s --output %s"), *QuoteArg(InputNpzPath), *QuoteArg(OutputFbxPath)),
		ReturnCode,
		StdOut,
		StdErr,
		OutError))
	{
		UE_LOG(LogTemp, Error, TEXT("Blender conversion failed: %s"), *OutError);
		if (!StdOut.IsEmpty())
		{
			UE_LOG(LogTemp, Error, TEXT("Blender stdout:\n%s"), *StdOut);
		}
		if (!StdErr.IsEmpty())
		{
			UE_LOG(LogTemp, Error, TEXT("Blender stderr:\n%s"), *StdErr);
		}
		return {};
	}

	if (!FPaths::FileExists(OutputFbxPath))
	{
		OutError = FString::Printf(TEXT("Blender finished but did not write the expected FBX file: %s"), *OutputFbxPath);
		return {};
	}

	return ImportGeneratedFbx(InputNpzPath, OutputFbxPath, DestinationPath, false, &OutError);
}

TArray<UObject*> FNpzImporterModule::ImportGeneratedFbx(const FString& InputNpzPath, const FString& OutputFbxPath, const FString& DestinationPath, bool bShowNotifications, FString* OutError)
{
	const UNpzImporterSettings* Settings = GetDefault<UNpzImporterSettings>();

	FString SkeletonResolutionError;
	USkeleton* DefaultSkeleton = ResolveDefaultSkeleton(*Settings, SkeletonResolutionError);
	if (!Settings->bShowImportDialog && DefaultSkeleton == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("%s"), *SkeletonResolutionError);
		if (bShowNotifications)
		{
			ShowNotification(SkeletonResolutionError, SNotificationItem::CS_Fail);
		}
		if (OutError)
		{
			*OutError = SkeletonResolutionError;
		}
		return {};
	}

	UFbxImportUI* ImportOptions = NewObject<UFbxImportUI>();
	ImportOptions->bAutomatedImportShouldDetectType = false;
	ImportOptions->bImportAsSkeletal = true;
	ImportOptions->bImportAnimations = true;
	ImportOptions->bImportMesh = Settings->bShowImportDialog;
	ImportOptions->bImportTextures = false;
	ImportOptions->bImportMaterials = false;
	ImportOptions->Skeleton = DefaultSkeleton;
	ImportOptions->OriginalImportType = DefaultSkeleton != nullptr ? FBXIT_Animation : FBXIT_SkeletalMesh;
	ImportOptions->MeshTypeToImport = DefaultSkeleton != nullptr ? FBXIT_Animation : FBXIT_SkeletalMesh;
	if (!Settings->bShowImportDialog)
	{
		ImportOptions->bImportMesh = false;
		ImportOptions->OriginalImportType = FBXIT_Animation;
		ImportOptions->MeshTypeToImport = FBXIT_Animation;
		ImportOptions->Skeleton = DefaultSkeleton;
	}

	FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"));
	if (Settings->bShowImportDialog)
	{
		UFbxFactory* FbxFactory = NewObject<UFbxFactory>();
		FbxFactory->ImportUI = ImportOptions;
		FbxFactory->OriginalImportUI = ImportOptions;
		FbxFactory->EnableShowOption();
		FbxFactory->SetDetectImportTypeOnImport(false);

		UAssetImportTask* DialogImportTask = NewObject<UAssetImportTask>();
		DialogImportTask->Filename = OutputFbxPath;
		DialogImportTask->DestinationPath = DestinationPath;
		DialogImportTask->bAutomated = false;
		DialogImportTask->bSave = true;
		DialogImportTask->bReplaceExisting = true;
		DialogImportTask->Factory = FbxFactory;
		DialogImportTask->Options = ImportOptions;

		AssetToolsModule.Get().ImportAssetTasks({ DialogImportTask });
		if (DialogImportTask->GetObjects().Num() == 0)
		{
			const FString ImportFailureMessage = FString::Printf(TEXT("FBX import was cancelled or did not produce any assets: %s"), *OutputFbxPath);
			UE_LOG(LogTemp, Error, TEXT("%s"), *ImportFailureMessage);
			if (bShowNotifications)
			{
				ShowNotification(ImportFailureMessage, SNotificationItem::CS_Fail);
			}
			if (OutError)
			{
				*OutError = ImportFailureMessage;
			}
			return {};
		}

		const FString SuccessMessage = FString::Printf(
			TEXT("Imported %d asset(s) from %s into %s"),
			DialogImportTask->GetObjects().Num(),
			*FPaths::GetCleanFilename(InputNpzPath),
			*DestinationPath);
		UE_LOG(LogTemp, Display, TEXT("%s"), *SuccessMessage);
		if (bShowNotifications)
		{
			ShowNotification(SuccessMessage, SNotificationItem::CS_Success);
		}
		return DialogImportTask->GetObjects();
	}

	UFbxFactory* AutomatedFbxFactory = NewObject<UFbxFactory>();
	AutomatedFbxFactory->ImportUI = ImportOptions;
	AutomatedFbxFactory->OriginalImportUI = ImportOptions;
	AutomatedFbxFactory->SetDetectImportTypeOnImport(false);

	UAssetImportTask* ImportTask = NewObject<UAssetImportTask>();
	ImportTask->Filename = OutputFbxPath;
	ImportTask->DestinationPath = DestinationPath;
	ImportTask->bAutomated = !Settings->bShowImportDialog;
	ImportTask->bSave = true;
	ImportTask->bReplaceExisting = true;
	ImportTask->Factory = AutomatedFbxFactory;
	ImportTask->Options = ImportOptions;

	AssetToolsModule.Get().ImportAssetTasks({ ImportTask });

	if (ImportTask->GetObjects().Num() == 0)
	{
		const FString ImportFailureMessage = FString::Printf(TEXT("FBX import did not produce any assets: %s"), *OutputFbxPath);
		UE_LOG(LogTemp, Error, TEXT("%s"), *ImportFailureMessage);
		if (bShowNotifications)
		{
			ShowNotification(ImportFailureMessage, SNotificationItem::CS_Fail);
		}
		if (OutError)
		{
			*OutError = ImportFailureMessage;
		}
		return {};
	}

	const FString SuccessMessage = FString::Printf(
		TEXT("Imported %d asset(s) from %s into %s"),
		ImportTask->GetObjects().Num(),
		*FPaths::GetCleanFilename(InputNpzPath),
		*DestinationPath);
	UE_LOG(LogTemp, Display, TEXT("%s"), *SuccessMessage);
	if (bShowNotifications)
	{
		ShowNotification(SuccessMessage, SNotificationItem::CS_Success);
	}
	return ImportTask->GetObjects();
}

void FNpzImporterModule::ShowNotification(const FString& Message, SNotificationItem::ECompletionState State) const
{
	FNotificationInfo Info(FText::FromString(Message));
	Info.ExpireDuration = 5.0f;
	Info.bUseLargeFont = false;
	Info.bUseSuccessFailIcons = true;
	FSlateNotificationManager::Get().AddNotification(Info)->SetCompletionState(State);
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FNpzImporterModule, NpzImporter)
