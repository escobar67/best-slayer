#pragma once

#include "CoreMinimal.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpMatchConfig.h"
#include "Waves/BSWaveCompose.h"
#include "Waves/BSWavePlacer.h"
#include "Waves/BSWaveSchedule.h"

class FBSGameRng;

/** Un monstre de vague à annoncer dans une moitié. */
struct BESTSLAYER_API FBSPvpWaveOrder
{
	FBSWaveEntry Entry;
	EBSPvpTeam Zone = EBSPvpTeam::Rouge;
	/** Sa vague : PV et dégâts, même si la moitié en est déjà à la suivante. */
	int32 Wave = 1;
	FVector2D At = FVector2D::ZeroVector;
};

/** Ce que le rythme doit savoir du monde pour un pas ; tableaux indexés par BSPvpTeams::Index. */
struct BESTSLAYER_API FBSPvpPacerInput
{
	/** Places libres de la moitié : plafond − vivants (envois compris, boss exclu) − annoncés. */
	int32 Room[2] = {0, 0};
	/** Monstres de la vague en cours de la moitié : vivants, puis annoncés (envois exclus). */
	int32 AliveOfWave[2] = {0, 0};
	int32 AnnouncedOfWave[2] = {0, 0};
	/** Héros vivants, et la moitié de chacun (même ordre). */
	TArray<FVector2D> LivingHeroes;
	TArray<EBSPvpZone> HeroZones;
	TArray<FVector2D> Hazards;
	/** Taille de la plus grande équipe (1 ou 2). */
	int32 TeamSize = 1;
	const IBSWaveGround* Ground = nullptr;
	FBSGameRng* WavesRng = nullptr;
	FBSGameRng* SpawnsRng = nullptr;
};

/** Ce qui s'est passé pendant un pas. */
struct BESTSLAYER_API FBSPvpPacerOutput
{
	struct FStarted
	{
		EBSPvpTeam Zone = EBSPvpTeam::Rouge;
		int32 Wave = 0;
		FString Special;
	};
	struct FCleared
	{
		EBSPvpTeam Zone = EBSPvpTeam::Rouge;
		int32 Wave = 0;
	};
	TArray<FBSPvpWaveOrder> Orders;
	TArray<FStarted> Started;
	TArray<FCleared> Cleared;
	/** Centre de chaque groupe annoncé : son d'arrivée. */
	TArray<FVector2D> GroupCenters;
};

/**
 * Rythme des vagues du Débordement (portage de `pvp_wave_pacer.gd` ; GDD multijoueur-pvp.md D2 R2) : chaque équipe joue
 * ses vagues à SON rythme, mais les deux reçoivent les MÊMES. Une moitié vidée passe à la suite `early_break_s` après ;
 * une moitié qui traîne la reçoit quand même au bout de `wave_duration + break_time`.
 * Logique pure : FBSPvpMatch tient les vivants et les annoncés, et fait apparaître les ordres.
 */
class BESTSLAYER_API FBSPvpWavePacer
{
public:
	FBSPvpWavePacer() = default;
	FBSPvpWavePacer(const FBSWaveTables& InTables, const FBSDebordementConfig& InDeb, const FBSPvpMatchConfig& InMatch, float InHalf)
		: Tables(InTables), Deb(InDeb), Match(InMatch), Half(InHalf) {}

	/** Vague 1 dans les deux moitiés. */
	void Begin(const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out);
	/** Un pas : au plus un groupe par moitié, puis moitié vidée, puis vague suivante. */
	void Step(float Dt, const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out);

	int32 Wave(EBSPvpTeam Zone) const;
	/** Invité : vague reçue de l'hôte. */
	void Show(EBSPvpTeam Zone, int32 InWave) { Zones[Zone == EBSPvpTeam::Rouge ? 0 : 1].Wave = InWave; }
	/** Vague la plus avancée : boss commun, statistiques. */
	int32 MaxWave() const;
	/** File vide et plus rien d'annoncé pour la vague en cours. */
	bool DoneSpawning(EBSPvpTeam Zone, int32 AnnouncedOfWave) const;
	int32 Queued(EBSPvpTeam Zone) const;
	/** Vague spéciale en cours de la moitié ; vide sinon. */
	const FString& Special(EBSPvpTeam Zone) const;
	/** Plafond de vivants d'une moitié à cet instant. */
	int32 MaxAlive(EBSPvpTeam Zone, float ClockS, int32 TeamSize) const;

	/** Point écarté des héros présents dans la moitié, puis replié dans celle-ci. */
	FVector2D ReleaseSpot(EBSPvpTeam Zone, const FVector2D& Point, const FBSPvpPacerInput& In) const;

	/** Faut-il lancer la vague suivante ? ClearS < 0 : moitié pas encore vide. */
	static bool NextDue(float AgeS, float ClearS, float EarlyS, float MaxS);

private:
	struct FDrawn
	{
		TArray<FBSWaveEntry> Queue;
		FString Special;
	};
	struct FZone
	{
		int32 Wave = 0;
		float Age = 0.f;
		float ClearAge = -1.f;
		float GroupTimer = 0.f;
		TArray<FBSWaveEntry> Queue;
	};
	void Next(EBSPvpTeam Zone, const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out);
	/** Nombre de monstres annoncés par ce pas. */
	int32 SpawnStep(EBSPvpTeam Zone, float Dt, const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out);

	FBSWaveTables Tables;
	FBSDebordementConfig Deb;
	FBSPvpMatchConfig Match;
	float Half = 40.f;
	FZone Zones[2];
	/** Vagues déjà tirées (indice = vague − 1) : la seconde équipe rejoue la même. */
	TArray<FDrawn> Drawn;
	FBSSpecialStreak Streak;
	int32 AnchorCursor = 0;
};
