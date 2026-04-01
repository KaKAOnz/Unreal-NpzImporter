#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "NpzImportFactory.generated.h"

UCLASS()
class NPZIMPORTER_API UNpzImportFactory : public UFactory
{
	GENERATED_BODY()

public:
	UNpzImportFactory();

	virtual bool FactoryCanImport(const FString& Filename) override;
	virtual UObject* FactoryCreateFile(
		UClass* InClass,
		UObject* InParent,
		FName InName,
		EObjectFlags Flags,
		const FString& Filename,
		const TCHAR* Parms,
		FFeedbackContext* Warn,
		bool& bOutOperationCanceled) override;
};
