#pragma once

#include "CoreMinimal.h"

/**
 * Matières prêtées à un corps pour un temps (l'effacement d'un Élite qui cache le boss). Tient les siennes en vie pendant le
 * prêt, les rend, puis les lâche : un prêt oublié garderait tout l'ancien niveau en mémoire.
 * FMeshPtr : pointeur faible vers le maillage ; FSkinPtr : pointeur fort vers une matière.
 */
template <typename FMeshPtr, typename FSkinPtr>
class TBSLentSkins
{
public:
	bool IsLent() const { return Slots.Num() > 0; }

	/** Retient la matière d'origine d'un emplacement et celle qui la remplace. */
	void Lend(const FMeshPtr& Mesh, int32 Slot, const FSkinPtr& Own, const void* Lent) { Slots.Add(FSlot{Mesh, Own, Lent, Slot}); }

	/** Rend chaque matière puis lâche tout. Worn(Mesh, Slot) : adresse de la matière portée, nulle si le maillage n'est plus ; Put la
	 * pose. Un emplacement repris entre-temps par un autre effet (la dissolution d'un mort) n'est pas touché. */
	template <typename FWorn, typename FPut>
	void GiveBack(FWorn&& Worn, FPut&& Put)
	{
		for (const FSlot& One : Slots)
		{
			const void* Now = Worn(One.Mesh, One.Slot);
			if (Now != nullptr && Now == One.Lent) { Put(One.Mesh, One.Slot, One.Own); }
		}
		Slots.Empty();
	}

private:
	struct FSlot
	{
		FMeshPtr Mesh;
		FSkinPtr Own;
		const void* Lent = nullptr;
		int32 Slot = 0;
	};
	TArray<FSlot> Slots;
};
