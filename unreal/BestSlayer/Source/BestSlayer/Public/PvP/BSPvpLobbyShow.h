#pragma once

// Mise en scène du salon PvP, SANS moteur (portage de `src/ui/pvp/pvp_lobby_stage.gd`) : cadrage au pied de mon Fanal,
// places des quatre héros, lumières qui suivent le choix, embrasement et plongée du lancement. ABSPvpLobbyStage l'applique.
// Réglages : hud.json > pvp_menus > lobby > stage. Calculs dans le repère de Godot, sorties en cm d'Unreal.

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"

/** Réglages du décor du salon. */
struct BESTSLAYER_API FBSPvpLobbyShowConfig
{
	/** Caméra et point visé (m, repère de Godot) ; champ vertical en degrés. */
	FVector Camera = FVector(-27.0, 1.35, 0.8);
	FVector Aim = FVector(32.0, 3.4, 0.3);
	float FovDeg = 36.f;
	/** Places au sol (x, z) des emplacements 1 à 4. */
	FVector2D Places[4] = {FVector2D(-23.9, 0.5), FVector2D(21.5, -1.6), FVector2D(-23.6, -0.45), FVector2D(22.5, 2.2)};
	/** Part de tour vers la caméra : les miens, les adversaires. */
	float TurnMine = 0.8f, TurnTheirs = 0.f;
	float RimLight = 7.f, FocusLight = 5.f, UnfocusK = 0.35f;
	float FanalLight = 12.f, FanalRangeM = 34.f, FanalLightH = 8.f;
	float HaloM = 8.f, HaloH = 7.5f, HaloAlpha = 0.55f;
	float ChargeBoost = 1.6f, ChargeCreepM = 0.5f;
	float SwapS = 0.45f, SwapFlash = 1.5f;
	float IgniteS = 0.9f;
	/** Plongée : droite, haut, arrière (m), et champ ajouté (degrés). */
	FVector Dive = FVector(0.0, 0.4, -14.0);
	float DiveFovDeg = 14.f;
	/** Aplat d'un bot encore tiré au sort, et force de son liseré. */
	FString Silhouette = TEXT("#0b0c10");
	float SilhouetteRim = 0.55f;
	static FBSPvpLobbyShowConfig Load(const IBSPvpNumbers& Hud);
};

/** Projecteur posé une fois pour toutes sur un héros. */
struct BESTSLAYER_API FBSPvpLobbySpot
{
	FVector From = FVector(0.0, 0.0, 0.0);
	FVector To = FVector(0.0, 0.0, 0.0);
	float RangeM = 9.f;
	float HalfAngleDeg = 26.f;
};

/** Avancée de la mise en scène. */
class BESTSLAYER_API FBSPvpLobbyShow
{
public:
	/** Image de la caméra, en cm d'Unreal. */
	struct FView
	{
		FVector Eye = FVector(0.0, 0.0, 0.0);
		FVector Forward = FVector(1.0, 0.0, 0.0);
		float VerticalFovDeg = 36.f;
	};

	explicit FBSPvpLobbyShow(const FBSPvpLobbyShowConfig& InCfg);

	/** Réduire les mouvements : ni respiration, ni avancée, ni plongée. */
	void SetMotion(bool bInMotion) { bMotion = bInMotion; }
	/** Charge : avancée du maintien (0 à 1) ; Focused : emplacement mis en avant. */
	void Update(float Dt, float Charge, int32 Focused);
	/** Le héros de l'emplacement vient de changer : fondu d'échelle et rehaut de lumière. */
	void NoteSwap(int32 Slot) { Swap[Slot - 1] = 1.f; }
	/** Lancement : la caméra plonge vers la Brèche. */
	void Ignite();
	bool IsIgnited() const { return bIgnited; }

	FView View() const;
	/** Énergie (unités de Godot) de la lueur d'un Fanal. */
	float FanalEnergy(bool bMine) const;
	float FocusEnergy(int32 Slot) const { return Focus[Slot - 1]; }
	float Scale(int32 Slot) const;

	/** Emplacements 1 et 3 : les miens. */
	static bool IsMine(int32 Slot) { return Slot % 2 == 1; }
	/** Pieds du héros et sens de son regard, dans le monde. */
	FVector Feet(int32 Slot) const;
	FVector Facing(int32 Slot) const;
	FBSPvpLobbySpot FocusSpot(int32 Slot) const;
	FBSPvpLobbySpot RimSpot(int32 Slot) const;

	const FBSPvpLobbyShowConfig Cfg;

private:
	FVector Forward() const;
	bool bMotion = true;
	bool bIgnited = false;
	float TimeS = 0.f;
	float ChargeK = 0.f;
	float IgniteAge = 0.f;
	/** Avancée de la caméra au moment du lancement (m). */
	float CreepAt = 0.f;
	float Swap[4] = {0.f, 0.f, 0.f, 0.f};
	float Focus[4] = {0.f, 0.f, 0.f, 0.f};
};
