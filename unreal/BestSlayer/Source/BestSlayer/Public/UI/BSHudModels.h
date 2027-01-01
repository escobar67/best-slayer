#pragma once

#include "CoreMinimal.h"

/**
 * HUD de combat (GDD HUD de combat F1, R6 ; HUD v3 « hud.json > forged_hud ») : logique pure, sans widget ni moteur,
 * testée dans le cloud. Portée de `src/ui/combat_hud_model.gd` et de la lecture des changements de `src/ui/hud.gd`.
 * Les textes ne sont PAS fabriqués ici : les modèles rendent des nombres et des genres de ligne, le widget les met en
 * mots (BS_TR, voir BSLangue.h). Réglages : `assets/data/hud.json` et `progression.json` (offer_lock_*).
 */

/** Réglages du HUD lus dans les JSON du jeu (valeurs par défaut = celles du jeu au 2026-12-21). */
struct BESTSLAYER_API FBSHudTuning
{
	// hud.json : vie (F1)
	float LowHealth = 0.3f;
	float MidHealth = 0.6f;
	float TrailHold = 0.15f;
	float TrailFade = 0.4f;
	float PulsePeriod = 0.9f;
	float PulseMin = 0.25f;
	float PulseMax = 0.6f;
	/** Flash d'une capacité qui redevient prête (s). */
	float ReadyFlash = 0.3f;
	// hud.json > announce : bannière de vague
	float WaveBannerSeconds = 2.0f;
	float BossBannerSeconds = 3.0f;
	float BannerFadeS = 0.4f;
	float BannerPopS = 0.25f;
	/** hud.json > banner > pop_scale : grossissement à l'apparition (1 = aucun). */
	float BannerPopScale = 1.12f;
	// hud.json > offer_screen : le HUD s'efface sous les cartes
	float OfferFadeOutS = 0.15f;
	float OfferFadeInS = 0.25f;
	// hud.json > ko_skill_bar : au K.O., les compétences laissent voir le corps du héros
	float KoFadeOutS = 0.25f;
	float KoFadeInS = 0.35f;
	// hud.json : taille et opacité (R8)
	float HudScaleDefault = 1.f;
	float HudScaleMin = 0.75f;
	float HudScaleMax = 1.25f;
	float HudOpacityDefault = 1.f;
	float HudOpacityMin = 0.5f;
	float HudOpacityMax = 1.f;
	// hud.json > forged_hud > vitals : [gauche, haut depuis le bas, largeur] en px à 1080p
	float VitalsLeftPx = 58.f;
	float VitalsTopPx = -120.f;
	float VitalsWidthPx = 576.f;
	// hud.json > banner
	float BannerTopPx = 106.f;
	float BannerTitlePx = 40.f;
	float BannerSubPx = 20.f;
	float BannerPadPx = 34.f;
	// hud.json > announce > boss_top_px : haut de la bannière quand la barre du boss est là
	float BannerBossTopPx = 150.f;
	// feedback.json > boss_show > phase_card_seconds : carte « PHASE II »
	float PhaseCardSeconds = 2.2f;
	// feedback.json > boss_arrival > reveal_share : part de l'entrée du boss avant que sa barre n'apparaisse
	float BossRevealShare = 0.55f;
	// hud.json > boss_stagger : jauge de déséquilibre sous la barre du boss
	float StaggerWidthPx = 520.f;
	float StaggerHeightPx = 12.f;
	float StaggerLabelPx = 20.f;
	// hud.json > ability_icon : secondes restantes sur l'emplacement au-dessus de seconds_min_s
	float AbilitySecondsMin = 1.f;
	float AbilitySecondsPx = 20.f;
	// progression.json : verrou anti-clic des cartes (s)
	float OfferLockMin = 0.5f;
	float OfferLockQuiet = 0.35f;
	float OfferLockMax = 1.5f;
	int32 RerollsPerGame = 3;
	// progression.json > offer_band : stick droit dans la bande de cartes
	float StickDeadzone = 0.5f;
	float StickRearm = 0.3f;
	float StickRepeatDelay = 0.4f;
	float StickRepeatEvery = 0.25f;
	// hud.json > boss_bar : barre de vie du boss (hud_boss_bar.gd)
	float BossBarWidthPx = 720.f;
	float BossBarHeightPx = 26.f;
	float BossFillShare = 0.9f;
	float BossTrailHold = 0.45f;
	float BossTrailSpeed = 0.55f;
	float BossHitFlashS = 0.12f;
	float BossMarkerBurstS = 0.7f;
	float BossLowRatio = 0.25f;
	float BossLowPulseHz = 2.2f;
	/** Boss fermé (Astrarique) : écart des hachures (px), fondu du voile (s), éclat « OUVERTE ! » (s). */
	float BossGuardHatchPx = 9.f;
	float BossGuardFadeS = 0.2f;
	float BossGuardOpenS = 0.9f;
	// hud.json > forged_hud : emplacement de capacité (dash) en bas à droite
	float AbilityPx = 82.f;
	float AbilityRightPx = 70.f;
	float AbilityBottomPx = 24.f;
	/**
	 * Portage (pas de clé JSON dans le jeu Godot) : une perte de vie plus petite que cette part du maximum ne fait ni
	 * éclat ni secousse et ne relance pas la tenue de la traînée (brûlure continue de la Coulée, tics de dégâts) ; les
	 * petites pertes s'additionnent jusqu'à ce seuil.
	 */
	float HitMinShare = 0.02f;
};

