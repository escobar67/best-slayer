#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetEvents.h"

/** Zone de danger d'un boss telle qu'elle voyage : mètres et repère du protocole. */
struct BESTSLAYER_API FBSNetZone
{
	/** Forme d'une zone retirée. */
	static constexpr int32 Removed = -1;
	/** Dernière forme connue (EBSBossZoneShape : disque, couloir, anneau, corps balayé). */
	static constexpr int32 LastShape = 3;

	/** Identifiant réseau du boss, puis identifiant de la zone chez lui. */
	int32 Boss = 0;
	int32 Id = 0;
	int32 Shape = 0;
	int32 Seed = 0;
	FVector Center = FVector::ZeroVector;
	FVector Dir = FVector(0.0, 0.0, -1.0);
	float SizeA = 0.f;
	float SizeB = 0.f;
	FLinearColor Color = FLinearColor(1.f, 0.f, 0.f, 1.f);
	FString Attack;
	/** Remplissage (0 à 1) et sa vitesse (par seconde) : l'invité le fait avancer seul entre deux envois. */
	float Progress = 0.f;
	float Rate = 0.f;
	/** Dir tourne autour de la verticale (rad/s, sens du lacet d'Unreal) : les lunes de l'Astrarique, sans rien renvoyer. */
	float Spin = 0.f;

	/** Dir après Seconds de rotation. */
	FVector DirAfter(double Seconds) const;
	FBSNetEvent ToEvent() const;
	/** Faux si l'événement n'est pas une zone de boss bien formée. */
	static bool FromEvent(const FBSNetEvent& Event, FBSNetZone& Out);
};

/** Onde de choc d'un boss : l'invité la rejoue avec le même effet. Mètres et repère du protocole. */
struct BESTSLAYER_API FBSNetShock
{
	int32 Id = 0;
	FVector Center = FVector::ZeroVector;
	float R0 = 0.f;
	float R1 = 0.f;
	float Width = 0.f;
	float Crest = 0.f;
	float DurationS = 0.f;
	float AgeS = 0.f;
	/** L'onde s'arrête avant l'heure (boss vaincu). */
	bool bEnd = false;

	FBSNetEvent ToEvent() const;
	static bool FromEvent(const FBSNetEvent& Event, FBSNetShock& Out);
};

/**
 * Fissure ouverte par un Fissureur : l'invité la dessine au même endroit, avec la même annonce. Course du front et brûlure
 * viennent des données de l'ennemi, que les deux postes ont. Mètres et repère du protocole.
 */
struct BESTSLAYER_API FBSNetFissure
{
	/** Identifiant réseau du Fissureur, et forme de la crevasse. */
	int32 Foe = 0;
	int32 Seed = 0;
	FVector Origin = FVector::ZeroVector;
	FVector Dir = FVector(0.0, 0.0, -1.0);
	float Length = 0.f;
	float Width = 0.f;
	float WarnS = 0.f;

	FBSNetEvent ToEvent() const;
	static bool FromEvent(const FBSNetEvent& Event, FBSNetFissure& Out);
};

/**
 * Moment d'un ennemi que son état ne dit pas : allié au bout du fil du Soigneur, entaille du Rémanent, échange du Permutant,
 * coup (Strike) et jauge (Gauge) du bestiaire. Pour Strike, Other dit quel coup ; pour Gauge, combien.
 * Mètres et repère du protocole.
 */
struct BESTSLAYER_API FBSNetFoeMark
{
	enum EWhat { Wire, Echo, Swap, Strike, Gauge, WhatCount };

	int32 What = Wire;
	/** Identifiants réseau ; 0 pour une entaille dont l'Élite est déjà mort. Other : un nombre pour Strike et Gauge. */
	int32 Foe = 0;
	int32 Other = 0;
	/** Départ (pieds) et vecteur jusqu'à l'arrivée. */
	FVector Origin = FVector::ZeroVector;
	FVector Span = FVector::ZeroVector;
	float Width = 0.f;
	float WarnS = 0.f;

	FBSNetEvent ToEvent() const;
	static bool FromEvent(const FBSNetEvent& Event, FBSNetFoeMark& Out);
};

/**
 * État d'un ennemi dans un instantané (un octet) : phase, deuxième attaque en cours, plaques tombées, sursaut. Un état d'avant ces
 * ajouts se relit tel quel.
 */
struct BESTSLAYER_API FBSNetFoeState
{
	int32 Phase = 0;
	bool bLate = false;
	int32 LostPlates = 0;
	/** Il sursaute (coup reçu) : l'animation de l'invité le montre aussi. */
	bool bFlinch = false;

