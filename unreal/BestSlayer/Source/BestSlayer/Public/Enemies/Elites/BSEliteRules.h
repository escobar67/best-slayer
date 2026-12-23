#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSEnemySpecialBrains.h"
#include "Hero/Common/BSFlatJson.h"

class FBSGameRng;

/**
 * Élites en logique pure (elite_rules.gd, enemy_base.gd > _make_elite, _apply_affix, on_attack_performed, _die ; hazard.gd ;
 * GDD IA ennemie R8, F3). Toutes les valeurs viennent de enemies.json > elite et types.<id>.elite_mods.
 *
 * PV × 5, dégâts × 1,5, XP × 8, résistance au recul d'au moins 0,7, taille × 1,6, et un affixe exactement (un second à trois
 * héros ou plus) : Rapide, Blindé, Incendiaire (flaque de feu à chaque attaque), Instable (éclat de foudre à la mort).
 * Unités : mètres et secondes, sauf les réglages des cerveaux (cm, comme BSEnemyBrains.h).
 */

/** Zone au sol d'un affixe : alerte, puis soit un éclat unique (Burst > 0), soit une flaque qui brûle Duration s. */
struct BESTSLAYER_API FBSEliteZoneSpec
{
	/** m */
	double Radius = 1.5;
	double Warn = 0.3;
	double Duration = 0.0;
	/** Dégâts par seconde de la flaque, versés tous les Tick s. */
	double Dps = 0.0;
	double Tick = 0.5;
	/** Dégâts de l'éclat unique ; 0 : flaque. */
	double Burst = 0.0;
	/** Recul de l'éclat (m/s). */
	double Knockback = 0.0;
	/** « feu » ou « foudre » : type de dégât, et couleur de la zone. */
	FString DamageType;

	bool IsBurst() const { return Burst > 0.0; }
};

/** Affixes d'Élite lus dans elite.affixes. */
struct BESTSLAYER_API FBSEliteAffixes
{
	/** Identifiants triés, et leurs libellés (même ordre). */
	TArray<FString> Ids;
	TArray<FString> Labels;
	double FastSpeedMult = 1.35;
	double FastPrepMult = 0.85;
	double ArmorBonus = 50.0;
	FBSEliteZoneSpec Pool;
	FBSEliteZoneSpec Burst;

	bool Has(const FString& Id) const { return Ids.Contains(Id); }
	FString LabelOf(const FString& Id) const;
};

/** Modificateurs propres à un type (types.<id>.elite_mods) ; 1 par défaut. */
struct BESTSLAYER_API FBSEliteTypeMods
{
	FString TypeId;
	double WindupMult = 1.0;
	double TriggerRangeMult = 1.0;
	double HitRadiusMult = 1.0;
	double LungeSpeedMult = 1.0;
	double SpeedMult = 1.0;
	double RadiusMult = 1.0;
	/** Fissures plus longues et plus larges (Fissureur), temps au sol (Volant). */
	double LengthMult = 1.0;
	double WidthMult = 1.0;
	double GroundTimeMult = 1.0;
	/** En plus : fissures par plongée (Fissureur), alliés soignés (Soigneur). */
	int32 ZonesBonus = 0;
	int32 TargetsBonus = 0;
};

struct BESTSLAYER_API FBSEliteTables
{
	double HealthMult = 5.0;
	double DamageMult = 1.5;
	int32 XpMult = 8;
	double KnockbackResist = 0.7;
	double Scale = 1.6;
	FBSEliteAffixes Affixes;
	TArray<FBSEliteTypeMods> Mods;

	/** Lit enemies.json aplati ; faux, avec une erreur nommée, si le bloc « elite » ou ses affixes manquent. */
	static bool Build(const FBSFlatJson& Enemies, FBSEliteTables& Out, TArray<FString>& OutErrors);
	/** Modificateurs du type ; tous à 1 s'il n'en a pas. */
	FBSEliteTypeMods ModsOf(const FString& TypeId) const;
};

/** Affixes portés par un Élite, une fois vérifiés. */
struct BESTSLAYER_API FBSEliteAffixPair
{
	FString First;
	FString Second;

	bool Has(const FString& Id) const { return !Id.IsEmpty() && (First == Id || Second == Id); }
};

/** Ce que l'Élite change aux valeurs communes d'un ennemi. */
struct BESTSLAYER_API FBSEliteBody
{
	double Health = 0.0;
	double Damage = 0.0;
	double KnockbackResist = 0.0;
	double Armor = 0.0;
	/** Vitesse de marche (même unité que l'entrée). */
	double Speed = 0.0;
};

namespace BSEliteRules
{
	BESTSLAYER_API extern const TCHAR* const Fast;
	BESTSLAYER_API extern const TCHAR* const Armored;
	BESTSLAYER_API extern const TCHAR* const Burning;
	BESTSLAYER_API extern const TCHAR* const Unstable;

	/**
	 * Un affixe exactement : celui donné par les vagues s'il est connu, sinon un tirage uniforme dans « spawns » (Spawns nul :
	 * aucun). Le second est gardé s'il est connu et différent du premier.
	 */
	BESTSLAYER_API FBSEliteAffixPair ResolveAffixes(const FString& Affix, const FString& Affix2, const FBSEliteAffixes& Known, FBSGameRng* Spawns);

	/** F3 : valeurs de l'Élite à partir de celles du type (vague déjà comprise). */
	BESTSLAYER_API FBSEliteBody ApplyBody(const FBSEliteBody& Base, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);

	/** Facteur des préparations (Rapide : 0,85). Le plancher min_telegraph reste appliqué après, par le cerveau. */
	BESTSLAYER_API double PrepMult(const FBSEliteAffixPair& Worn, const FBSEliteTables& T);

	/** Réglages des cerveaux : modificateurs du type, taille et Rapide. */
	BESTSLAYER_API void Tune(FBSFaucheurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSTankTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSPetardTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSTireurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSFissureurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSSoigneurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSVolantTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);

	/** Zone d'affixe à la montée des dégâts de la vague (sans le × 1,5 de l'Élite, comme Godot). */
	BESTSLAYER_API FBSEliteZoneSpec AtWave(const FBSEliteZoneSpec& Zone, double WaveDamageScale);
}

/** Horloge d'une zone d'affixe (hazard.gd > _physics_process), à pas fixes de 1/60 s. */
class BESTSLAYER_API FBSEliteZoneClock
{
public:
	void Begin(const FBSEliteZoneSpec& InSpec);
	/** Avance d'un pas ; renvoie les dégâts à infliger maintenant (0 : aucun). */
	double Step(double Dt);

	/** Arrêt immédiat, sans dégâts. */
	void Stop() { bDone = true; }

	const FBSEliteZoneSpec& GetSpec() const { return Spec; }
	/** Dans l'alerte : rien ne blesse encore. */
	bool IsWarning() const { return !bDone && Seconds < Spec.Warn; }
	bool IsDone() const { return bDone; }
	/** Remplissage du télégraphe (0 à 1) ; 1 quand la zone blesse. */
	double Progress() const;

private:
	FBSEliteZoneSpec Spec;
	double Seconds = 0.0;
	double TickLeft = 0.0;
	bool bDone = false;
};
