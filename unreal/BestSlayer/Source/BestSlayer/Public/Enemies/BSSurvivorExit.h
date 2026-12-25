#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Façon dont les survivants d'une vague cèdent l'arène au boss qui arrive : chaque boss a la sienne. */
enum class EBSExitStyle : uint8
{
	None,
	/** Contremaître : la porte cogne, ils détalent dans l'autre sens. */
	Flee,
	/** Mère-Crachat : ils reculent en tremblant sous son ombre, soufflés par sa chute. */
	Blast,
	/** Grand Recycleur : arrachés au sol par l'aimant, avalés avec la ferraille. */
	Magnet,
	/** Astrarique : ils perdent leur poids, puis la Faille les aspire. */
	Rift
};

namespace BSExitCue
{
	/** Son de la vague qui cède la place, un par manière (audio_cues.json) ; vide : aucune. */
	inline const TCHAR* Of(EBSExitStyle Style)
	{
		switch (Style)
		{
		case EBSExitStyle::Flee: return TEXT("exit.flee");
		case EBSExitStyle::Blast: return TEXT("exit.blast");
		case EBSExitStyle::Magnet: return TEXT("exit.magnet");
		case EBSExitStyle::Rift: return TEXT("exit.rift");
		default: return TEXT("");
		}
	}
}

/** `bosses.json > <boss> > retreat` (réglage Unreal) ; absent : les survivants restent et se battent. */
struct BESTSLAYER_API FBSExitTuning
{
	EBSExitStyle Style = EBSExitStyle::None;
	/** Départ du premier et retard du plus éloigné du boss (s), en arrivée entière et courte. */
	float StartS = 0.f, SpreadS = 0.f;
	/** Durée du départ de chacun (s). */
	float MoveS = 1.f;
	/** Course ou souffle (m/s), hauteur prise (m). */
	float SpeedMS = 8.f, LiftM = 0.f;
	/** Pointe de vitesse de celui qui a la moitié de l'arène à traverser (m/s) ; 0 : tous à SpeedMS. */
	float SprintMS = 0.f;
	/** Fuite : au plus tant de fois sa vitesse de marche, et ses jambes suivent jusque-là ; 0 : sans limite, comme avant. */
	float Pace = 0.f;
	/** Avant son départ : recul devant le boss (m/s) et tremblement du corps (degrés de lacet). */
	float BackMS = 0.f, ShiverDeg = 0.f;

	static FBSExitTuning Load(const FBSFlatJson& Bosses, const FString& BossId, bool bShort);
	bool IsOn() const { return Style != EBSExitStyle::None; }
	/** Point qui les attire : l'aimant du Recycleur, au milieu de sa ferraille, ou la bouche de la Faille, haute de 15 m. */
	FVector HeartOver(const FVector& BossFeet) const { return BossFeet + FVector(0.0, 0.0, Style == EBSExitStyle::Magnet ? 280.0 : Style == EBSExitStyle::Rift ? 520.0 : 0.0); }
	/** Instant où le dernier est parti (s). */
	float LastS() const { return StartS + SpreadS + MoveS; }
};

/** L'arène à quitter : milieu (cm), rayon si elle est ronde, demi-côté sinon. */
struct BESTSLAYER_API FBSExitArena
{
	FVector Middle = FVector::ZeroVector;
	float HalfCm = 0.f;
	bool bRound = false;

	/** Distance (cm) de At au bord, dans la direction à plat Dir ; 0 dehors. */
	float ToEdge(const FVector& At, const FVector& Dir) const;
};

/**
 * Départ d'un survivant, à l'arrivée du boss. Dès l'annonce il ne prépare et ne porte plus aucun coup : il tremble et
 * recule, encore frappable. Puis il S'EN VA (ABSEnemyBase::Leave) : hors des règles, il n'est ni tué ni compté, son
 * expérience reste, et ce qui suit n'est plus qu'une image, la même chez l'hôte et chez l'invité. Logique pure, cm et s.
 *   Flee : court jusqu'au bord de l'arène, puis saute par-dessus. Blast : soufflé, basculé, défait en vol.
 *   Magnet et Rift : arraché ou aspiré, rapetissé jusque dans le boss.
 */
struct BESTSLAYER_API FBSSurvivorExit
{
	/** Saut d'un fuyard par-dessus le bord (s). */
	static constexpr float VaultS = 0.5f;

	EBSExitStyle Style = EBSExitStyle::None;
	FVector From = FVector::ZeroVector;
	/** Point du boss : porte, point de chute, aimant, bouche de la Faille. */
	FVector Heart = FVector::ZeroVector;
	/** Loin du boss, à plat. */
	FVector Away = FVector(1, 0, 0);
	/** Fuyard : le point du bord où il court. */
	FVector Edge = FVector::ZeroVector;
	float StartS = 0.f, MoveS = 1.f, SpeedCm = 0.f, LiftCm = 0.f, BackCm = 0.f, ShiverDeg = 0.f, Pace = 0.f;
	/** Vrai une fois parti : seule la place (FeetAt) et l'allure du corps comptent encore. */
	bool bGone = false;

	/** Rank : 0 pour le plus proche du boss, 1 pour le plus éloigné. */
	static FBSSurvivorExit Plan(const FBSExitTuning& Tuning, const FVector& Feet, const FVector& Centre, float Rank, const FBSExitArena& Arena);
	bool IsOn() const { return Style != EBSExitStyle::None; }
	/** Chacun fuit à la mesure de ses jambes : un Tank ne file pas comme un Pétard. OwnCm : sa vitesse de marche (cm/s). */
	void KeepPace(float OwnCm) { if (Style == EBSExitStyle::Flee && Pace > 0.f && OwnCm > 0.f) { SpeedCm = FMath::Min(SpeedCm, Pace * OwnCm); } }

	/** Course à plat (cm/s) depuis At : il court ou recule lui-même et contourne le décor. */
	FVector Run(float T, const FVector& At) const;
	/** Tremblement du corps (degrés de lacet), de plus en plus fort jusqu'au départ. */
	float Shiver(float T) const;
	/** Il s'en va : un fuyard arrivé au bord ou à bout de temps, les autres quand la force du boss les prend. */
	bool Leaves(float T, const FVector& At) const;
	/** Le même départ, repris de l'endroit où il s'en va (T repart de 0). Dir : son élan à plat, pour un fuyard. */
	FBSSurvivorExit Gone(const FVector& Feet, const FVector& Dir) const;

	/** Une fois parti : pieds, matière défaite (0 à 1), taille du corps (1 à 0,1) et bascule (degrés de tangage) à T. */
	FVector FeetAt(float T) const;
	float Undone(float T) const;
	float Size(float T) const;
	float Tilt(float T) const;
	bool IsOver(float T) const { return T + 1e-4f >= StartS + MoveS; }

private:
	/** Part du chemin déjà faite vers ce qui l'avale. */
	float Pulled(float U) const;
	float PartOf(float T) const { return FMath::Clamp((T - StartS) / FMath::Max(MoveS, 0.01f), 0.f, 1.f); }
};
