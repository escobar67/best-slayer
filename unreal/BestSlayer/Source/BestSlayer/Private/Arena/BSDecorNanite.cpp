#include "BSDecorNanite.h"

#include "BestSlayer.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#endif

namespace BSDecorNaniteImpl
{
	TAutoConsoleVariable<int32> CVarArenaNanite(TEXT("bs.Arena.Nanite"), 1,
		TEXT("Décor des arènes : 1 = maillages Nanite fabriqués dans l'éditeur ; 0 = tout construit au lancement (recharger la carte)."));
}

bool BSDecorNanite::IsEnabled()
{
	return BSDecorNaniteImpl::CVarArenaNanite.GetValueOnGameThread() != 0;
}

FString BSDecorNanite::PackageOf(const FString& Folder, const FString& Key)
{
	return FString::Printf(TEXT("%s/SM_%s"), *Folder, *Key);
}

UStaticMesh* BSDecorNanite::Find(const FString& Folder, const FString& Key)
{
	const FString Package = PackageOf(Folder, Key);
	const FString Path = FString::Printf(TEXT("%s.SM_%s"), *Package, *Key);
	if (UStaticMesh* Made = FindObject<UStaticMesh>(nullptr, *Path))
	{
		return Made;   // déjà chargé, ou fabriqué à l'instant et pas encore enregistré
	}
	if (!FPackageName::DoesPackageExist(Package))
	{
		return nullptr;
	}
	return LoadObject<UStaticMesh>(nullptr, *Path);
}

UStaticMesh* BSDecorNanite::Make(const FString& Folder, const FString& Key, const TArray<FBSDecorMeshPart>& Parts)
{
#if WITH_EDITOR
	FMeshDescription Shape;
	FStaticMeshAttributes Attributes(Shape);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();
	TPolygonGroupAttributesRef<FName> Slots = Attributes.GetPolygonGroupMaterialSlotNames();

	UPackage* Package = CreatePackage(*PackageOf(Folder, Key));
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Package, FName(*FString::Printf(TEXT("SM_%s"), *Key)), RF_Public | RF_Standalone);
	for (int32 P = 0; P < Parts.Num(); ++P)
	{
		const FBSDecorMeshPart& Part = Parts[P];
		// l'emplacement P reçoit la matière de la section P : la Cour de nuit et celle de jour partagent leurs maillages
		const FName Slot(*FString::Printf(TEXT("Matiere%d"), P));
		const FPolygonGroupID Group = Shape.CreatePolygonGroup();
		Slots[Group] = Slot;
		Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, Slot, Slot));
		TArray<FVertexInstanceID> Corners;
		Corners.Reserve(Part.Vertices.Num());
		for (int32 I = 0; I < Part.Vertices.Num(); ++I)
		{
			const FVertexID Vertex = Shape.CreateVertex();
			Positions[Vertex] = FVector3f(Part.Vertices[I]);
			const FVertexInstanceID Corner = Shape.CreateVertexInstance(Vertex);
			Normals[Corner] = FVector3f(Part.Normals[I]);
			Tangents[Corner] = FVector3f(Part.Tangents[I]);
			Signs[Corner] = 1.f;
			// le constructeur de maillages repasse la couleur en sRGB : partir de l'octet voulu le rend inchangé
			Colors[Corner] = FVector4f(FLinearColor(Part.Colors[I].ToFColor(false)));
			Corners.Add(Corner);
		}
		for (int32 T = 0; T + 2 < Part.Triangles.Num(); T += 3)
		{
			const int32 A = Part.Triangles[T], B = Part.Triangles[T + 1], C = Part.Triangles[T + 2];
			if (A != B && B != C && C != A)   // un triangle plat ne se voit pas, et la description le refuse
			{
				const TArray<FVertexInstanceID> Face = {Corners[A], Corners[B], Corners[C]};
				Shape.CreateTriangle(Group, Face);
			}
		}
	}
	FStaticMeshSourceModel& Source = Mesh->AddSourceModel();
	Source.BuildSettings.bRecomputeNormals = false;
	Source.BuildSettings.bRecomputeTangents = false;
	Source.BuildSettings.bRemoveDegenerates = false;
	Source.BuildSettings.bGenerateLightmapUVs = false;
	Mesh->CreateMeshDescription(0, MoveTemp(Shape));
	Mesh->CommitMeshDescription(0);
	Mesh->Build(true);
	Mesh->MarkPackageDirty();
	FAssetRegistryModule::AssetCreated(Mesh);
	return Mesh;
#else
	return nullptr;
#endif
}
