#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Les pièges qu'un boss vaincu laisse dans l'arène. */
enum class EBSArenaTrap : uint8
{
	None,
	/** Marteaux de forge : ils s'abattent en rythme et tournent d'un quart de tour entre deux coups. */
	Hammers,
	/** Fosses d'acide : l'une après l'autre, elles bouillonnent, débordent puis se calment. */
	Pits,
	/** Pylônes : la foudre passe d'un côté du triangle au suivant. */
	Pylons
};

/** Moment du cycle d'un piège. */
enum class EBSTrapPhase : uint8 { Rest, Warn, Live };

/** Où en est un marteau, une fosse ou un côté des pylônes. */
struct BESTSLAYER_API FBSTrapBeat
{
	EBSTrapPhase Phase = EBSTrapPhase::Rest;
	/** Avance dans la phase, 0 à 1. */
	float K = 0.f;
	/** Cycles finis : le quart de tour du marteau, le côté des pylônes. */
	int32 Turn = 0;
};

/** Réglages d'un piège (Data/arena_mue.json > traps > boss). Mètres, secondes, parts de la vie max. */
struct BESTSLAYER_API FBSTrapTuning
{
	EBSArenaTrap Kind = EBSArenaTrap::None;
	/** Boss qui le laisse. */
	FString Boss;
	FString Title;
	FString Line;
	int32 Count = 0;
	double RingM = 0.0, FootM = 0.0, ClearM = 0.0, ArmM = 0.0, RadiusM = 0.0, TurnRad = 0.0;
	double RestS = 0.0, WarnS = 0.0, LiveS = 0.0, TickS = 0.5;
	float Foes = 0.f, Elites = 0.f, Bosses = 0.f, Heroes = 0.f, PushMS = 0.f, StunS = 0.f;

	double PeriodS() const { return RestS + WarnS + LiveS; }
};

/** Un piège posé : ses marteaux, fosses ou pylônes, dans l'ordre. Repère de l'arène (m). */
struct BESTSLAYER_API FBSTrapSet
{
	EBSArenaTrap Kind = EBSArenaTrap::None;
	TArray<FVector2D> Spots;
	/** Sens de départ de chaque marteau (rad). */
	TArray<double> Aims;
	/** Âge (s) : la transformation dure FormS. */
	double Age = 0.0;
};

/** Un coup de piège à cet instant. */
struct BESTSLAYER_API FBSTrapStrike
{
	EBSArenaTrap Kind = EBSArenaTrap::None;
	int32 Set = 0;
	/** Marteau, fosse ou côté qui frappe. */
	int32 Unit = 0;
	/** Cycle du coup : un corps n'est foudroyé qu'une fois par passage. */
	int32 Turn = 0;
	/** De From à To, à RadiusM de large de chaque côté ; un disque si From = To. */
	FVector2D From = FVector2D(0.0, 0.0);
	FVector2D To = FVector2D(0.0, 0.0);
	double RadiusM = 0.0;
	/** Part d'un passage que ce coup représente : la fosse qui déborde mord en plusieurs fois, jamais plus d'un passage en tout. */
	double Part = 1.0;

	/** Un corps de rayon BodyM à Point est touché. */
	bool Hits(const FVector2D& Point, double BodyM) const;
};

/**
 * Prises : les ennemis poussés qu'un piège vient d'achever. Un seul éclat et un seul son toutes les EveryS secondes, au milieu
 * de ceux tombés entre-temps : trois morts d'un coup font un éclat plus fort, pas trois sons.
 */
struct BESTSLAYER_API FBSTrapCatch
{
	/** À partir de ce nombre, l'éclat est celui d'un groupe. */
	static constexpr int32 Group = 3;

	void Note(const FVector& At);
	/** Avance le temps ; vrai quand un éclat part : son milieu, et combien d'ennemis il fête. */
	bool Step(double Dt, double EveryS, FVector& OutAt, int32& OutCount);

private:
	FVector Sum = FVector(0.0, 0.0, 0.0);
	int32 Count = 0;
	double Wait = 0.0;
};

