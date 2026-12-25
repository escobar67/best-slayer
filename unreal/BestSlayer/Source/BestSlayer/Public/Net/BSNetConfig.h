#pragma once

#include "CoreMinimal.h"

#include <string>

class FBSFlatJson;

/** Réglages du réseau, lus dans assets/data/net.json (seule source, partagée avec le jeu Godot). Unités : celles du JSON. */
struct BESTSLAYER_API FBSNetConfig
{
	// Connexion
	int32 Port = 0;
	int32 MaxPlayers = 0;
	float AuthTimeoutS = 0.f;
	int32 AuthMessagesMax = 0;
	/** Connexions acceptées en plus des joueurs, le temps de lire un refus. */
	int32 SpareConnections = 0;
	int32 RefusalLingerMs = 0;
	float ConnectTimeoutS = 0.f;
	float ReadyTimeoutS = 0.f;
	int32 LoadingTimeoutMs = 0;
	int32 TimeoutMaxMs = 0;
	// Ouverture automatique du port de l'hôte (UPnP)
	bool bUpnp = false;
	int32 UpnpDiscoverMs = 0;
	int32 UpnpLeaseS = 0;
	/** Attente au plus, à la fermeture du jeu, de la suppression de la redirection. */
	int32 UpnpStopWaitMs = 0;
	std::string UpnpDescription;
	// Reprise
	float ReconnectGraceS = 0.f;
	float RejoinTicketPeriodS = 0.f;
	float ReconnectRetryS = 0.f;
	// Instantanés
	int32 SnapshotHz = 0;
	int32 SnapshotHzFallback = 0;
	float FallbackLoss = 0.f;
	int32 FallbackRttMs = 0;
	float FallbackAfterS = 0.f;
	float FallbackHoldS = 0.f;
	int32 HitsPerBatchMax = 0;
	int32 HashResyncAfter = 0;
	float ImageRequestCooldownS = 0.f;
	int32 InterpDelayMs = 0;
	float ReplicaSnapM = 0.f;
	int32 RewindMaxMs = 0;
	// Réglages propres à Unreal (Data/coop.json)
	/** Une esquive lancée au moins ce temps avant l'impact vu à l'écran compte toujours. */
	float LateDodgeMs = 50.f;
	/** Un nouvel abri de retour ne se donne qu'après ce temps (s). */
	float ReturnShelterEveryS = 15.f;
	/** Plafond de l'attente d'un coup porté à une Brèche, dont la garde se juge au moment près. */
	float GuardHoldMaxMs = 355.f;
	/** Hauteur (m) à partir de laquelle une onde, une scie ou la chaîne passe sous le héros. */
	float JumpOverM = 0.6f;
	/** Force des effets d'un allié (0 à 1) et recul de ses sons (dB, négatif), chez l'hôte comme chez l'invité. */
	float AllyFxShare = 0.6f;
	float AllySoundDb = -6.f;
	/** Monstre ou boss : au-delà de cette distance au sol par tick (m), l'invité le pose d'un coup au lieu de le faire glisser. */
	float EnemySnapM = 2.f;
	/** Comment les joueurs se trouvent (BSNetSessions::Make). */
	FString SessionService = FString(TEXT("direct"));
	/** Bornes de quantification des positions (m, repère du protocole). */
	FVector BoundsMin = FVector(-64.0, -16.0, -64.0);
	FVector BoundsMax = FVector(64.0, 48.0, 64.0);
	// Entrées
	int32 InputFramesPerPacket = 0;
	int32 InputPacketsPerSMax = 0;
	int32 ReliablePerSMax = 0;
	int32 InputStepBudgetMargin = 0;
	int32 InputMaxLeadTicks = 0;
	int32 JitterBufferTicks = 0;
	// PvP
	int32 PvpInterpDelayMs = 0;
	int32 PvpRewindMaxMs = 0;
	int32 PvpStateHz = 0;
	int32 PvpPingMs = 0;
	TArray<FString> PvpBotHeroes;
	// Prédiction
	TArray<FString> PredictionHeroes;
	float DeadzoneM = 0.f;
	float SmoothMaxM = 0.f;
	float KnockbackSmoothMaxM = 0.f;
	float SmoothKeep = 0.f;
	float BufferTarget = 0.f;
	int32 PredictionJitterTicks = 0;
	int32 HoldMaxTicks = 0;
	int32 CatchupAbove = 0;
	int32 UltGraceTicks = 0;
	/** Contact prédit d'une percée : marge (m) et avance (s) sur les répliques, montrées en retard. */
	float ContactMarginM = 0.f;
	float ContactLookaheadS = 0.f;
	float DilationGain = 0.f;
	float DilationMax = 0.f;

	/** Ticks par seconde de la simulation de l'hôte (ADR-0015). */
	static constexpr int32 TickHz = 60;
	static constexpr float TickMs = 1000.f / 60.f;

	/** Lit net.json aplati ; chaque clé absente ou valeur impossible est nommée dans Errors. Vrai si rien ne manque. */
	bool Load(const FBSFlatJson& Json, TArray<FString>& Errors);
	/** Data/coop.json : clé absente, valeur ci-dessus gardée. */
	bool LoadCoop(const FBSFlatJson& Json, TArray<FString>& Errors);
	/** Secondes en ticks de l'hôte (arrondi au plus proche). */
	static int32 Ticks(float Seconds);
};
