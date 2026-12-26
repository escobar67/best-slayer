#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSEnemySpecialBrains.h"

/**
 * Deuxième attaque des ennemis, apprise à une vague donnée. Logique pure, commune à tous les types : le cerveau du type ne la
 * connaît pas. Réglages : enemies.json > types > <id> > late_attack (fichier reglages/) ; sans ce bloc, elle n'existe pas.
 *
 * Ajouter une attaque : une valeur de EBSLateKind, ses zones dans BSLateRules::Zones, LateKind dans le constructeur de
 * l'acteur, un bloc late_attack. Annonce au sol, coup, couvert, coop et phases suivent seuls ; PerformLate et ShowLateRelease
 * se redéfinissent seulement si le coup n'est pas « blesser ceux qui sont dans la zone ».
 * Unités : cm, cm/s, s.
 */
enum class EBSLateKind : uint8
{
	None,
	/** Faucheur : longue fauche en croissant. Collé à lui, on ne risque rien : il faut entrer, pas reculer. */
	LongReap,
	/** Tireur : une orbe dépasse le héros, s'arrête dans son dos, vise, puis revient. */
	GuardOrb,
	/** Pétard : le feu court en croix ; l'abri est sur les diagonales. */
	FourFuses,
	/** Fissureur : deux fissures parallèles enferment le héros dans un couloir tourné vers un allié. */
	Vise,
	/** Tank : le sol penche vers lui, il ramène ceux qui restent dans l'axe. */
	Recall,
	/** Volant : un coup d'aile repousse les héros et lance les Pétards allumés. */
	Gust,
	/** Soigneur : un fil tendu vers un allié, qui balaie l'arène avec lui. */
	PearlWire
};

/** Forme exacte d'un coup au sol : ce qui est dessiné est ce qui blesse. On y est par les pieds. */
struct BESTSLAYER_API FBSAttackZone
{
	/** Lane : corps balayé en ligne, un couloir aux bouts ronds (NearCm et FarCm sont les pointes). */
	enum class EShape : uint8 { Strip, Arc, Lane };

	EShape Shape = EShape::Strip;
	/** Au sol. */
	FVector Origin = FVector::ZeroVector;
	/** À plat, normé. */
	FVector Dir = FVector(1, 0, 0);
	/** Le long de Dir (couloir) ou en rayon (croissant). */
	float NearCm = 0.f;
	float FarCm = 0.f;
	float HalfWidthCm = 0.f;
	float HalfAngleDeg = 0.f;

	static FBSAttackZone Strip(const FVector& Origin, const FVector& Dir, float NearCm, float FarCm, float HalfWidthCm);
	static FBSAttackZone Lane(const FVector& Origin, const FVector& Dir, float NearCm, float FarCm, float RadiusCm);
	static FBSAttackZone Arc(const FVector& Origin, const FVector& Dir, float NearCm, float FarCm, float HalfAngleDeg);

	bool Contains(const FVector& Feet) const;
	FVector Middle() const { return Origin + Dir * static_cast<double>((NearCm + FarCm) * 0.5f); }
	/** Rayon qui couvre toute la zone autour de Middle. */
	float ReachCm() const;
	/** Distance à plat (cm) d'un point à la zone ; 0 dedans. */
	float GapCm(const FVector& Point) const;
	/** Distance à la plus proche de ces zones ; NoGap s'il n'y en a aucune. */
	static float GapTo(const TArray<FBSAttackZone>& Zones, const FVector& Point);
	static constexpr float NoGap = 1.0e6f;
};

/** Un allié possible (fil du Soigneur, axe du Fissureur). */
struct BESTSLAYER_API FBSLateAlly
{
	int32 Index = 0;
	FVector Feet = FVector::ZeroVector;
	/** Frappe de loin en ligne (Tank, Tireur) : le Fissureur ouvre son couloir vers lui. */
	bool bShooter = false;
	bool bFlying = false;
};