/** Place au sol d'un coup, à montrer (m) : le disque ou le couloir aux bouts ronds où un corps est touché, ni plus ni moins. */
struct BESTSLAYER_API FBSTrapMark
{
	FVector2D Middle = FVector2D(0.0, 0.0);
	FVector2D Dir = FVector2D(1.0, 0.0);
	/** Demi-longueur bouts ronds compris, et demi-largeur ; le rayon pour un disque. */
	double AlongM = 0.0, AcrossM = 0.0;
	bool bLane = false;

	/** Là où Strike touche un corps de rayon BodyM. */
	static FBSTrapMark Of(const FBSTrapStrike& Strike, double BodyM);
};

/** Mise en scène des pièges (arena_mue.json > look). Section absente : couleurs des attaques, rien au repos. */
struct BESTSLAYER_API FBSTrapLook
{
	/** Pierre des pièges, commune aux trois (#RRGGBB) ; vide : la couleur de chaque attaque. */
	FString Mark;
	/** Chaleur de cette pierre : pleine, une teinte pâle vire au blanc. */
	float Glow = 1.f;
	/** Force du repère au repos et du sol qui se fend pendant la sortie, 0 à 1. */
	float RestShare = 0.f, BreakShare = 0.f;
	/** Secousses ressenties : la sortie du sol, puis un coup de marteau tout près (nulle au-delà de HammerFeltM). */
	float RiseShake = 0.54f, HammerShake = 0.f, HammerFeltM = 9.f;
	/** La foudre grésille tant qu'elle blesse, à cet intervalle (s) ; 0 : un seul claquement au départ. */
	float CrackleS = 0.f;
	/** Un éclat de prise au plus dans ce délai (s) : FBSTrapCatch. */
	double CatchS = 0.3;
};

/** Qui reçoit un coup de piège. */
enum class EBSTrapVictim : uint8 { Foe, Elite, Boss, Hero };

/**
 * L'arène se transforme après chaque boss : chaque boss vaincu en milieu de partie y laisse son piège jusqu'à la fin. Les
 * pièges frappent les ennemis bien plus que les héros, et dorment entre les vagues et pendant l'entrée d'un boss.
 * Règles pures : ABSArenaShift les montre et porte les coups. Même graine, même arène : mêmes places.
 */
class BESTSLAYER_API FBSArenaShift
{
public:
	/** Lit les réglages, avec l'aspect propre à l'arène Place (look.places) ; faux si le fichier est vide, éteint ou incomplet : l'arène ne change alors jamais. */
	bool Load(const FBSFlatJson& Json, TArray<FString>& OutErrors, const FString& Place = FString());
	bool IsOn() const { return bOn; }

	/** Réglages du piège de ce boss ; nul s'il n'en laisse pas. */
	const FBSTrapTuning* TuningOf(const FString& Boss) const;
	const FBSTrapTuning* TuningOf(EBSArenaTrap Kind) const;
	const FBSTrapLook& GetLook() const { return Look; }

	/** Point libre de décor. */
	using FFree = TFunction<bool(const FVector2D&)>;
	/**
	 * Pose le piège de ce boss autour du centre, à l'écart des autres pièges et de Busy (événement en cours). Faux s'il n'en
	 * laisse pas, s'il est déjà posé, ou si aucune place ne convient. bFormed : déjà en place (partie reprise).
	 */
	bool Add(const FString& Boss, uint64 Seed, const FFree& Free, const TArray<FVector2D>& Busy, bool bFormed);
	bool Has(EBSArenaTrap Kind) const;

	const TArray<FBSTrapSet>& GetSets() const { return Sets; }
	/** Part de la transformation faite, 0 à 1. */
	float FormK(const FBSTrapSet& Set) const;
	bool IsFormed(const FBSTrapSet& Set) const { return Set.Age >= FormS; }
	/** Un piège est en train de sortir du sol. */
	bool IsForming() const;

	/** Réveille ou endort les pièges ; au réveil, tous repartent du repos. */
	void SetAwake(bool bInAwake);
	bool IsAwake() const { return bAwake; }
	double GetClock() const { return Clock; }
	/** Avance le temps et rend les coups portés pendant ce pas. */
	void Step(double Dt, TArray<FBSTrapStrike>& Out);

