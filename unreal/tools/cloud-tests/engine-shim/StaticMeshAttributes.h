// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "MeshDescription.h"
template <typename Id, typename T> struct TShimAttributesRef { T& operator[](Id) const; };
template <typename T> using TVertexAttributesRef = TShimAttributesRef<FVertexID, T>; template <typename T> using TVertexInstanceAttributesRef = TShimAttributesRef<FVertexInstanceID, T>; template <typename T> using TPolygonGroupAttributesRef = TShimAttributesRef<FPolygonGroupID, T>;
class FStaticMeshAttributes { public: explicit FStaticMeshAttributes(FMeshDescription&); void Register(bool = false); TVertexAttributesRef<FVector3f> GetVertexPositions(); TVertexInstanceAttributesRef<FVector3f> GetVertexInstanceNormals(); TVertexInstanceAttributesRef<FVector3f> GetVertexInstanceTangents(); TVertexInstanceAttributesRef<float> GetVertexInstanceBinormalSigns(); TVertexInstanceAttributesRef<FVector4f> GetVertexInstanceColors(); TPolygonGroupAttributesRef<FName> GetPolygonGroupMaterialSlotNames(); };
