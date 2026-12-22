#pragma once

#include "CoreMinimal.h"
#include "Waves/BSWavePlacer.h"

/**
 * Portails tournants (rotating_gates.gd, prototype de la carte cachée `proto_portails`) : plusieurs portails s'ouvrent,
 * laissent sortir quelques groupes puis se referment ailleurs. Logique pure, mêmes tirages que Godot.
 */
class BESTSLAYER_API FBSWavePortals
{
public:
	enum class EState : uint8 { Warn, Open, Closing };

	struct FPortal
	{
		int32 Id = 0;
		EState State = EState::Warn;
		double Time = 0.0;
		double Life = 0.0;
		double MaxLife = 0.0;
		double Blocked = 0.0;
		int32 Groups = 0;
	};

	/** Changements à afficher après un pas. */
	struct FChanges
	{
		TArray<int32> Warn;
		TArray<int32> Open;
		TArray<int32> Close;
	};

	void Setup(const FBSWaveTables& Tables, bool bInEndless);
	const TArray<FVector2D>& GetPoints() const { return Points; }
	const TArray<FPortal>& GetPortals() const { return Portals; }
	bool IsRunning() const { return bRunning; }
	int32 GetTarget() const { return Target; }
	int32 MaxVisible() const;

	/** Début de vague : tire le nombre de portails visés et allume les premiers. Renvoie leurs indices. */
	TArray<int32> BeginWave(int32 Wave, const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground);
	/** Tous se referment, aucun ne se rouvre. Renvoie ceux qui commencent à se fermer. */
	TArray<int32> Stop();
	FChanges Step(double Dt, const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground);
	/** Portail ouvert sans héros proche, à tour de rôle ; −1 : le groupe attend. */
	int32 ReadyGate(const TArray<FVector2D>& Heroes);
	/** Un groupe est sorti du portail Id ; vrai s'il se referme. */
	bool NoteGroup(int32 Id);

private:
	int32 Choose(const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground) const;
	TArray<int32> Fill(const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground);
	bool HeroNear(int32 Id, const TArray<FVector2D>& Heroes, double Distance) const;

	FBSWavePortalTuning Tuning;
	TArray<FVector2D> Points;
	TArray<FPortal> Portals;
	TArray<int32> UsedThisWave;
	TArray<int32> UsedLastWave;
	/** Rang de la dernière ouverture de chaque point (0 : jamais). */
	TArray<int32> LastUsed;
	FBSWavePortalStep Tier;
	int32 OpenedCount = 0;
	int32 Target = 0;
	int32 Cursor = 0;
	bool bEndless = false;
	bool bRunning = false;
};
