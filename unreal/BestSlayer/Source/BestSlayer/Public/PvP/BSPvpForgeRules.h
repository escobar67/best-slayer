#pragma once

#include "CoreMinimal.h"
#include "Hub/BSForgeSheetModel.h"
#include "Items/BSWeaponForge.h"

/** Réglages de la forge du Débordement (Data/pvp_forge.json). */
struct BESTSLAYER_API FBSPvpForgeConfig
{
	/** Temps sans coup reçu avant de pouvoir forger (s). */
	float CalmS = 1.5f;
	/** Un bot regarde ses achats à ce rythme (s). */
	float BotEveryS = 4.f;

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

/**
 * Règles de la forge en Débordement, sans moteur (GDD multijoueur-pvp D5 : « Or et forge par joueur, forge accessible dans
 * sa moitié seulement »). La partie ne s'arrête pas : la forge s'ouvre à tout moment chez soi, et un coup reçu la referme.
 */
namespace BSPvpForgeRules
{
	/** Ouverture pour FBSWeaponForge : l'accalmie chez soi remplace la pause entre deux vagues. */
	BESTSLAYER_API FBSForgeAccess Access(const FBSPvpForgeSeen& Seen, const FBSPvpForgeConfig& Cfg);
	/** Clé de la phrase qui dit pourquoi elle reste fermée ; vide si elle s'ouvre ou s'il n'y a rien à dire (à terre, fini). */
	BESTSLAYER_API FString WhyClosed(const FBSPvpForgeSeen& Seen, const FBSPvpForgeConfig& Cfg);
	/** Achat d'un bot : une mutation, sinon un renfort, sinon la voie déjà la plus avancée. Vide : rien à sa portée. */
	BESTSLAYER_API FString NextBuy(const FBSForgeSheet& Sheet);
}