struct BESTSLAYER_API FBSLateTuning
{
	EBSLateKind Kind = EBSLateKind::None;
	/** Vague à partir de laquelle le type la connaît ; 0 : jamais. */
	int32 Wave = 0;
	/** Part des ennemis de ce type qui l'ont apprise, tirée à l'apparition. */
	float Chance = 1.f;
	float Cooldown = 8.f;
	float CooldownJitter = 0.25f;
	float FirstDelayMin = 1.f;
	float FirstDelayMax = 4.f;
	/** Distance au héros, au sol. */
	float RangeMin = 0.f;
	float RangeMax = 800.f;
	float Windup = 0.8f;
	/** Part de la préparation pendant laquelle il tourne encore avec le héros. */
	float LockShare = 0.55f;
	float Active = 0.15f;
	float Recover = 0.7f;
	float DamageMult = 1.f;
	/** Dégâts propres, à la place de ceux du type × DamageMult (le Soigneur n'en a pas) ; 0 : ceux du type. */
	float OwnDamage = 0.f;
	/** Recul en m/s, comme les JSON. */
	float KnockbackMS = 6.f;
	float Near = 0.f;
	float Far = 400.f;
	float HalfWidth = 60.f;
	float HalfAngle = 45.f;
	/** Fissureur : de l'axe au milieu de chaque fissure. Tireur : distance où l'orbe s'arrête derrière le héros. */
	float Gap = 0.f;
	/** Tireur : arrêt en l'air, vitesse du retour. */
	float HoldS = 0.9f;
	float ReturnSpeed = 1300.f;
	/** Soigneur : le fil casse au-delà ; temps entre deux brûlures d'un même héros. */
	float SnapLength = 1300.f;
	float RehitS = 0.8f;
	/** Volant : élan donné aux Pétards allumés (m/s). */
	float AllyPushMS = 0.f;
	/** Mèche restante sous laquelle il ne le pousse plus, et temps où le Pétard doit être arrêté avant d'exploser (s). */
	float AllyFuseMin = 0.f;
	float AllySettleS = 0.f;

	template <typename FGetter>
	static FBSLateTuning FromData(EBSLateKind Kind, FGetter&& Get)
	{
		FBSLateTuning T;
		T.Kind = Kind;
		T.Wave = FMath::RoundToInt(Get(TEXT("late_attack.wave"), 0.f));
		T.Chance = Get(TEXT("late_attack.chance"), 1.f);
		T.Cooldown = Get(TEXT("late_attack.cooldown"), 8.f);
		T.CooldownJitter = Get(TEXT("late_attack.cooldown_jitter"), 0.25f);
		T.FirstDelayMin = Get(TEXT("late_attack.first_delay_0"), 1.f);
		T.FirstDelayMax = Get(TEXT("late_attack.first_delay_1"), 4.f);
		T.RangeMin = Get(TEXT("late_attack.range_0"), 0.f) * 100.f;
		T.RangeMax = Get(TEXT("late_attack.range_1"), 8.f) * 100.f;
		T.Windup = Get(TEXT("late_attack.windup"), 0.8f);
		T.LockShare = Get(TEXT("late_attack.lock_share"), 0.55f);
		T.Active = Get(TEXT("late_attack.active"), 0.15f);
		T.Recover = Get(TEXT("late_attack.recover"), 0.7f);
		T.DamageMult = Get(TEXT("late_attack.damage_mult"), 1.f);
		T.OwnDamage = Get(TEXT("late_attack.damage"), 0.f);
		T.KnockbackMS = Get(TEXT("late_attack.knockback"), 6.f);
		T.Near = Get(TEXT("late_attack.near"), 0.f) * 100.f;
		T.Far = Get(TEXT("late_attack.far"), 4.f) * 100.f;
		T.HalfWidth = Get(TEXT("late_attack.width"), 1.2f) * 50.f;
		T.HalfAngle = Get(TEXT("late_attack.half_angle"), 45.f);
		T.Gap = Get(TEXT("late_attack.gap"), 0.f) * 100.f;
		T.HoldS = Get(TEXT("late_attack.hold"), 0.9f);
		T.ReturnSpeed = Get(TEXT("late_attack.return_speed"), 13.f) * 100.f;
		T.SnapLength = Get(TEXT("late_attack.snap_length"), 13.f) * 100.f;
		T.RehitS = Get(TEXT("late_attack.rehit"), 0.8f);
		T.AllyPushMS = Get(TEXT("late_attack.ally_push"), 0.f);
		T.AllyFuseMin = Get(TEXT("late_attack.ally_fuse_min"), 0.f);
		T.AllySettleS = Get(TEXT("late_attack.ally_settle"), 0.f);
		return T;
	}
};

namespace BSLateRules
{
	/** Zones d'une attaque partie de Origin vers Dir. PearlWire : Reach = longueur du fil. Vides pour l'orbe, visible en vol. */
	BESTSLAYER_API TArray<FBSAttackZone> Zones(const FBSLateTuning& T, const FVector& Origin, const FVector& Dir, float ReachCm = 0.f);

	/**
	 * Zones annoncées et frappées autour du corps qui attaque. Vides pour l'orbe et pour l'étau : l'étau s'ouvre ailleurs, ses
	 * fissures s'annoncent elles-mêmes là où elles sont posées (ViseJaws).
	 */
	BESTSLAYER_API TArray<FBSAttackZone> BodyZones(const FBSLateTuning& T, const FVector& Origin, const FVector& Dir, float ReachCm = 0.f);

	/** Fissureur : les deux fissures, figées à l'ouverture. Leur annonce, leur coup et l'écran de l'invité lisent le même objet. */
	BESTSLAYER_API TArray<FBSFissure> ViseJaws(const FBSLateTuning& T, const FBSFissureurTuning& Ground, const FVector& Self, const FVector& Hero,
		const TArray<FBSLateAlly>& Allies);

