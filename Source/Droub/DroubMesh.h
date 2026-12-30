#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

/** Collects flat shaded quads given in metres. */
struct FFlatMesh
{
	TArray<FVector> V, N;
	TArray<int32> T;
	TArray<FVector2D> UV;
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward)
	{
		FVector Nrm = FVector::CrossProduct(B - A, D - A).GetSafeNormal();
		const bool bFlip = FVector::DotProduct(Nrm, Outward) < 0;
		if (bFlip) { Nrm = -Nrm; }
		const int32 S = V.Num();
		V.Append({A * 100.0, B * 100.0, C * 100.0, D * 100.0});
		N.Append({Nrm, Nrm, Nrm, Nrm});
		UV.Append({FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1)});
		// Unreal treats clockwise triangles (seen from outside) as front faces.
		if (bFlip) { T.Append({S, S + 1, S + 2, S, S + 2, S + 3}); }
		else { T.Append({S, S + 2, S + 1, S, S + 3, S + 2}); }
	}
	void Tri(const FVector& A, const FVector& B, const FVector& C, const FVector& Outward)
	{
		FVector Nrm = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
		const bool bFlip = FVector::DotProduct(Nrm, Outward) < 0;
		if (bFlip) { Nrm = -Nrm; }
		const int32 S = V.Num();
		V.Append({A * 100.0, B * 100.0, C * 100.0});
		N.Append({Nrm, Nrm, Nrm});
		UV.Append({FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1)});
		if (bFlip) { T.Append({S, S + 1, S + 2}); }
		else { T.Append({S, S + 2, S + 1}); }
	}
	void Commit(UProceduralMeshComponent* M, int32 Section, UMaterialInterface* Mat, bool bCollision = false) const
	{
		M->CreateMeshSection(Section, V, T, N, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), bCollision);
		M->SetMaterial(Section, Mat);
	}
};
