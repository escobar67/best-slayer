#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSUltimateGauge.h"

/**
 * Jauge d'ultime d'un héros dont l'hôte est le seul juge : elle suit l'hôte, sauf pendant qu'un ultime tout juste lancé
 * ici n'est pas encore connu de lui. Sans moteur.
 */
struct FBSNetPuppetGauge
{
	/** Écart de jauge sans effet visible. */
	static constexpr float Slack = 0.001f;
	/** Attente de l'hôte après un ultime lancé ici (ticks). */
	static constexpr int32 HoldTicks = 45;

	int32 Hold = 0;

	/** Un ultime est demandé : si la jauge peut le payer, l'état de l'hôte attend. */
	void Press(const FBSUltimateGauge& G) { Hold = G.IsFull() ? HoldTicks : Hold; }
	void Step() { Hold = FMath::Max(Hold - 1, 0); }
	/** Part de jauge (0 à 1) lue chez l'hôte. */
	void Follow(FBSUltimateGauge& G, float Ult) const
	{
		if (Hold > 0) { return; }
		if (Ult >= 1.f)
		{
			if (!G.IsFull()) { G.Add(G.MaxCharge); } // Add et non SetCharge : le kit annonce « ultime prêt »
		}
		else if (FMath::Abs(G.Ratio() - Ult) > Slack) { G.SetCharge(Ult * G.MaxCharge); }
	}
};