/** Mode daltonien des codes danger (Settings.gameplay > colorblind_mode, feedback.json > colorblind). */
enum class EBSColorblindMode : uint8 { None, Protanopia, Deuteranopia, Tritanopia };

/** Couleur RVB 0..1 de la logique pure (pas de FLinearColor hors moteur). */
struct BESTSLAYER_API FBSRgb
{
	float R = 0.f;
	float G = 0.f;
	float B = 0.f;
};

/**
 * Portée de `src/core/danger_palette.gd` : une couleur proche d'une couleur de danger (distance RVB ≤ tolérance)
 * prend celle de la palette du mode choisi ; les autres ne changent pas. Valeurs par défaut = feedback.json au
 * 2026-12-21 (le chargeur les remplace par celles du fichier). Rôles : 0 corps à corps, 1 tirs, 2 feu, 3 foudre, 4 Faille.
 */
struct BESTSLAYER_API FBSDangerPalette
{
	static constexpr int32 RoleCount = 5;
	float Tolerance = 0.25f;
	FBSRgb Base[RoleCount];
	/** [mode − 1][rôle] (protanopie, deutéranopie, tritanopie). */
	FBSRgb Modes[3][RoleCount];

	FBSDangerPalette();
	/** Rôle le plus proche sous la tolérance, −1 si aucun. */
	int32 RoleOf(const FBSRgb& C) const;
	FBSRgb Adapt(const FBSRgb& C, EBSColorblindMode Mode) const;
};

enum class EBSHpBand : uint8 { High, Mid, Low };

namespace BSHudMath
{
	/** "High" si r > Mid, "Mid" si Low < r ≤ Mid, "Low" sinon. */
	BESTSLAYER_API EBSHpBand HpBand(float Ratio, float Low, float Mid);
	/** Bord rouge qui pulse : vivant et ratio ≤ seuil. */
	BESTSLAYER_API bool LowHealthAlert(float Ratio, float Low);
	/** Chiffres affichés « 54 / 100 » : arrondis au-dessus (un héros à 0,4 PV lit 1, jamais 0 vivant). */
	BESTSLAYER_API int32 HpShown(float Value);
	/** Traînée blanche de la vie perdue : reste Hold s, puis rejoint Current en Fade s (vitesse = Gap / Fade). */
	BESTSLAYER_API float TrailStep(float Trail, float Current, float Gap, float Held, float Dt, float Hold, float Fade);
	/** Opacité de la pulsation (sinusoïde de période Period, entre MinA et MaxA). */
	BESTSLAYER_API float PulseAlpha(float T, float Period, float MinA, float MaxA);
	/** Flash qui décroît linéairement sur Duration s (1 → 0) ; 0 avant le départ ou sans durée. */
	BESTSLAYER_API float FlashAlpha(float Age, float Duration);
	/** Secondes affichées sur une recharge : entier au-dessus tant qu'il reste plus de MinS s, sinon −1 (rien). */
	BESTSLAYER_API int32 CooldownSeconds(float SecondsLeft, float MinS);
	/** Réglage joueur borné (taille 0,75 – 1,25 ; opacité 0,5 – 1). */
	BESTSLAYER_API float ClampSetting(float V, float Lo, float Hi);
	/** Montée douce 0 → 1 (cubique), pour les apparitions. */
	BESTSLAYER_API float EaseOut(float T);
}

