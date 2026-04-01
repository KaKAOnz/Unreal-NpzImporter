#include "NpzImportFactory.h"

#include "Animation/AnimSequence.h"
#include "Misc/PackageName.h"
#include "Modules/ModuleManager.h"
#include "NpzImporterModule.h"

UNpzImportFactory::UNpzImportFactory()
{
	bCreateNew = false;
	bEditorImport = true;
	SupportedClass = UAnimSequence::StaticClass();
	Formats.Add(TEXT("npz;SMPL-X NPZ"));
}

bool UNpzImportFactory::FactoryCanImport(const FString& Filename)
{
	return FPaths::GetExtension(Filename).Equals(TEXT("npz"), ESearchCase::IgnoreCase);
}

UObject* UNpzImportFactory::FactoryCreateFile(
	UClass* InClass,
	UObject* InParent,
	FName InName,
	EObjectFlags Flags,
	const FString& Filename,
	const TCHAR* Parms,
	FFeedbackContext* Warn,
	bool& bOutOperationCanceled)
{
	bOutOperationCanceled = false;

	const FString ParentPackageName = InParent != nullptr
		? InParent->GetOutermost()->GetName()
		: FString(TEXT("/Game"));
	const FString DestinationPath = FPackageName::GetLongPackagePath(ParentPackageName);

	FNpzImporterModule& Module = FModuleManager::LoadModuleChecked<FNpzImporterModule>(TEXT("NpzImporter"));
	FString Error;
	const TArray<UObject*> ImportedObjects = Module.ImportNpzFileSync(Filename, DestinationPath, Error);
	if (ImportedObjects.Num() == 0)
	{
		if (!Error.IsEmpty() && Warn != nullptr)
		{
			Warn->Log(ELogVerbosity::Error, *Error);
		}
		return nullptr;
	}

	return ImportedObjects[0];
}