	int32 Pack() const { return (Phase & 7) | (bLate ? 8 : 0) | (FMath::Clamp(LostPlates, 0, 4) << 4) | (bFlinch ? 128 : 0); }
	static FBSNetFoeState Unpack(int32 State);
};

/** Coup d'un boss montré par ABSVfxWorld (BSNetBossStrikes). L'ordre est celui du protocole. */
enum class EBSNetStrike : uint8 { Impact, Feel, Furnace, FurnaceEnd, RamStart, RamCrash, Press, Sectors, Count };

/** Coup de boss qui vient de tomber : l'invité le rejoue avec la même fonction. Mètres et repère du protocole. */
struct BESTSLAYER_API FBSNetStrike
{
	/** Directions au plus (les cinq coulées de la Fournaise, et de la marge). */
	static constexpr int32 MaxDirs = 7;

	int32 Boss = 0;
	EBSNetStrike Kind = EBSNetStrike::Impact;
	FString Feel;
	FVector At = FVector::ZeroVector;
	float SizeA = 0.f;
	float SizeB = 0.f;
	float SizeC = 0.f;
	float Seconds = 0.f;
	TArray<FVector> Dirs;

	FBSNetEvent ToEvent() const;
	static bool FromEvent(const FBSNetEvent& Event, FBSNetStrike& Out);
};

/** Jauge de déséquilibre d'un boss, de 0 à 1. */
struct BESTSLAYER_API FBSNetStagger
{
	int32 Boss = 0;
	float Share = 0.f;

	FBSNetEvent ToEvent() const;
	static bool FromEvent(const FBSNetEvent& Event, FBSNetStagger& Out);
};

/**
 * Exécution d'un boss étourdi : où elle en est (EBSExecutionStep) et quel joueur la fait. L'hôte seul la décide ; l'invité tient le
 * même héros et rejoue le même geste, sans dégât.
 */
struct BESTSLAYER_API FBSNetExecution
{
	int32 Boss = 0;
	int32 Step = 0;
	/** Emplacement du héros ; -1 tant que personne ne l'a prise. */
	int32 Slot = -1;

	FBSNetEvent ToEvent() const;
	static bool FromEvent(const FBSNetEvent& Event, FBSNetExecution& Out);
};

/** Hôte : quand redire une jauge. Un coup se voit en un dixième de seconde ; vide et pleine partent tout de suite. */
struct BESTSLAYER_API FBSNetGaugeFeed
{
	static constexpr float Step = 0.01f;
	static constexpr int64 Every = 6;

	bool Due(float Share, int64 Tick);

private:
	float Sent = 0.f;
	int64 SentTick = -Every;
};

/**
 * Hôte : compare les zones présentes à ce que les invités savent déjà et n'envoie que ce qui change. Une zone part à son
 * apparition, une fois quand sa vitesse de remplissage est connue, puis seulement si elle bouge ou s'écarte de la prévision.
 */
class BESTSLAYER_API FBSNetZoneFeed
{
public:
	/** Écart toléré (m, part de remplissage), ticks pour mesurer la vitesse, et ticks au moins entre deux envois d'une zone. */
	static constexpr double MoveM = 0.1;
	static constexpr float ProgressSlack = 0.08f;
	static constexpr int64 RateTicks = 6;
	static constexpr int64 SendEvery = 3;

	/** Zones présentes à ce tick ; ajoute à Out les événements à envoyer. */
	void Scan(int64 Tick, const TArray<FBSNetZone>& Present, TArray<FBSNetEvent>& Out);
	/** Zones en cours telles que l'invité les verrait à ce tick : pour l'image d'un joueur qui revient. */
	TArray<FBSNetEvent> Present(int64 Tick) const;
	void Reset() { Known.Reset(); }
	int32 Num() const { return Known.Num(); }

private:
	struct FKnown
	{
		FBSNetZone Sent;
		int64 SentTick = 0;
		int64 FirstTick = 0;
		float FirstProgress = 0.f;
		bool bRated = false;
	};
	TArray<FKnown> Known;
};

/** Invité : zones de danger à montrer, remplies au rythme annoncé. */
class BESTSLAYER_API FBSNetZoneBoard
{
public:
	/** Vrai si l'événement était une zone (ajoutée, changée ou retirée). */
	bool Apply(const FBSNetEvent& Event);
	void Advance(float DeltaSeconds);
	/** Le boss a disparu : ses zones aussi. */
	void Forget(int32 Boss);
	void Reset() { Zones.Reset(); }
	/** Au-delà, un hôte malveillant ne remplit plus l'écran ni la mémoire. */
	static constexpr int32 Max = 96;
	const TArray<FBSNetZone>& All() const { return Zones; }

private:
	TArray<FBSNetZone> Zones;
};
