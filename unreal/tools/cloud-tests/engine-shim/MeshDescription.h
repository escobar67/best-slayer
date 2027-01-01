// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FVertexID { int32 GetValue() const; }; struct FVertexInstanceID { int32 GetValue() const; }; struct FPolygonGroupID { int32 GetValue() const; }; struct FTriangleID { int32 GetValue() const; };
struct FMeshDescription { FVertexID CreateVertex(); FVertexInstanceID CreateVertexInstance(const FVertexID); FPolygonGroupID CreatePolygonGroup(); FTriangleID CreateTriangle(const FPolygonGroupID, TArrayView<const FVertexInstanceID>, TArray<int32>* = nullptr); };
