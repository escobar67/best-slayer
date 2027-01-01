#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Un ennemi ou un boss, vu par la règle des rangs de lumière. */
struct BESTSLAYER_API FBSCrowdFoe
{
	/** Milieu du corps (cm) et hauteur (cm). */
	FVector At = FVector::ZeroVector;
	float HeightCm = 180.f;
	/** Largeur qu'il couvre à l'écran, en part de sa hauteur (boss compris). */
	float Wide = 0.56f;
	/** Numéro du corps, le même toute sa vie : il décale un peu son rang. */
	int32 Id = 0;
	bool bElite = false;
	bool bBoss = false;
	/** Prépare un coup ou frappe. */
	bool bReady = false;
	/** Le joueur vient de le frapper : il ne s'efface jamais. */
	bool bFought = false;
	/** À portée du joueur : il ne s'efface qu'en partie, comme celui qui attaque. */
	bool bNear = false;
};

/** Place d'un boss à l'écran (tangentes du champ) : la fenêtre par où on le voit à travers un corps. */
struct BESTSLAYER_API FBSCrowdWindow
{
	float X = 0.f, Y = 0.f, HalfWide = 0.f, HalfTall = 0.f;
	bool IsSet() const { return HalfTall > 0.f; }
	/** 1 sur le boss, 0 au-delà du bord fondu (Soft, en part de sa taille). Même calcul que setup_materials.py > DISSOLVE_MASK et rang.py. */
	float OpenAt(float AtX, float AtY, float Soft) const;
};

/** Suivi d'un corps qui passe devant un boss : depuis combien de temps, et combien il s'efface. */
struct BESTSLAYER_API FBSCrowdVeil
{
	float HidesS = 0.f;
	/** 0 : corps plein ; au plus FBSCrowdRank::VeilMax, VeilNear sous la main du joueur, ou VeilReady s'il attaque. */
	float Shown = 0.f;
};

/**
 * Hiérarchie de la foule à l'image (Data/contour_personnages.json > rangs), pour que 60 ennemis ne fassent pas une masse.
 * Rang d'un corps : -1, un cran au-dessus de la pleine lumière (il prépare un coup) ; entre -1 et 0, un Élite ; de 0 à 1, un
 * proche qui attend ; 1, fond de foule, plus sourd et moins saturé. Un boss a son propre éclat (0 à -1, BossGainOf). La matière le lit dans une donnée par
 * primitive (setup_materials.py > RANG) : ni appel de dessin, ni lumière, ni matériau de plus. Calcul pur, propre à chaque
 * joueur : rien n'est répliqué ni simulé. Même règle que unreal/tools/arena/foule/rang.py.
 */
struct BESTSLAYER_API FBSCrowdRank
{
	/** Effectif où la foule commence à se ranger, et où elle l'est tout à fait : un duel garde toute sa lumière. */
	float Few = 12.f, Many = 48.f;
	/** Rang d'un proche qui attend. */
	float Near = 0.3f;
	/** Demi-hauteur à l'écran (tangente) d'un proche et du fond : dit la distance et la stature à la fois. */
	float NearSize = 0.13f, FarSize = 0.05f;
	/** Écart de rang au plus entre deux voisins de même taille à l'écran (0 par défaut). */
	float Spread = 0.f;
	/** Rang d'un Élite qui attend (négatif : au-dessus de la pleine lumière). */
	float EliteRank = 0.f;
	/** Clarté de chaque boss dans une foule pleine (rangs.boss_gain), bornée pour qu'il garde ses teintes. */
	TMap<FName, float> BossGains;
	/** Clarté du trophée d'un Élite qui attend, par type (rangs.trophee) : la grande bannière du Glaneur prenait l'œil. */
	TMap<FName, float> Trophies;
	/** Largeur couverte, en part de la hauteur, des types bien plus larges qu'un corps debout (rangs.voile.largeur). */
	TMap<FName, float> Wides;
	/** Rang que prend celui qui touche à l'écran un ennemi prêt à frapper, un Élite ou le boss. */
	float Yield = 1.f;
	/** Temps d'un cran (s) vers la lumière, puis vers l'ombre ; lumière tenue après le coup (s). */
	float RiseS = 0.12f, FallS = 0.7f, HoldS = 0.5f;
	/** Devant un boss : part du boss cachée, attente (s), effacement, temps de l'effacement et du retour (s). */
	float VeilFrom = 0.3f, VeilWaitS = 0.8f, VeilMax = 0.6f, VeilS = 0.5f, VeilBackS = 0.12f;
	/** Plusieurs petits corps cachent le boss autant qu'un grand : quand leurs parts font VeilCrowd ensemble, chacun s'efface dès
	 * VeilSmall, quelle que soit sa taille. 0 : jamais. */
	float VeilSmall = 0.f, VeilCrowd = 0.3f;
	/** Celui qui attaque laisse voir le boss à travers lui, sans attente et moins que les autres : il ne doit passer ni pour mort ni
	 * pour intouchable. Liseré, lueurs et annonce restent entiers (setup_materials.py > RANG_KEEP). 0 : il reste plein. */
	float VeilReady = 0.f;
	/** Celui qui attend sous la main du joueur : entre les deux (VeilReady sans la clé). */
	float VeilNear = 0.f;
	/** Hauteur (cm) dès laquelle un ennemi ordinaire s'efface aussi ; distance (cm) au héros où personne ne s'efface ; temps (s)
	 * pendant lequel un coup reçu garde le corps plein. */
	float VeilTallCm = 1.0e6f, VeilNearCm = 0.f, VeilStruckS = 0.f;

