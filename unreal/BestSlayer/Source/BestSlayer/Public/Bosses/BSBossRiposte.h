#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

class FBSBossAttackSelector;

/**
 * Ripostes des boss (réglages Unreal, bosses.json > <boss> > attacks > <attaque> > riposte, strikes ; contact) : ce que
 * chaque boss répond au joueur collé à sa jambe ou passé dans son dos. Logique pure, en cm et en secondes de pas fixe.
 *
 * Une riposte est une suite de coups au sol décrits en données. Chaque coup a sa zone exacte, annoncée au moins
 * MinTelegraph s avant de frapper. La même suite sert à la mémoire du sol (rigoles du Contremaître, écho de l'Astrarique).
 */

/** Quand une attaque de bosses.json sort. */
enum class EBSBossRiposte : uint8
{
	/** Attaque ordinaire : tirage par distance. */
	None = 0,
	/** Riposte au contact : un héros est collé au corps. */
	Contact = 1,
	/** Riposte dans le dos : un héros proche est derrière lui. */
	Rear = 2,
	/** Jamais tirée : lancée seulement par un enchaînement ou par le script du boss. */
	Scripted = 3
};

/** Un coup d'une suite : zone au sol placée par rapport au corps, et son instant. */
struct BESTSLAYER_API FBSBossStrike
{
	enum class EShape : uint8 { Disc = 0, Corridor = 1, Annulus = 2 };
	EShape Shape = EShape::Disc;
	/** Centre du disque, de la couronne, ou milieu du bord de départ du couloir (cm, au sol). */
	FVector Center = FVector::ZeroVector;
	FVector Dir = FVector(1.f, 0.f, 0.f);
	/** Disque : rayon. Couloir : longueur. Couronne : rayon intérieur. */
	float SizeA = 0.f;
	/** Couloir : largeur. Couronne : rayon extérieur. */
	float SizeB = 0.f;
	/** Instant du coup après la fin de la préparation (s), et durée de son annonce (s). */
	float At = 0.f;
	float Warn = 0.f;
	/** Ne laisse rien au sol (« clean » : 1), quand l'attaque laisse des flaques. */
	bool bClean = false;

	/** Même test que les coups du jeu : le disque et la couronne comptent le rayon du héros, le couloir son centre. */
	bool Hits(const FVector& Hero, float HeroRadiusCm) const;
};

/** Une suite de coups en cours. Horloge 0 = début de l'annonce ; LeadS = fin de la préparation. */
class BESTSLAYER_API FBSBossBarrage
{
public:
	enum class EStep : uint8 { Hidden, Shown, Done };

	FName Attack;
	/** Suite de l'attaque en cours (le boss attend sa fin) ; faux = mémoire du sol, qui vit seule. */
	bool bScripted = true;
	TArray<FBSBossStrike> Strikes;
	/** Id de la zone au sol de chaque coup, 0 hors annonce. */
	TArray<int32> ZoneIds;

	FBSBossBarrage() = default;
	FBSBossBarrage(FName InAttack, const TArray<FBSBossStrike>& InStrikes, float LeadS, float MinTelegraphS, bool bInScripted);

	/** Avance d'un pas ; indices des coups à annoncer et de ceux qui frappent, dans l'ordre des données. */
	void Advance(float Dt, TArray<int32>& OutShown, TArray<int32>& OutLanded);
	/** Remplissage du télégraphe du coup (0..1) : 1 à l'instant où il frappe. */
	float Progress(int32 Index) const;
	/** Durée d'annonce réelle (s) du coup. */
	float WarnedFor(int32 Index) const { return LandAt[Index] - ShowAt[Index]; }
	bool IsDone() const;

private:
	float Clock = 0.f;
	TArray<float> ShowAt;
	TArray<float> LandAt;
	TArray<EStep> Steps;
};

