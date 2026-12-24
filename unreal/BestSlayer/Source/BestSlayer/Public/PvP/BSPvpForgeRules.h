#pragma once

#include "CoreMinimal.h"
#include "Core/BSSettingsModel.h"
#include "Hub/BSForgeSheetModel.h"
#include "Items/BSWeaponForge.h"
#include "PvP/BSPvpMatchState.h"

/** Réglages de la forge du Débordement (Data/pvp_forge.json). */
struct BESTSLAYER_API FBSPvpForgeConfig
{
	/** Temps sans coup reçu avant de pouvoir forger (s). */
	float CalmS = 1.5f;
	/** Un bot regarde ses achats à ce rythme (s). */
	float BotEveryS = 4.f;
	/** Le HUD vérifie qu'un achat est à portée à ce rythme (s). */
	float LookEveryS = 0.25f;
	/** Verrou de la bande après une ouverture ou un achat (s). */
	float AgainS = 0.3f;
	/** Écart minimal entre deux sons « un achat est à portée » (s). */
	float ChimeEveryS = 20.f;

	static FBSPvpForgeConfig Load(const FBSFlatJson& Json);
};

/** Ce que la partie dit d'un combattant qui voudrait forger. */
struct BESTSLAYER_API FBSPvpForgeSeen
{
	bool bRunning = false;
	bool bOver = false;
	bool bAlive = true;
	/** Il est dans la moitié de son équipe. */
	bool bHome = true;
	/** Secondes de partie depuis le dernier coup reçu. */
	float SinceHurtS = 1000.f;
};

/** Fin de vague d'une moitié : la prime se paie une fois, que la vague soit nettoyée ou que la suivante arrive dessus. */
class BESTSLAYER_API FBSPvpWavePay
{
public:
	/** Wave vient de finir chez Team ; vrai la première fois seulement. */
	bool Close(EBSPvpTeam Team, int32 Wave);

private:
	int32 Paid[2] = {0, 0};
};

/**
 * Règles de la forge en Débordement, sans moteur (GDD multijoueur-pvp, point 8 : « Or et forge par joueur, forge
 * accessible dans sa moitié seulement »). La partie ne s'arrête pas : la forge s'ouvre à tout moment chez soi, et un coup
 * reçu la referme.
 */
namespace BSPvpForgeRules
{
	/** Ouverture pour FBSWeaponForge : l'accalmie chez soi remplace la pause entre deux vagues. */
	BESTSLAYER_API FBSForgeAccess Access(const FBSPvpForgeSeen& Seen, const FBSPvpForgeConfig& Cfg);
	/** Clé de la phrase qui dit pourquoi elle reste fermée ; vide si elle s'ouvre ou s'il n'y a rien à dire (à terre, fini). */
	BESTSLAYER_API FString WhyClosed(const FBSPvpForgeSeen& Seen, const FBSPvpForgeConfig& Cfg);
	/** Achat d'un bot : une mutation, sinon un renfort, sinon la voie déjà la plus avancée. Vide : rien à sa portée. */
	BESTSLAYER_API FString NextBuy(const FBSForgeSheet& Sheet);
	/** Actions que la forge ouverte laisse au héros, quelle que soit leur touche : déplacement, coups, caméra. */
	BESTSLAYER_API const TArray<const TCHAR*>& HeroActions();
	/** Touche (nom Unreal) réglée sur une de ces actions, sous l'un ou l'autre de ses noms (« 1 » ou « & »). Mapped :
	 *  BSSettingsModel::Resolve, où les quatre déplacements s'appellent « move » et les quatre regards « look ». */
	BESTSLAYER_API bool IsHeroKey(const std::string& Key, const std::vector<FBSMappedKey>& Mapped);
	/** Touche du clavier qui valide un envoi : Entrée, ou la première libre si le joueur l'a réglée ; vide si toutes sont prises. */
	BESTSLAYER_API std::string AcceptKey(const std::vector<FBSMappedKey>& Mapped);
	/** Butin qui sert en Débordement : cendre et poussière ne paient rien à la forge, elles encombreraient le sol. */
	BESTSLAYER_API TArray<FBSResourceAmount> Useful(const TArray<FBSResourceAmount>& Gains);
}
