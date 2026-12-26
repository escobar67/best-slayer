#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSHeroStats.h"
#include "Progression/BSItemCatalog.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuTexts.h"

/**
 * Lignes de stats de la fiche du héros et aperçu « avant → après » des cartes, portés de `src/ui/hud_model.gd`
 * (STAT_ROWS, AUGMENT_ROWS, stat_context, breakdown_lines, item_preview). Logique pure, sans moteur.
 */

/** Nom lisible et rareté d'une source de bonus (« item:<id> », « mutator:<id> », « transfo:<id> »). */
struct FBSRunHudSource
{
	FString Source;
	FString Name;
	/** Rareté de l'objet ; vide pour une transformation ou un mutateur. */
	FString Rarity;
};

/** Une source de bonus d'une stat : « Puissance brute +10 % ». */
struct FBSRunHudStatPart
{
	FString Name;
	FString Text;
	FString Rarity;
	/** Poids dans le total, comparable d'une couche à l'autre (0,1 = 10 % de la base). */
	float Weight = 0.f;
	/** La source aide le héros (une recharge plus courte aide). */
	bool bGood = true;
	/** Gain de niveau, ou perte due aux rendements décroissants : la fiche leur donne leur couleur et leur mot. */
	bool bLevels = false;
	bool bSoftCap = false;
};

/** Famille d'une ligne : la fiche range l'attaque et le kit à gauche, le reste à droite. */
enum class EBSRunHudStatGroup : uint8 { Attack, Kit, Defense, Utility };

struct FBSRunHudStatRow
{
	FString Key;
	FString Label;
	FString Value;
	/** Précision après la valeur (« −23 % dégâts physiques »). */
	FString Note;
	EBSRunHudStatGroup Group = EBSRunHudStatGroup::Attack;
	/** Modifiée depuis le début de la partie. */
	bool bChanged = false;
	/** Le changement aide le héros. */
	bool bBetter = true;
	/** La stat ne peut plus monter. */
	bool bAtCap = false;
	/** Sources, de la plus forte à la plus faible. */
	TArray<FBSRunHudStatPart> Parts;
};

/** Ce qu'une carte change : « Dégâts  ×1,20 → ×1,40 ». */
struct FBSRunHudPreview
{
	FString Label;
	FString Before;
	FString After;
	bool bBetter = true;
	/** Déjà au plafond : la carte n'apporte rien sur cette stat. */
	bool bSame = false;
	/** Bonus déjà nombreux sur cette stat : la carte donne moins que ce qu'elle annonce. */
	bool bReduced = false;
};

/** Nombres à la française (hud_model.gd > format_value). */
namespace BSRunHudFormat
{
	/** « 1,20 » ; bTrim retire les zéros inutiles (« 1,2 »). Le signe moins est typographique. */
	BESTSLAYER_API FString Decimal(double Value, int32 Digits, bool bTrim = false);
	/** Formats de hud_model.gd : mult, pct, int, num, armor, s, m, m/s, PV, pts. */
	BESTSLAYER_API FString Stat(const FString& Format, double Value);
	/** Un bonus : « +10 % », « ×1,50 », « +20 », « +2 m ». */
	BESTSLAYER_API FString Modifier(EBSStatLayer Layer, double Value, const FString& Format);
	/** Texte d'objet prêt à composer : « % » jamais seul en début de ligne, vrai signe moins devant un nombre. */
	BESTSLAYER_API FString Clean(const FString& Text);
	/** Remplace « {nom} » par sa valeur ; Pairs : nom, valeur, nom, valeur… (clés hud.ally.* de fr.po). */
	BESTSLAYER_API FString Named(const FString& Template, const TArray<FString>& Pairs);
}

namespace BSRunHudArt
{
	/** Emblème peint d'un objet (`assets/ui/cards/card_art.json`) : chemin relatif à assets/ui, jamais vide. */
	BESTSLAYER_API FString Emblem(const FBSFlatJson& CardArt, const FBSItemDef& Item);
	/** Pour quoi les images sont lues d'avance. */
	enum class EFor : uint8
	{
		/** Tout ce que la table connaît, mutateurs compris. */
		All,
		/** Une partie : ses objets (Loot), les pièces du héros joué ; les mutateurs actifs s'ajoutent à part. */
		Run,
		/** Un duel : les objets du PvP en plus, sans mutateur. */
		Duel,
	};
	/**
	 * Les emblèmes à lire avant la première offre : un objet ajouté y entre seul. Loot : images que les objets portent
	 * eux-mêmes, et tri du mode. Hero : laisse les cartes réservées aux autres héros ; vide : tous.
	 */
	BESTSLAYER_API TArray<FString> AllEmblems(const FBSFlatJson& CardArt, const FBSFlatJson* Loot = nullptr, EFor For = EFor::All, const FString& Hero = FString());
}

/** Les stats d'un héros, lues avec ses vraies mesures (« 7,70 m/s » plutôt que « ×1,10 »). */
class BESTSLAYER_API FBSRunHudStatBook
{
public:
	/** HeroJson : heroes/<id>.json aplati ; PickupBaseM : rayon de ramassage sans bonus. */
	void Load(const FString& InHeroId, const FBSFlatJson& HeroJson, const FBSFlatJson& StatsJson, float PickupBaseM, const FBSMenuTexts& Texts);
	const FString& HeroId() const { return Hero; }

	/**
	 * Copie des stats avec les valeurs de départ du héros (PV, armure, critique, résistance au recul). La progression garde
	 * pour certains héros un bloc de stats neuf, où tout le monde commence à 100 PV : la fiche doit montrer les vrais PV.
	 */
	FBSHeroStats Seated(const FBSHeroStats& Stats) const;

	/** Toutes les lignes connues du héros, dans l'ordre de la fiche. Twins : Boomerang Jumeau portés, une lame de plus chacun sans passer par une stat. */
	TArray<FBSRunHudStatRow> Rows(const FBSHeroStats& Stats, const TArray<FBSRunHudSource>& Names, int32 Twins = 0) const;
	/** Ce que prendre Item change, sans toucher au héros. */
	TArray<FBSRunHudPreview> Preview(const FBSHeroStats& Stats, const FBSFlatJson& StatsJson, const FBSItemDef& Item, int32 Twins = 0) const;

private:
	struct FMeasure
	{
		FString Key;
		double Scale = 1.0;
		double Offset = 0.0;
		FString Unit;
		double Floor = -1.0e30;
	};
	struct FStart
	{
		FString Key;
		float Catalog = 0.f;
		float Value = 0.f;
	};
	FString Text(const FString& Key, const FString& Format, double Value) const;
	float ArmorPower(const FBSHeroStats& Stats) const;

	FString Hero;
	TArray<FMeasure> Measures;
	TArray<FStart> Starts;
	/** Libellés déjà traduits, dans l'ordre de la table des lignes. */
	TArray<FString> Labels;
	/** Acier résonant (Brèche) : dégâts gagnés par point d'armure ; 0 pour les autres. */
	float PowerPerPoint = 0.f;
	float PowerCap = 0.f;
	float PowerBaseArmor = 0.f;
	FString PowerLabel;
	FString SoftCapLabel;
	FString GuardLabel;
};