/**
 * Barre de vie du héros (F1 + perte en deux temps de R6) : remplissage, traînée claire qui garde l'ancienne valeur
 * TrailHold s puis fond, bande de couleur, pulsation de vie basse, éclats de coup reçu et de soin.
 * Le widget appelle Update chaque image avec la vie du combat (UBSHeroCombatComponent) : aucun signal à câbler.
 */
class BESTSLAYER_API FBSHealthBarModel
{
public:
	void Configure(const FBSHudTuning& InTuning) { Tuning = InTuning; }
	/** Réglage « réduire les mouvements » : la vie basse ne pulse plus (opacité fixe au milieu de la plage). */
	void SetReduceMotion(bool bReduce) { bReduceMotion = bReduce; }
	/** Vie actuelle et maximale ; Dt en secondes réelles (le HUD n'est pas figé par le hit-stop). */
	void Update(float Current, float Max, float Dt);

	float Ratio() const { return HpRatio; }
	/** Bord droit de la traînée (≥ Ratio). */
	float TrailRatio() const { return Trail; }
	bool HasTrail() const { return Trail > HpRatio + 0.001f; }
	EBSHpBand Band() const { return BSHudMath::HpBand(HpRatio, Tuning.LowHealth, Tuning.MidHealth); }
	bool IsLow() const { return BSHudMath::LowHealthAlert(HpRatio, Tuning.LowHealth); }
	/** Opacité du bord rouge de l'écran (0 si la vie n'est pas basse). */
	float LowPulse() const;
	/** Éclat du coup reçu sur la barre (1 → 0 sur TrailHold + TrailFade). */
	float HitFlash() const { return BSHudMath::FlashAlpha(SinceHit, Tuning.TrailHold + Tuning.TrailFade); }
	/** Éclat d'un soin (1 → 0 sur ReadyFlash). */
	float HealFlash() const { return BSHudMath::FlashAlpha(SinceHeal, Tuning.ReadyFlash); }
	int32 ShownCurrent() const { return BSHudMath::HpShown(Cur); }
	int32 ShownMax() const { return BSHudMath::HpShown(MaxHp); }
	bool IsDead() const { return bInitialised && Cur <= 0.f; }
	/** Compteur de coups nets (≥ HitMinShare) : le widget le compare d'une image à l'autre pour ses events et sons. */
	int32 HitSerial() const { return HitCount; }
	/** Dernier coup net : part tombée de la barre (de ShardFrom à ShardTo) et secondes écoulées depuis. */
	float ShardFrom() const { return LostFrom; }
	float ShardTo() const { return LostTo; }
	float ShardAge() const { return SinceHit; }
	/** PV perdus par le dernier coup net. */
	float LastHitAmount() const { return LastHit; }

private:
	FBSHudTuning Tuning;
	bool bInitialised = false;
	bool bReduceMotion = false;
	int32 HitCount = 0;
	float LastHit = 0.f;
	float LostFrom = 0.f;
	float LostTo = 0.f;
	/** Petites pertes additionnées depuis le dernier coup net (part du maximum) et temps sans perte. */
	float SmallLoss = 0.f;
	float SinceLoss = 1.0e9f;
	float Cur = 0.f;
	float MaxHp = 0.f;
	float HpRatio = 1.f;
	float Trail = 1.f;
	float Gap = 0.f;
	float Held = 0.f;
	float PulseT = 0.f;
	float SinceHit = 1.0e9f;
	float SinceHeal = 1.0e9f;
};

/**
 * Barre de vie du boss (`hud_boss_bar.gd` + `boss_bar_model.gd`) : remplissage d'entrée (le boss sort de terre),
 * traînée claire qui tient BossTrailHold s puis descend à BossTrailSpeed (part de barre / s), éclat de coup,
 * phase lue sur la vie (marques en losange qui éclatent quand on les franchit), pulsation sous BossLowRatio.
 */
class BESTSLAYER_API FBSBossBarModel
{
public:
	void Configure(const FBSHudTuning& InTuning) { Tuning = InTuning; }
	/**
	 * Nouveau boss : seuils de phase (fractions de PV), durée d'entrée (s). La barre reste cachée RevealS s (le boss
	 * sort de terre ou de sa porte), puis se remplit sur BossFillShare × (IntroS − RevealS), comme hud_extra.gd.
	 */
	void Start(const TArray<float>& Thresholds, float IntroS, float RevealS = 0.f);
	void Update(float Current, float Max, float Dt);

