#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSBestiaryBrains.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSEnemySpecialBrains.h"
#include "Enemies/BSLateAttack.h"
#include "Hero/Common/BSFlatJson.h"

class FBSGameRng;

/**
 * Élites en logique pure (elite_rules.gd, enemy_base.gd > _make_elite, _apply_affix, on_attack_performed, _die ; hazard.gd ;
 * GDD IA ennemie R8, F3). Toutes les valeurs viennent de enemies.json > elite et types.<id>.elite_mods.
 *
 * PV × 5, dégâts × 1,5, XP × 8, résistance au recul d'au moins 0,7, taille × 1,6, et un affixe exactement (un second à trois
 * héros ou plus) : Rapide, Blindé, Incendiaire (flaque de feu à chaque attaque), Instable (éclat de foudre à la mort).
 * Réglages d'Unreal : Permutant (échange sa place), Rémanent (le sol refrappe), Parasite (un voisin encaisse), Galvanisant (ses
 * voisins ne bronchent plus).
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
	/** Types qui ne portent pas un affixe : « affixe/type » (elite.affixes.<id>.not_for). */
	TArray<FString> Barred;
	double FastSpeedMult = 1.35;
	double FastPrepMult = 0.85;
	double ArmorBonus = 50.0;
	FBSEliteZoneSpec Pool;
	FBSEliteZoneSpec Burst;

	/** Permutant : tant de coups en SwapWindow s, et il échange sa place avec l'allié le plus loin à moins de SwapRange m. */
	int32 SwapHits = 4;
	double SwapWindow = 2.5;
	double SwapCooldown = 5.0;
	double SwapRange = 10.0;
	/** Rémanent : là où il a frappé, le sol frappe encore après EchoDelay s, sur une bande (m). */
	double EchoLength = 5.0;
	double EchoWidth = 1.4;
	double EchoDelay = 0.9;
	double EchoDamage = 14.0;
	double EchoKnockback = 4.0;
	FString EchoDamageType;
	/** Parasite : part des coups reçus que prend son voisin le plus proche, à moins de LeechRange m. */
	double LeechShare = 0.6;
	double LeechRange = 4.5;
	/** Galvanisant : ses voisins à moins de BraceRange m ne bronchent plus. */
	double BraceRange = 6.0;

	bool Has(const FString& Id) const { return Ids.Contains(Id); }
	FString LabelOf(const FString& Id) const;
	bool Fits(const FString& Id, const FString& TypeId) const { return !Barred.Contains(Id + TEXT("/") + TypeId); }
	/** Id s'il va à ce type, sinon le suivant de la liste qui lui va et n'est pas Taken ; sans tirage, donc le même partout. */
	FString FitFor(const FString& Id, const FString& TypeId, const FString& Taken) const;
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
	/** Taille du corps (types.<id>.elite_mods.body_scale) ; 0 : celle de tous les Élites. Un type déjà grand grandit moins : il ne
	 *  dépasse pas un boss. Les portées d'attaque suivent toujours FBSEliteTables::Scale. */
	double BodyScale = 0.0;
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
	/** Taille du corps, donc du modèle et de la capsule qu'on frappe, pour ces modificateurs. */
	double BodyScaleOf(const FBSEliteTypeMods& M) const { return M.BodyScale > 0.0 ? M.BodyScale : Scale; }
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
	BESTSLAYER_API extern const TCHAR* const Swapping;
	BESTSLAYER_API extern const TCHAR* const Echoing;
	BESTSLAYER_API extern const TCHAR* const Leeching;
	BESTSLAYER_API extern const TCHAR* const Bracing;

	/** Un voisin d'Élite, distance au sol (m). */
	struct FNear
	{
		double DistM = 0.0;
		/** Peut servir : vivant, touchable, pas un Élite. */
		bool bFit = false;
	};
	/** Permutant : le voisin le plus loin dans RangeM ; -1 si aucun. */
	BESTSLAYER_API int32 Farthest(const TArray<FNear>& Around, double RangeM);
	/** Permutant : le plus loin dont l'échange a la place, HasRoom(rang) ; -1 si aucun. */
	template <typename FRoom>
	int32 FarthestWithRoom(TArray<FNear> Around, double RangeM, FRoom&& HasRoom)
	{
		int32 Pick = Farthest(Around, RangeM);
		while (Pick >= 0 && !HasRoom(Pick))
		{
			Around[Pick].bFit = false;
			Pick = Farthest(Around, RangeM);
		}
		return Pick;
	}
	/** Parasite : le voisin le plus proche dans RangeM ; -1 si aucun. */
	BESTSLAYER_API int32 Nearest(const TArray<FNear>& Around, double RangeM);

	/**
	 * Un affixe exactement : celui donné par les vagues s'il est connu, sinon un tirage uniforme dans « spawns » (Spawns nul :
	 * aucun). Le second est gardé s'il est connu et différent du premier. Un affixe interdit à TypeId cède la place au suivant.
	 */
	BESTSLAYER_API FBSEliteAffixPair ResolveAffixes(const FString& Affix, const FString& Affix2, const FBSEliteAffixes& Known, FBSGameRng* Spawns,
		const FString& TypeId = FString());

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
	BESTSLAYER_API void Tune(FBSArpenteurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSBourdonTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	BESTSLAYER_API void Tune(FBSGlaneurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);
	/** Deuxième attaque : même préparation, même carrure que la première. Le couloir de l'étau garde sa largeur sûre. */
	BESTSLAYER_API void Tune(FBSLateTuning& Late, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T);

	/** Rémanent : l'entaille autour de At, posée au sol (GroundZ, cm) même si l'Élite a frappé en volant. */
	BESTSLAYER_API FBSAttackZone EchoZone(const FBSEliteAffixes& A, const FVector& At, double GroundZ, const FVector& Dir);

	/** Zone d'affixe à la montée des dégâts de la vague (sans le × 1,5 de l'Élite, comme Godot). */
	BESTSLAYER_API FBSEliteZoneSpec AtWave(const FBSEliteZoneSpec& Zone, double WaveDamageScale);
}

/** Coups reçus par un Permutant : vrai au coup qui le fait partir. */
class BESTSLAYER_API FBSEliteSwapCount
{
public:
	bool Hit(const FBSEliteAffixes& T, double Now);
	/** Personne avec qui changer : il réessaie au coup suivant. */
	void Refund() { ReadyAt = 0.0; }

private:
	TArray<double> Hits;
	double ReadyAt = 0.0;
};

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
