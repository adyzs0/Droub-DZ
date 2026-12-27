#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialInstanceDynamic.h"

// Uses /Game/Droub/Materials/M_<Name> when Content/Python/droub_setup.py has created it,
// otherwise the engine's basic material, so the game always runs.
namespace DroubMat
{
	UMaterialInstanceDynamic* Make(UObject* Outer, const TCHAR* Name, const FLinearColor& Color, float Emissive = 0.f);
	bool HasProjectMaterials();
}