	bool IsActive() const { return bActive; }
	void Stop() { bActive = false; }
	/** Vie affichée (remplissage d'entrée, puis vie réelle). */
	float Shown() const { return ShownRatio; }
	float TrailRatio() const { return Trail; }
	bool IsFilling() const { return FillElapsed < FillTime; }
	/** Barre visible (délai d'apparition écoulé). */
	bool IsRevealed() const { return bActive && FillElapsed >= 0.f; }
	/** Jauge de déséquilibre (signal stagger_changed du boss). */
	void SetStagger(float Value, float Maximum);
	/** Étourdi (signal staggered) : la jauge passe en blanc pur et se vide avec le temps qu'il reste à en profiter. */
	void SetStunned();
	float StaggerRatio() const { return FMath::Clamp(StaggerValue / FMath::Max(StaggerMax, 0.001f), 0.f, 1.f); }
	bool IsStunned() const { return StunShown; }
	/** Garde du boss, à donner avant chaque Update : fermé, il n'encaisse que ClosedMult des dégâts. Faux pour les autres. */
	void SetGuard(bool bClosed, float ClosedMult) { bGuardClosed = bClosed; GuardMult = ClosedMult; }
	/** Voile de garde, 0 (ouvert) → 1 (fermé). */
	float Guard() const { return GuardShown; }
	/** Éclat d'ouverture, 1 → 0 sur BossGuardOpenS. */
	float OpenFlash() const { return Tuning.BossGuardOpenS > 0.f ? OpenLeft / Tuning.BossGuardOpenS : 0.f; }
	/** Texte dans la barre : « PROTÉGÉE · DÉGÂTS ×0,1 », « OUVERTE ! FRAPPE », ou rien. */
	FString GuardLabel() const;
	int32 Phase() const { return PhaseNum; }
	/** Ancres des marques de phase, de droite à gauche (0..1). */
	const TArray<float>& Anchors() const { return MarkerAnchors; }
	/** Éclat d'une marque franchie (1 → 0 sur BossMarkerBurstS), 0 sinon. */
	float MarkerBurst(int32 Index) const;
	float HitFlash() const { return BSHudMath::FlashAlpha(SinceHit, Tuning.BossHitFlashS); }
	/** Étourdi, un seul coup vient d'arracher un gros morceau de sa vie (exécution) : 1 → 0 sur BossHeavyS, le morceau perdu brille avant de fondre. */
	float HeavyFlash() const { return BSHudMath::FlashAlpha(SinceHeavy, BossHeavyS); }
	bool IsLow() const { return bActive && !IsFilling() && HealthRatio <= Tuning.BossLowRatio && HealthRatio > 0.f; }
	/** Pourcentage affiché, arrondi au-dessus. */
	int32 Percent() const { return FMath::CeilToInt(ShownRatio * 100.f - 0.0001f); }

	/** Marques de phase : seuils strictement entre 0 et 1, triés du plus haut au plus bas. */
	static TArray<float> PhaseAnchors(const TArray<float>& Thresholds);
	/** Remplissage d'entrée : cubique 0 → 1 sur FillTime. */
	static float FillRatio(float Elapsed, float FillTime);
	/** Nombre de marques franchies par la vie. */
	static int32 MarkersPassed(float Ratio, const TArray<float>& Anchors);
	/** Chiffre romain de la phase (« PHASE II »), 1 à 10. */
	static const TCHAR* Roman(int32 N);

	/** Part de la vie perdue d'un coup qui compte comme un gros morceau. */
	static constexpr float BossHeavyShare = 0.03f;
	static constexpr float BossHeavyS = 1.4f;

private:
	float SinceHeavy = 1.0e9f;
	FBSHudTuning Tuning;
	bool bActive = false;
	TArray<float> MarkerAnchors;
	TArray<float> BurstAge;
	float FillTime = 0.f;
	float FillElapsed = 0.f;
	float HealthRatio = 1.f;
	float ShownRatio = 0.f;
	float Trail = 0.f;
	float HoldLeft = 0.f;
	float SinceHit = 1.0e9f;
	int32 PhaseNum = 1;
	float StaggerValue = 0.f;
	float StaggerMax = 1.f;
	bool StunShown = false;
	bool bGuardClosed = false;
	float GuardMult = 1.f;
	float GuardShown = 0.f;
	float OpenLeft = 0.f;
};