namespace BSBossRiposteRules
{
	BESTSLAYER_API EBSBossRiposte KindOf(const FBSBossAttackData& Attack);
	/**
	 * Coups d'une attaque : strikes.1, strikes.2… (shape 0 disque, 1 couloir, 2 couronne ; angle_deg autour de Facing,
	 * sens horaire ; offset, size, width en m ; at, warn en s). S'arrête au premier numéro absent.
	 */
	BESTSLAYER_API TArray<FBSBossStrike> Read(const FBSBossAttackData& Attack, const FVector& Origin, const FVector& Facing);
	/**
	 * Prochaine attaque. bOut (patience à bout) : seulement une riposte, si une est prête et que sa place est prise
	 * (MayRiposte), à défaut une attaque qui menace de près (sans « far ») ; sinon le tirage habituel, où les ripostes comptent parmi les autres quand un héros y est exposé.
	 * Sans riposte dans les données : même tirage qu'avant, au même coût de hasard.
	 */
	BESTSLAYER_API FName Pick(FBSBossAttackSelector& Selector, FRandomStream& Rng, int32 Phase, float DistM, const TMap<FName, FBSBossAttackData>& Attacks,
		bool bOut, TFunctionRef<bool(FName)> CanUse, TFunctionRef<bool(EBSBossRiposte)> MayRiposte, TFunctionRef<float(FName)> WeightMult);
	/**
	 * Suite d'un enchaînement (chain_to) : Next, si sa place est prise. Une riposte dorsale sans personne derrière laisse la
	 * place à celle de contact ; une riposte de contact sans personne au contact, à rien (NAME_None).
	 */
	BESTSLAYER_API FName ChainTo(const TMap<FName, FBSBossAttackData>& Attacks, FName Next, TFunctionRef<bool(EBSBossRiposte)> MayRiposte);
	/** Rang du héros le plus proche dont le bord (Radii) est à ReachCm au plus de Boss ; -1 : aucun au contact. */
	BESTSLAYER_API int32 NearestWithin(const TArray<FVector>& Heroes, const TArray<float>& Radii, const FVector& Boss, float ReachCm);
	/** Recharge des ripostes (contact et dos) × Mult : difficulté. Les autres attaques ne changent pas. */
	BESTSLAYER_API void ScaleCooldowns(TMap<FName, FBSBossAttackData>& Attacks, float Mult);
	/** Récupération après chaque attaque × Mult, ouvertures comprises (exhausted, exposed, echo_recover, stuck) : difficulté. */
	BESTSLAYER_API void ScaleRecovery(TMap<FName, FBSBossAttackData>& Attacks, float Mult);
	/** Un seul coup ne prend jamais plus de Share des PV max du héros (0 : pas de plafond) : pas de mort sans erreur de plus. */
	BESTSLAYER_API float Capped(float Damage, float HeroMaxHealth, float Share);
	/** Coup lourd d'un héros : son étiquette remplit la jauge de déséquilibre d'au moins HeavyGain (finisher, remparts…). */
	BESTSLAYER_API int32 CutWorth(float StaggerGain, float HeavyGain, int32 Needed);
	/** Vecteur au sol tourné de Deg (sens horaire vu de dessus, comme le lacet d'Unreal). */
	BESTSLAYER_API FVector Turned(const FVector& Dir, float Deg);
	/** Un héros est-il derrière lui, à ReachCm au plus : angle avec Facing au-delà de RearDeg. */
	BESTSLAYER_API bool IsBehind(const FVector& Hero, const FVector& Boss, const FVector& Facing, float RearDeg, float ReachCm);
}

/**
 * Patience du boss (bosses.json > contact). Coller le boss la vide ; s'écarter la rend, à la même vitesse. À bout, sa
 * prochaine attaque est une riposte si une est prête. Éteint tant que gap ou patience manque.
 */
struct BESTSLAYER_API FBSBossPatience
{
	float GapM = 0.f;
	float PatienceS = 0.f;
	float RearDeg = 110.f;
	float RearReachM = 6.f;

	void Load(const TMap<FName, float>& Contact, float Mult);
	bool IsOn() const { return GapM > 0.f && PatienceS > 0.f; }
	void Tick(bool bHugged, float Dt);
	bool IsOut() const { return IsOn() && Worn >= PatienceS; }
	void Reset() { Worn = 0.f; }
	float GetWorn() const { return Worn; }

private:
	float Worn = 0.f;
};

/**
 * Tenaille (coop) : deux héros DIFFÉRENTS frappent le boss depuis deux côtés opposés en moins de WindowS. Toujours un
 * bonus : seul, ou avec un allié à terre, le combat reste entier.
 */
struct BESTSLAYER_API FBSBossPincer
{
	float WindowS = 0.f;
	float MinAngleDeg = 120.f;
	float CooldownS = 0.f;

	void Tick(float Dt);
	/** Coup du héros Hero venu de From ; vrai quand la tenaille se referme. */
	bool Hit(int32 Hero, const FVector& Boss, const FVector& From);

private:
	float Now = 0.f;
	float Ready = 0.f;
	int32 LastHero = -1;
	FVector LastWay = FVector::ZeroVector;
	float LastAt = -1000.f;
};
