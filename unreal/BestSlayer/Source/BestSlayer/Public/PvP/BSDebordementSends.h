#pragma once

#include "CoreMinimal.h"
#include "PvP/BSDebordementRules.h"

/** Nature d'un envoi (send_nature). */
enum class EBSPvpSendNature : uint8
{
	Unknown,
	Monsters,
	Curse,
	Gift,
};

/** Un ennemi d'un envoi, dans l'ordre d'apparition (send_entries). */
struct BESTSLAYER_API FBSPvpSendEntry
{
	FString Type;
	bool bElite = false;
	FString Affix;
	FString Affix2;
	/** Mini-boss : poids de débordement, PV et taille propres, marqueur d'arrivée, hors réserve d'objets. */
	bool bMiniboss = false;
	float MinibossHp = 1.f;
	float MinibossScale = 1.f;
	float MarkerTime = -1.f;
	bool bNoPool = false;
};

/** Ouverture du cadeau empoisonné (gift_outcome) : de l'or, ou des Pétards. */
struct BESTSLAYER_API FBSPvpGiftOutcome
{
	bool bGold = false;
	int32 Gold = 0;
	int32 Petards = 0;
};

/**
 * Envois du Débordement en fonctions pures (portage de la seconde moitié de `src/gameplay/pvp/debordement_rules.gd` ;
 * GDD multijoueur-pvp.md D5) : contenu d'un envoi, recharges, accord d'un allié, cadeau empoisonné, point d'arrivée.
 * Repère de Godot : sol = (x, z) en mètres. Half = demi-côté jouable de la cour (arena_debordement.json > half).
 * Exemple (données du jeu, Half 40) : SendArrivalFor(« miniboss », Bleu, 0) = (23, 0) : 13 m devant le bord, devant le Fanal.
 */
namespace BSDebordementSends
{
	/** Vrai si l'envoi Kind est un mini-boss. */
	BESTSLAYER_API bool SendIsMiniboss(const FString& Kind, const FBSDebordementConfig& Cfg);
	/** Délai annonce → arrivée (s) de Kind ; −1 = délai habituel des apparitions. */
	BESTSLAYER_API float SendArriveDelay(const FString& Kind, const FBSDebordementConfig& Cfg);
	/** Ennemis de l'envoi Kind de Units unités. Champion : une Élite, affixe Affix s'il est permis, sinon le premier. */
	BESTSLAYER_API TArray<FBSPvpSendEntry> SendEntries(const FString& Kind, int32 Units, const FBSDebordementConfig& Cfg, const FString& Affix = FString());
	/** Recharge de Kind : commune (troll_cooldown_s), plus longue pour le mini-boss (miniboss_cooldown_s). */
	BESTSLAYER_API float SendCooldownS(const FString& Kind, const FBSDebordementConfig& Cfg);
	/** Secondes avant que Kind reparte (LastAny = dernier envoi de l'équipe ; LastKind = dernier départ de Kind, très négatif = jamais). */
	BESTSLAYER_API float SendReadyIn(const FString& Kind, float Now, float LastAny, float LastKind, const FBSDebordementConfig& Cfg);
	/** Affixes permis pour Kind (vide s'il ne se choisit pas). */
	BESTSLAYER_API TArray<FString> SendAffixes(const FString& Kind, const FBSDebordementConfig& Cfg);
	/** Affixe qui partira si le joueur demande Affix. */
	BESTSLAYER_API FString SendAffix(const FString& Kind, const FString& Affix, const FBSDebordementConfig& Cfg);
	/** D5 — un envoi plus cher que confirm.above_rancune attend l'accord d'un 2e membre (jamais en équipe de 1). */
	BESTSLAYER_API bool SendNeedsConfirm(float Price, int32 TeamSize, const FBSDebordementConfig& Cfg);
	/** D5 — une demande posée à AskedAt est-elle encore confirmable à Now ? */
	BESTSLAYER_API bool ConfirmOpen(float AskedAt, float Now, const FBSDebordementConfig& Cfg);
	/** Nature de l'envoi Kind. */
	BESTSLAYER_API EBSPvpSendNature SendNature(const FString& Kind, const FBSDebordementConfig& Cfg);
	/** Durée (s) de la malédiction Kind, 0 si ce n'en est pas une. */
	BESTSLAYER_API float CurseDuration(const FString& Kind, const FBSDebordementConfig& Cfg);
	/** Ouverture du cadeau : Roll dans [0, 1[ tiré par le serveur ; sous gold_chance → or (≥ 1), sinon Pétards. */
	BESTSLAYER_API FBSPvpGiftOutcome GiftOutcome(float Roll, float AvgLevel, const FBSDebordementConfig& Cfg);
	/** Point de chute du cadeau chez Target : drop_x du centre, couloir z tournant, replié dans la moitié. */
	BESTSLAYER_API FVector2D GiftDrop(EBSPvpTeam Target, int32 SendIndex, const FBSDebordementConfig& Cfg, float Half);
	/** Point d'arrivée d'un envoi chez Target : bord extérieur de la moitié, décalé sur z selon l'index de l'envoi. */
	BESTSLAYER_API FVector2D SendArrival(EBSPvpTeam Target, int32 SendIndex, const FBSDebordementConfig& Cfg, float Half);
	/** Point d'arrivée de Kind : rapproché du mur de arrive_inset_m, puis écarté du Fanal (ClearOfFanal). */
	BESTSLAYER_API FVector2D SendArrivalFor(const FString& Kind, EBSPvpTeam Target, int32 SendIndex, const FBSDebordementConfig& Cfg, float Half);
	/** Repousse vers le mur un centre d'envoi trop proche du Fanal de Target (portée + anneau + marge). */
	BESTSLAYER_API FVector2D ClearOfFanal(const FVector2D& Ground, EBSPvpTeam Target, const FBSDebordementConfig& Cfg, float Half);
}

/** F-P10 — au plus PerS coups comptés par héros et par seconde glissante sur un Fanal. */
class BESTSLAYER_API FBSFanalHitLimiter
{
public:
	/** Vrai si le coup de l'attaquant Key au temps T (s) compte. */
	bool Admit(int32 Key, float T, int32 PerS);

private:
	struct FAttacker
	{
		int32 Key = 0;
		TArray<float> Times;
	};
	TArray<FAttacker> Attackers;
};