	/** Fissureur : départ du couloir et axe. L'allié qui frappe en ligne le plus proche du héros donne l'axe ; sinon le Fissureur. */
	BESTSLAYER_API void ViseAxis(const FBSLateTuning& T, const FVector& Self, const FVector& Hero, const TArray<FBSLateAlly>& Allies, FVector& OutOrigin, FVector& OutDir);

	/** Soigneur : l'allié dont le fil passe le plus près du héros ; -1 si aucun n'est à bonne distance. */
	BESTSLAYER_API int32 WireAlly(const FBSLateTuning& T, const FVector& Self, const FVector& Hero, const TArray<FBSLateAlly>& Allies);

	/**
	 * Coup d'aile : élan (m/s) donné à un Pétard dont la mèche a encore FuseLeftS ; négatif : pas allumée. DecayMS2 : freinage
	 * d'un corps poussé. Il s'arrête avant d'exploser : on a le temps de lire où.
	 */
	BESTSLAYER_API float GustPushMS(const FBSLateTuning& T, float FuseLeftS, float DecayMS2);

	/** Distance au sol d'un point au segment A-B. */
	BESTSLAYER_API double GapToSegment(const FVector& P, const FVector& A, const FVector& B);
}

/** Dangers annoncés par un ennemi, pour que l'ambiance baisse autour d'eux (ABSEnemyBase::DangerZones). Une fonction par forme. */
namespace BSDangerRules
{
	/** De l'annonce au coup ; ensuite le joueur n'a plus rien à fuir. */
	inline bool IsLive(EBSEnemyPhase Phase) { return Phase == EBSEnemyPhase::Windup || Phase == EBSEnemyPhase::Active; }
	/** Fissure ouverte, annoncée ou encore brûlante. */
	BESTSLAYER_API FBSAttackZone OfFissure(const FBSFissure& Fissure);
	/** Rayon et taille du corps d'un héros : un coup balayé le touche dès qu'il frôle ce corps, pas seulement ses pieds. */
	constexpr float HeroRadiusCm = 40.f;
	constexpr float HeroTallCm = 180.f;
	/** Piqué : tout endroit où un héros debout est touché, bouts ronds compris. */
	BESTSLAYER_API FBSAttackZone OfDive(const FVector& From, const FVector& Aim, const FBSVolantTuning& T);
	/** Rayon de la sphère balayée par le bond du Faucheur : une marge sous hit_radius, le corps du héros compte en plus. */
	inline float LungeSweepCm(const FBSFaucheurTuning& T) { return FMath::Max(T.HitRadius - 40.f, 30.f); }
	/** Bond du Faucheur parti de Feet : tout endroit où un héros est touché, bouts ronds compris. */
	BESTSLAYER_API FBSAttackZone OfLunge(const FVector& Feet, const FVector& Dir, const FBSFaucheurTuning& T);
	/** Mèche allumée : toute la boule de feu. */
	BESTSLAYER_API FBSAttackZone OfBlast(const FVector& Feet, float RadiusCm);
}

/** Déroulé d'une deuxième attaque : attente, préparation qui se fige, coup, récupération. */
class BESTSLAYER_API FBSLateAttack
{
public:
	FBSLateTuning T;

	/** À l'apparition. Ne tire au sort que si l'attaque existe à cette vague : sans elle, le flux d'IA ne change pas. */
	void Arm(int32 Wave, IBSEnemyDice& Dice);
	bool IsArmed() const { return bArmed; }
	/** Entre sa préparation et la fin de sa récupération. */
	bool IsRunning() const { return bRunning; }
	/** Orientation figée : la zone ne bouge plus. */
	bool IsLocked() const { return bLocked; }
	/** L'axe vient de se figer à ce pas. */
	bool JustLocked() const { return bJustLocked; }
	/** Vrai si l'attaque peut partir à ce pas (portée, répit, pas de décision) : l'acteur cherche alors un allié. */
	bool WantsNow(const FBSEnemySense& Sense) const;

	/**
	 * Un pas, avant le cerveau du type. Vrai : cette attaque conduit l'ennemi ce pas, l'intention est dans Out.
	 * bAllowed : l'acteur a ce qu'il faut (allié pour le fil, héros à terre…).
	 */
	bool Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice, bool bAllowed, FBSEnemyIntent& Out);

	/** Le fil a cassé : la phase active s'arrête. */
	void CutShort() { bCut = true; }
	float CurrentWindup() const { return Windup; }
	float GetCooldownLeft() const { return CooldownLeft; }

private:
	bool bArmed = false;
	bool bRunning = false;
	bool bLocked = false;
	bool bJustLocked = false;
	bool bCut = false;
	float CooldownLeft = 0.f;
	float Windup = 0.8f;
};