/** Temps d'une partie vus par le HUD (miroir de EBSMatchPhase, pour que la logique pure n'inclue pas le moteur). */
enum class EBSHudPhase : uint8 { Prep, Wave, Break, Boss, Victory, Defeat };

/** Genre de la ligne du haut ; le widget en fait « Vague 2 / 3 », « Boss final dans 8 s »… */
enum class EBSWaveLineKind : uint8
{
	/** « Prépare-toi… » (+ compte à rebours si Seconds ≥ 0). */
	Prepare,
	/** « Vague Wave / Total ». */
	Wave,
	/** « Vague suivante dans Seconds s ». */
	BreakNext,
	/** « Boss final dans Seconds s » (la pause avant le boss). */
	BreakFinal,
	/** « Boss final ». */
	Boss,
	/** Fin de partie : rien en haut (l'écran de fin prend la place). */
	Hidden
};

struct BESTSLAYER_API FBSWaveLine
{
	EBSWaveLineKind Kind = EBSWaveLineKind::Prepare;
	int32 Wave = 0;
	int32 Total = 0;
	/** Secondes du compte à rebours, arrondies au-dessus ; −1 = pas de compte à rebours. */
	int32 Seconds = -1;
	bool operator==(const FBSWaveLine& O) const { return Kind == O.Kind && Wave == O.Wave && Total == O.Total && Seconds == O.Seconds; }
};

/** Genre de la bannière du centre haut. */
enum class EBSBannerKind : uint8 { None, WaveStart, LastWave, BossIncoming, Victory, Defeat, BossPhase };

struct BESTSLAYER_API FBSBannerState
{
	EBSBannerKind Kind = EBSBannerKind::None;
	int32 Wave = 0;
	/** Opacité 0..1 (fondu d'entrée sur PopS, de sortie sur FadeS). */
	float Alpha = 0.f;
	/** Échelle du titre (PopScale → 1 sur PopS). */
	float Scale = 1.f;
};

/**
 * Compteur de vague (haut centre) et bannière « VAGUE 2 » (GDD HUD R2, `hud.gd > _on_wave_started`) : lit l'état de la
 * boucle de vagues chaque image et détecte lui-même les fronts (nouvelle vague, boss, fin), sans signal.
 */
class BESTSLAYER_API FBSWaveHudModel
{
public:
	void Configure(const FBSHudTuning& InTuning) { Tuning = InTuning; }
	/** Countdown : temps restant de la préparation ou de la pause, < 0 sinon (ABSWaveDirector::GetCountdown). */
	void Update(EBSHudPhase Phase, int32 Wave, int32 FinalWave, float Countdown, float Dt);

	const FBSWaveLine& Line() const { return CurrentLine; }
	FBSBannerState Banner() const;
	/** Ligne qui vient de changer de valeur (pour un petit éclat du texte). */
	float LineFlash() const { return BSHudMath::FlashAlpha(SinceLineChange, Tuning.ReadyFlash); }

	/** Carte « PHASE II » au passage de phase du boss (hud_boss_show.gd > show_phase) ; Wave porte le numéro de phase. */
	void ShowBossPhase(int32 Phase) { StartBanner(EBSBannerKind::BossPhase, Phase); }

	static FBSWaveLine MakeLine(EBSHudPhase Phase, int32 Wave, int32 FinalWave, float Countdown);

private:
	FBSHudTuning Tuning;
	FBSWaveLine CurrentLine;
	bool bHasPhase = false;
	EBSHudPhase LastPhase = EBSHudPhase::Prep;
	int32 LastWave = 0;
	EBSBannerKind BannerKind = EBSBannerKind::None;
	int32 BannerWave = 0;
	float BannerAge = 1.0e9f;
	float SinceLineChange = 1.0e9f;

	void StartBanner(EBSBannerKind Kind, int32 Wave);
	float BannerSeconds() const;
};

/** Fondu du HUD sous l'écran des cartes (hud.json > offer_screen) : 1 = HUD plein, 0 = effacé. */
class BESTSLAYER_API FBSHudFadeModel
{
public:
	void Configure(const FBSHudTuning& InTuning) { Tuning = InTuning; }
	void Update(bool bOfferOpen, float Dt);
	float Alpha() const { return Value; }

private:
	FBSHudTuning Tuning;
	float Value = 1.f;
};