	/** Nombre de choses qui frappent : marteaux, fosses, ou côtés entre deux pylônes. */
	int32 UnitsOf(const FBSTrapSet& Set) const;
	/** Moment du cycle d'une unité ; au repos quand les pièges dorment. */
	FBSTrapBeat BeatOf(const FBSTrapSet& Set, int32 Unit) const;
	/** Sens (rad) d'un marteau : il tourne pendant la première moitié du repos. */
	double AimOf(const FBSTrapSet& Set, int32 Unit) const;
	/** Où frappe cette unité au cycle Turn. */
	FBSTrapStrike StrikeOf(const FBSTrapSet& Set, int32 Unit, int32 Turn) const;

	/** Vrai si un piège occupe ce point : rien n'y apparaît. */
	bool Covers(const FVector2D& Point) const;
	/** Vrai si un piège peut frapper ici, un jour ou l'autre : ni événement, ni portail, ni retour d'un héros à cet endroit. */
	bool Reaches(const FVector2D& Point, double MarginM) const;
	/** Le point le plus proche où un corps de rayon BodyM tient à côté des marteaux et des pylônes (les fosses se traversent). */
	FVector2D Clear(const FVector2D& Point, double BodyM) const;
	/** Vie retirée à un corps qui a MaxHealth. bPushed : un héros vient de le pousser (PushedMult, PushedElites) ; rien de plus pour un boss ou un héros. */
	float DamageOf(const FBSTrapStrike& Strike, EBSTrapVictim Who, float MaxHealth, bool bPushed = false) const;
	/** Ce qu'un boss perd vraiment : tous pièges confondus, jamais plus de BossFightMax de sa vie. Taken : déjà perdu dans ce combat. */
	float BossRoom(float Hurt, float MaxHealth, float Taken) const;
	/** Un ennemi tué par un piège en poursuivant ce héros : vrai s'il compte pour lui (ChaseCredit : la part de ceux qui comptent). */
	bool CreditsChase(uint32 Hero);

	/** Texte court pour les alliés : genre, âge et places. */
	FString Pack() const;
	/** Reprend le texte de l'hôte ; un piège déjà connu garde son âge. Faux, et rien ne change, s'il est mal formé. */
	bool Unpack(const FString& Text);
	/** Partie reprise : les mêmes pièges, aux mêmes places et dans le même ordre, déjà sortis. Faux, et rien ne change, si le texte est vide ou abîmé. */
	bool Restore(const FString& Text);
	/** Horloge de l'hôte : rattrapée en douceur, sans jamais reculer ; un grand écart se recale d'un coup. */
	void Follow(bool bInAwake, double HostClock);

	double DelayS = 2.0;
	double FormS = 2.5;
	double PushCreditS = 2.5;
	/** Un ennemi poussé dans un piège depuis moins de PushCreditS y perd autant de fois plus ; une Élite, PushedElites. */
	float PushedMult = 1.f;
	float PushedElites = 1.f;
	/** Part de la vie d'un boss que tous les pièges ensemble peuvent lui prendre pendant un combat ; 0 : sans plafond. */
	float BossFightMax = 0.f;
	/** Part des ennemis attirés (pas poussés) sous un piège qui comptent pour le héros poursuivi ; 0 : aucun. */
	float ChaseCredit = 0.f;

private:
	bool bOn = false;
	bool bAwake = false;
	double Clock = 0.0;
	/** Avance (s) de l'horloge de l'hôte, rattrapée petit à petit. */
	double Lag = 0.0;
	double GapM = 0.5;
	double CenterM = 3.0;
	FBSTrapLook Look;
	TArray<FBSTrapTuning> Tunings;
	TArray<FBSTrapSet> Sets;
	/** Ennemis attirés par chaque héros : ce qui reste dû au prochain. */
	struct FChase { uint32 Hero = 0; float Due = 0.f; };
	TArray<FChase> Chases;

	/** Retard (s) de cette unité sur la première. */
	double OffsetOf(const FBSTrapTuning& T, const FBSTrapSet& Set, int32 Unit) const;
	bool Fits(const FBSTrapTuning& T, const FVector2D& At, const FFree& Free, const TArray<FVector2D>& Busy) const;
};
