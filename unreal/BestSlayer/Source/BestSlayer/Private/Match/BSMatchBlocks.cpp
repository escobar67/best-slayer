// Boîtes pleines des modèles d'événement : ce qui arrête le héros autour de l'autel, du marchand et du coffre.

#include "Match/BSMatchBlocks.h"

TArray<FBSMarkerBlock> BSMatchBlocks::Of(EModel Model)
{
	// Mesures prises sur event_props.py (Blender m → Unreal cm : X = -y, Y = -x), un peu en retrait des bords
	TArray<FBSMarkerBlock> Out;
	const auto Add = [&Out](const FVector& Center, const FVector& Extent)
	{
		FBSMarkerBlock& B = Out.AddDefaulted_GetRef();
		B.Center = Center;
		B.Extent = Extent;
	};
	switch (Model)
	{
	case EModel::Altar:
		// bloc et dalle ; montants avec leur contrefort ; stèle et volant. Les marches restent praticables.
		Add(FVector(0, 0, 58), FVector(44, 75, 58));
		Add(FVector(-44, 104, 150), FVector(42, 30, 150));
		Add(FVector(-44, -104, 150), FVector(42, 30, 150));
		Add(FVector(-84, 0, 150), FVector(20, 68, 150));
		break;
	case EModel::Merchant:
		// malle-comptoir ; colporteur ; quatre poteaux ; caisses ; rouleaux d'étoffe
		Add(FVector(20, 0, 43), FVector(31, 105, 43));
		Add(FVector(-42, 5, 95), FVector(28, 30, 95));
		for (const float Side : {-1.f, 1.f})
		{
			Add(FVector(74, 92 * Side, 120), FVector(6, 6, 120));
			Add(FVector(-60, 98 * Side, 140), FVector(6, 6, 140));
		}
		Add(FVector(-15, -162, 50), FVector(32, 32, 50));
		Add(FVector(-19, 142, 25), FVector(28, 40, 25));
		break;
	case EModel::Chest:
		Add(FVector(0, 0, 45), FVector(40, 56, 45));
		break;
	case EModel::Convoy:
		// plateau et roues de l'épave (prp_convoi_epave.glb, sommets au-dessus de 0,6 m) ; débris bas et timon restent libres
		Add(FVector(4, 0, 65), FVector(150, 100, 65));
		break;
	default:
		break;
	}
	return Out;
}
