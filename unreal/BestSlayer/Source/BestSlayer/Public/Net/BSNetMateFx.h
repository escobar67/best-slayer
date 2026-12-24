#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UBSMatchHeroRig;
struct FBSMatchHit;
struct FBSNetConfig;

/**
 * Ce qu'un joueur voit et entend de ses alliés en coop, chez l'hôte comme chez l'invité : lames, dash, ultimes, impacts et
 * sons, par les mêmes acteurs que le Débordement (ABSVfxWorld::Accompany, UBSPvpFighterEcho). Ces effets passent après ceux
 * du joueur et ceux des ennemis dans le budget de lisibilité, plus discrets et plus bas (coop.json > ally_fx_share,
 * ally_sound_db) ; ni secousse, ni vibration, ni chiffre.
 */
namespace BSNetMateFx
{
	/** Montre les effets de cet allié, à son arrivée dans la partie ; ils partent avec son corps. */
	BESTSLAYER_API void Follow(ACharacter& Ally, UBSMatchHeroRig& Rig, const FBSNetConfig& Rules);
	/** Une fois tous les héros posés : la musique et les sons de blessure restent ceux du joueur de ce poste. */
	BESTSLAYER_API void KeepEars(ACharacter& Mine);
	/** Invité : rejoue un coup que l'hôte a jugé, par les annonces du kit de ce héros. Rien ne blesse. */
	BESTSLAYER_API void Landed(ACharacter& Hero, UBSMatchHeroRig& Rig, const FBSMatchHit& Hit, bool bHeavy = false);
	/** Dernier coup d'une vague : la pose du héros tient StopMs. Le temps, commun à tous, ne s'arrête jamais. */
	BESTSLAYER_API void HoldPose(ACharacter& Hero, float StopMs);
	/** Invité : un allié vient d'être blessé par un coup franc. */
	BESTSLAYER_API void Hurt(ACharacter& Ally, const UBSMatchHeroRig& Rig);
}
