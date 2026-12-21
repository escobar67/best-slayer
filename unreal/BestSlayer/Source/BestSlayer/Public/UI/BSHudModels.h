#pragma once

#include "CoreMinimal.h"

/**
 * HUD de combat (GDD HUD de combat F1, R6 ; HUD v3 « hud.json > forged_hud ») : logique pure, sans widget ni moteur,
 * testée dans le cloud. Portée de `src/ui/combat_hud_model.gd` et de la lecture des changements de `src/ui/hud.gd`.
 * Les textes ne sont PAS fabriqués ici : les modèles rendent des nombres et des genres de ligne, le widget les met en
 * mots (LOCTEXT, jeu en français). Réglages : `assets/data/hud.json` et `progression.json` (offer_lock_*).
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
	float BannerSubPx = 19.f;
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

private:
	FBSHudTuning Tuning;
	bool bInitialised = false;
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
enum class EBSBannerKind : uint8 { None, WaveStart, LastWave, BossIncoming, Victory, Defeat };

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
