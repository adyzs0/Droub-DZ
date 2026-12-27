#include "DroubMaterials.h"
#include "Materials/MaterialInterface.h"

namespace DroubMat
{
	static UMaterialInterface* Find(const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Droub/Materials/M_%s.M_%s"), *Name, *Name);
		return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	bool HasProjectMaterials() { return Find(TEXT("CarPaint")) != nullptr; }

	UMaterialInstanceDynamic* Make(UObject* Outer, const TCHAR* Name, const FLinearColor& Color, float Emissive)
	{
		UMaterialInterface* Base = Find(Name);
		if (!Base)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, Outer);
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			Mid->SetScalarParameterValue(TEXT("Emissive"), Emissive);
		}
		return Mid;
	}
}
