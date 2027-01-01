#pragma once

#include "Vfx/BSVfxTypes.h"

/**
 * Déchirure électrique, sans moteur : la porte des vagues (rouge, ou violette pour une vague de Faille) et la Faille de partie.
 * L'air casse le long d'un éclair, les deux lèvres s'écartent et des arcs essaient de les recoudre. Ni pierre, ni tourbillon,
 * ni rien à plat au sol. Réglages : Data/vfx.json > gate_tear et match_rift > tear (mêmes clés).
 */
namespace BSAaaTear
{
	struct BESTSLAYER_API FTear
	{
		/** Pied au sol, et sens de la face vers le joueur (à plat, unitaire). */
		FVector Foot = FVector::ZeroVector;
		FVector Toward = FVector(1, 0, 0);
		FLinearColor Color = FLinearColor(0.58f, 0.013f, 0.027f);
		float TimeS = 0.f;
		/** Part de l'éclair déjà descendue du ciel (0 à 1) : la fêlure de l'annonce. */
		float Crack = 1.f;
		/** Écart des lèvres : 0 fêlure, 1 grande ouverte ; un peu plus pendant l'à-coup de l'ouverture. */
		float Open = 1.f;
		/** Secondes depuis l'ouverture (négatif : fermée, ou ouverte depuis toujours) : l'éclat du claquement. */
		float OpenS = -1.f;
		/** 1 : posée ; vers 0 : les lèvres se rejoignent, puis le trait se rétracte. */
		float Fade = 1.f;
		/** Temps depuis la dernière sortie d'un monstre (s) ; négatif : aucune. */
		float SurgeS = -1.f;
		/** Angle (radians) dont elle a tourné depuis sa pose pour suivre l'œil : le fond glisse d'autant, le bord non. */
		float Swung = 0.f;
		float SizeK = 1.f;
		float EnergyRef = 4.f;
		int32 Seed = 0;
		/** Option photosensible : les arcs vivent plus longtemps et plus rien ne claque. */
		bool bCalm = false;
	};
	/** Descente de l'éclair, AgeS après l'annonce. */
	BESTSLAYER_API float CrackAt(const FBSVfxSheet& Cfg, float AgeS);
	/** Écart des lèvres, OpenS après l'ouverture (négatif : encore fermée) : elles claquent, dépassent, puis respirent. */
	BESTSLAYER_API float OpenAt(const FBSVfxSheet& Cfg, float OpenS);
	/** Souffle d'une sortie de monstre : 1 à l'instant du passage, 0 ensuite. */
	BESTSLAYER_API float Surge(const FBSVfxSheet& Cfg, float SurgeS);
	/** Hauteur de la pointe (cm). */
	BESTSLAYER_API float HeightCm(const FBSVfxSheet& Cfg, float SizeK);
	/** Part de l'effet gardée quand l'œil est à DistCm : il s'efface avant de barrer l'écran. */
	BESTSLAYER_API float Near(const FBSVfxSheet& Cfg, float DistCm);
	/** Ce que la matière M_PortailPlaie reçoit (Vfx/BSPortalPane), à la taille 1 ; tailles en m. */
	struct BESTSLAYER_API FPane
	{
		float LiftM = 0.f, HighM = 0.f, HalfM = 0.f;
		float TimeS = 0.f;
		float Open = 0.f;
		/** Souffle : sortie d'un monstre, claquement de l'ouverture, ou battement de la fêlure qui prévient. */
		float Rush = 0.f;
		/** Part visible, du pied (0) à la pointe (1). */
		float From = 0.f, To = 1.f;
		/** 0 : rien à dessiner (refermée, ou l'œil contre elle). */
		float Force = 0.f;
	};
	BESTSLAYER_API FPane Pane(const FBSVfxSheet& Cfg, const FTear& Tear, float DistCm);
	/** Temps donné aux matières des portails : plus lent en mode photosensible, et bouclé pour rester précis. */
	BESTSLAYER_API float ShaderTime(float TimeS, bool bCalm);
	BESTSLAYER_API void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Cfg, const FTear& Tear, const FVector& Camera);
	/** Arc brisé de A à B, tourné vers l'œil : cœur net et gaine douce. SwayCm : ampleur des cassures ; Seed : son tracé. */
	BESTSLAYER_API void Arc(FBSVfxMesh& Glow, const FVector& A, const FVector& B, const FVector& Camera, float SwayCm, float WidthCm, int32 Seed,
		const FLinearColor& Core, const FLinearColor& Sheath, bool bFork);
}
