#pragma once

// Mise en scène de l'écran de fin du Débordement, SANS moteur : ma moitié de cour, face à mon Fanal. La victoire et la
// défaite se lisent sans le titre : qui est debout, Fanal allumé ou éteint, lumière chaude ou froide. ABSPvpEndStage
// l'applique. Réglages : unreal/BestSlayer/Data/pvp_fin.json. Calculs dans le repère de Godot, sorties en cm d'Unreal.

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"
#include "PvP/BSPvpEnd.h"
#include "PvP/BSPvpLobbyShow.h"

/** Place d'un héros sur l'image : px à droite du centre (base 1080p) à cette profondeur (m), tour depuis la caméra. */
struct BESTSLAYER_API FBSPvpEndPlace
{
	float Px = 0.f;
	float DepthM = 6.f;
	float TurnDeg = 0.f;
	/** À terre : un vaincu de mon équipe. */
	bool bDown = false;
};

/** Lumière, image et places d'un résultat. */
struct BESTSLAYER_API FBSPvpEndMood
{
	/** Énergies (unités de Godot) : face, contre-jour de chaque héros, nappe sur la tour. */
	float Key = 3.f, Rim = 6.f, Wash = 3.f;
	float Saturation = 1.f, Shade = 0.f, Vignette = 0.4f;
	/** Geste de victoire à cet instant (s) ; négatif : aucun. */
	float ClipS = -1.f;
	TArray<FBSPvpEndPlace> Places;
};

struct BESTSLAYER_API FBSPvpEndShowConfig
{
	/** Distance de la caméra au Fanal, angle depuis l'axe de la cour, hauteur de l'œil. */
	float FanalM = 26.f, AngleDeg = 22.f, EyeM = 0.42f;
	/** Inclinaison sur la scène nue, puis quand le tableau couvre le bas : les héros remontent, entiers au-dessus de lui. */
	float FovDeg = 40.f, PitchDeg = 0.f, TablePitchDeg = 0.f;
	/** Focale quand le tableau est là : plus large, la tour garde sa flèche. */
	float TableFovDeg = 40.f;
	/** Durée de la scène nue avant le tableau. */
	float TableDelayS = 2.2f;
	/** Durée du redressement. */
	float TableMoveS = 0.9f;
	/** Fanal à droite du centre : le titre tient la gauche. */
	float FanalPx = 190.f;
	float PushM = 0.5f, PushS = 9.f;
	float LightInS = 0.9f, KeyWhite = 0.6f;
	/** Le second vainqueur fait son geste après le premier (s). */
	float ClipGapS = 0.45f;
	/** Le titre et les noms attendent que la scène se soit posée (s). */
	float TitleDelayS = 0.6f;
	FString Flame = TEXT("#FFE6C4"), Moon = TEXT("#8A9BB4");
	/** Dans l'ordre d'EBSPvpEndResult. */
	FBSPvpEndMood Moods[3];
	static FBSPvpEndShowConfig Load(const IBSPvpNumbers& Data);
};

/** Un héros sur la scène de fin. */
struct BESTSLAYER_API FBSPvpEndActor
{
	int32 Slot = 0;
	bool bMine = false;
	bool bDown = false;
	FVector Feet = FVector(0.0, 0.0, 0.0);
	FVector Facing = FVector(1.0, 0.0, 0.0);
	FBSPvpLobbySpot Key;
	FBSPvpLobbySpot Rim;
};

class BESTSLAYER_API FBSPvpEndShow
{
public:
	/** Fanal : pied de MON Fanal au sol (x, z de Godot, m) ; le centre de la cour est l'origine. */
	// Les moitiés sont en miroir : la caméra aussi
	FBSPvpEndShow(const FBSPvpEndShowConfig& InCfg, EBSPvpEndResult InResult, const FVector2D& Fanal);

	/** Mouvements réduits : caméra fixe, déjà cadrée pour le tableau. */
	void SetMotion(bool bInMotion) { bMotion = bInMotion; }
	void Update(float Dt) { Age += Dt; }

	/** Part du tableau déjà entrée (0 à 1) : l'image se redresse avec lui. */
	void SetTable(float InTable) { Table = FMath::Clamp(InTable, 0.f, 1.f); }

	FBSPvpLobbyShow::FView View() const;
	/** Signe et nom au-dessus de chaque héros : décalage depuis le centre et hauteur (base 1080p). */
	FBSMenuPoint LabelAt(const FBSPvpEndActor& A) const { return PointAt(LabelPoint(A)); }
	/** Un point de la scène (cm depuis le centre de la cour) sur l'image. */
	FBSMenuPoint PointAt(const FVector& P) const;
	/** Au-dessus de sa tête ; à terre, au-dessus de son torse s'il est tombé en arrière. */
	static FVector LabelPoint(const FBSPvpEndActor& A);
	/** Emplacements montrés. Victoire : les deux gagnants. Défaite : les deux adversaires, puis les miens à terre. Égalité : les quatre. */
	static TArray<int32> Standing(EBSPvpEndResult Of, int32 LocalSlot);
	TArray<FBSPvpEndActor> Actors(int32 LocalSlot) const;
	/** Montée des lumières (0 à 1). */
	float LightK() const { return FMath::Clamp(Age / FMath::Max(Cfg.LightInS, 0.01f), 0.f, 1.f); }
	const FBSPvpEndMood& Mood() const { return Cfg.Moods[static_cast<int32>(Result)]; }
	bool TakesClip();
	/** Nappe de lumière au pied de la tour. */
	FVector WashPoint() const;

	const FBSPvpEndShowConfig Cfg;
	const EBSPvpEndResult Result;

private:
	/** Rayon de l'image, à plat, Px à droite du centre. */
	FVector Ray(float Px) const;
	FVector Eye = FVector(0.0, 0.0, 0.0);
	FVector Ahead = FVector(1.0, 0.0, 0.0);
	FVector Tower = FVector(0.0, 0.0, 0.0);
	bool bMotion = true;
	bool bClipDone = false;
	float Age = 0.f;
	float Table = 0.f;
};