	/** Au-delà, un boss vire à la porcelaine : ses teintes validées ne se reconnaissent plus. */
	static constexpr float MaxBossGain = 2.5f;

	/** Données par primitive lues par les matières. */
	static constexpr int32 RankSlot = 0;
	static constexpr int32 VeilSlot = 1;
	static constexpr int32 LiftSlot = 2;
	/** Quatre à la suite : FBSCrowdWindow. */
	static constexpr int32 WindowSlot = 3;

	/** Faux, et tout éteint, sans bloc « rangs ». */
	bool Load(const FBSFlatJson& Json);
	bool IsOn() const { return bOn; }
	/** 1, donc rien ne change, pour un boss sans réglage. */
	float BossGainOf(FName BossId) const { const float* Gain = BossGains.Find(BossId); return Gain != nullptr ? *Gain : 1.f; }
	float WideOf(FName EnemyId) const { const float* Share = Wides.Find(EnemyId); return Share != nullptr ? *Share : FBSCrowdFoe().Wide; }

	/** Clarté du trophée d'un Élite de ce rang : entière dans un duel, sans réglage, et dès qu'il attaque. */
	float TrophyLight(FName EnemyId, float Shown, float Spaced) const
	{
		const float* Share = Trophies.Find(EnemyId);
		return Share == nullptr ? 1.f : FMath::Lerp(1.f, *Share, FMath::Clamp(2.f * (1.f + Shown), 0.f, 1.f) * Spaced);
	}

	/** Éclat de celui qui attaque : 0 dans un duel (ses annonces suffisent), entier dès que la foule est à demi rangée. */
	float LeadOf(float Spaced) const { return FMath::Min(2.f * Spaced, 1.f); }
	/** 0 dans un duel, 1 dans une foule pleine : combien les rangs s'écartent. La matière éclaire d'autant tous les ennemis,
	 * pour que le fond recule sans que le premier rang s'éteigne. */
	float Force(int32 Count) const;
	/** Rang visé par chacun. Ahead : regard de la caméra ; Zoom : 1 au champ du jeu (102°), plus dans un plan serré. */
	void Aim(const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead, float Zoom, TArray<float>& OutRanks) const;
	/** Rang affiché après Dt : vite vers la lumière, lentement vers l'ombre, jamais d'un coup. */
	float Ease(float Now, float Wanted, float Dt) const;
	/** Part d'un boss que ce corps couvre à l'écran, 0 s'il est derrière lui. OutWindow : la place de ce boss, laissée telle quelle
	 * si rien n'est caché. */
	float Covers(const FBSCrowdFoe& Body, const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead, FBSCrowdWindow* OutWindow = nullptr) const;
	/** Somme de ces parts pour toute la foule (0 sans VeilSmall) : à donner à Hides. */
	float CoveredBy(const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead) const;
	/** Ce qui décide de l'effacement, à comparer à VeilFrom : la part que ce corps cache, ou celle de la foule (Covered) s'il y
	 * contribue assez. 0 si le joueur le frappe, s'il attaque sans VeilReady, ou s'il est trop petit et seul. */
	float Hides(const FBSCrowdFoe& Body, const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead, FBSCrowdWindow* OutWindow = nullptr, float Covered = 0.f) const;
	/** Avance l'effacement d'un corps qui cache un boss, donc Hidden. Il prépare un coup ou il est à portée : il revient aussitôt à
	 * VeilReady ; le joueur le frappe : il redevient plein. */
	void StepVeil(FBSCrowdVeil& Veil, float Hidden, const FBSCrowdFoe& Body, float Dt) const;
	/** Rang montré d'un corps effacé qui attend : il s'assombrit à mesure, pour ne laisser devant le boss ni fils clairs ni reflets. */
	float VeiledRank(float Wanted, const FBSCrowdVeil& Veil, bool bReady) const;

private:
	bool bOn = false;
};
