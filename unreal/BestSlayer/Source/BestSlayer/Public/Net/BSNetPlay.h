#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Net/BSNetHostSession.h"
#include "Net/BSNetMessages.h"

/**
 * Règles SANS moteur du lancement et du jeu en ligne : horloge à 60 Hz, options de lancement (-BSNet=…), et choix de la
 * cible d'un signal d'équipe (team_signal_rules.gd). UBSNetSubsystem et UBSNetOverlayWidget s'en servent.
 */

/** Découpe le temps réel en ticks de 60 Hz ; le reste donne la part du tick en cours, pour lisser l'image. */
struct BESTSLAYER_API FBSNetTickClock
{
	/** Au-delà, le retard est abandonné : une image figée ne se rattrape pas d'un bloc. */
	static constexpr double MaxDebtS = 0.25;

	/** Nombre de ticks à jouer pour DeltaS secondes de plus. */
	int32 Advance(double DeltaS);
	/** Part du tick en cours, de 0 à 1. */
	double Alpha() const;
	void Reset() { DebtS = 0.0; }

private:
	double DebtS = 0.0;
};

/** « -BSNet=host », « -BSNet=host:24681 » ou « -BSNet=join:192.168.1.20:24680 ». */
struct BESTSLAYER_API FBSNetLaunch
{
	enum class EKind : uint8 { None, Host, Join };
	EKind Kind = EKind::None;
	/** Invité : adresse telle qu'écrite, port compris. */
	FString Address;
	/** Hôte : port d'écoute. */
	int32 Port = 0;

	/** Lit l'option ; faux si elle est mal écrite (rien n'est alors lancé). */
	bool Parse(const FString& Text, int32 DefaultPort);
};

/** « -BSNetCut=20:8 » : à 20 s de partie, 8 s sans réseau. */
struct BESTSLAYER_API FBSNetCutPlan
{
	double AtS = -1.0;
	double ForS = 0.0;
	bool IsOn() const { return AtS >= 0.0; }
	bool Parse(const FString& Text);
};

/** Réglages du signal d'équipe (hud.json > team_signal) ; pixels d'une base de 720 px de haut. */
struct BESTSLAYER_API FBSNetSignalTuning
{
	bool bEnabled = false;
	float EnemyPickPx = 0.f;
	float ObjectPickPx = 0.f;
	float MaxRangeM = 0.f;
	float LifetimeS = 0.f;
	float FadeS = 0.f;
	float CooldownS = 0.f;
	float GlyphPx = 0.f;
	float BracketAspect = 0.f;
	float Pop = 0.f;
	float PopS = 0.f;
	float AboveBarM = 0.f;
	float ObjectHeightM = 0.f;
	float BossHeightM = 0.f;
	float RallyHeightM = 0.f;
	float ShowDistanceFromM = 0.f;
	float DistanceFontPx = 0.f;
	float EdgeRadiusPx = 0.f;
	float EdgeInsetPx = 0.f;
	FString Sound;

	/** Faux et la clé nommée si une valeur manque ; le signal est alors éteint. */
	bool Load(const FBSFlatJson& Hud, TArray<FString>& OutErrors);
	/** Opacité d'un signal posé depuis AgeS secondes. */
	float AlphaAt(float AgeS) const;
	/** Agrandissement de son arrivée, qui retombe à 1. */
	float PopAt(float AgeS) const;
};

/** Ennemi ou objet visible : milieu de son corps à l'écran (px) et distance à la caméra (m). */
struct FBSNetSignalTarget
{
	EBSNetSignal Kind = EBSNetSignal::Enemy;
	FVector2D Screen = FVector2D(0.0, 0.0);
	double DistM = 0.0;
};

/** Ce que le jeu en ligne fait d'un choix de menu (voir BSNetPlay::OnRestart et OnLaunch). */
enum class EBSNetMenuAct : uint8
{
	/** Rien : le menu fait comme hors ligne. */
	Solo,
	/** Le menu ne relance rien, la session continue. */
	Stay,
	/** Retour à l'accueil, salon ouvert : on change de héros et on se remet prêt. */
	Table,
	/** Quitte la session, puis le menu continue. */
	LeaveThenSolo,
	/** Quitte la session et rentre à l'accueil. */
	LeaveForHome,
	/** Hôte : prend les choix de l'accueil et part dès que tous sont prêts. */
	Start,
	/** Invité : prend le héros choisi et se dit prêt. */
	Ready
};

namespace BSNetPlay
{
	/**
	 * « Rejouer » (bToHome faux) ou « Accueil ». bArena : le monde ouvert est l'arène en ligne ; bGuest : elle appartient à
	 * un invité, qui n'a pas de partie à relancer sans son hôte.
	 */
	BESTSLAYER_API EBSNetMenuAct OnRestart(EBSNetState State, bool bArena, bool bGuest, bool bToHome);
	/**
	 * « Lancer la partie » à l'accueil. Solo est la seule réponse qui laisse le menu lancer sa partie, et donc effacer la
	 * partie solo suspendue.
	 */
	BESTSLAYER_API EBSNetMenuAct OnLaunch(EBSNetState State);
	/** Options de carte du Débordement en ligne : les quatre héros par emplacement, qui est un joueur, la place d'ici. */
	BESTSLAYER_API FString DuelOptions(const FBSNetSetup& Setup, bool bHost);
	/** Place du viseur à l'écran ; Drop : sa descente devant un boss (part de la demi-hauteur, UBSHeroViewComponent::AimScreenDrop). */
	BESTSLAYER_API FVector2D Reticle(const FVector2D& Screen, double Drop);
	/**
	 * Cible désignée par le viseur (Center) : l'ennemi le plus proche du viseur, sinon un objet, sinon rien (−1) : c'est
	 * alors un ralliement au sol. À écart égal (à 8 px près), le plus proche en mètres. K : hauteur de l'écran / 720.
	 */
	BESTSLAYER_API int32 PickSignal(const FVector2D& Center, double K, const TArray<FBSNetSignalTarget>& Targets, const FBSNetSignalTuning& Tuning);
	/** Point du sol (Z = FloorZ) sur le rayon From → Dir quand le décor n'est pas touché, à MaxRange au plus. */
	BESTSLAYER_API FVector GroundOnPlane(const FVector& From, const FVector& Dir, double FloorZ, double MaxRange);
	/** Hôte muet : le motif dit ce que le joueur a tapé, un code, un nom de PC qui est peut-être un code, ou une adresse. */
	BESTSLAYER_API FString WhySilent(const FString& Typed, const FString& Code);
	/** Texte du jeu (fr.po) d'un motif de fin ou de refus : « net.refuse.full », « net.fail.empty », « net.notice.host_left ». */
	BESTSLAYER_API FString TextKey(const FString& Code, bool bRefused);
}
