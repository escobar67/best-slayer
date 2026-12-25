#pragma once

// Règles du mode Entraînement, SANS moteur (practice_rules.gd, practice_panel.gd). Outil d'essai du créateur : boss invoqués à
// la demande, héros renforcé. Ces multiplicateurs ne sont pas de l'équilibrage ; ils passent par les mêmes modificateurs que
// les objets, sous la source « practice », et se retirent d'un coup.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/** Un modificateur de triche (couche « mult »). */
struct FBSPracticeMod
{
	FString Stat;
	float Value = 1.f;
};

/** Réglages du panneau, gardés d'une vie à l'autre. */
struct FBSPracticeCheats
{
	/** Aucun coup ne porte (BSTrainingHeroes) et l'ultime reste plein : damage_taken_mult s'arrête à 0,25, il ne suffit pas. */
	bool bInvincible = false;
	bool bFastCooldowns = false;
	int32 DamageMult = 1;
};

/** Dégâts par seconde sur cinq secondes : le total est relevé chaque seconde. */
class BESTSLAYER_API FBSPracticeMeter
{
public:
	static constexpr int32 WindowS = 5;
	/** Vrai quand la valeur affichée vient d'être recalculée. */
	bool Tick(float Dt, int64 TotalDealt);
	int32 GetDps() const { return Dps; }
	void Reset(int64 TotalDealt);

private:
	TArray<int64> Samples;
	float Clock = 0.f;
	int32 Dps = 0;
};

namespace BSPractice
{
	inline constexpr float FastCooldownMult = 0.3f;
	/** Protection après une relance (s). */
	inline constexpr float RespawnShieldS = 2.f;
	/** Attente avant la relance (s) : le coup fatal se lit. */
	inline constexpr float RespawnDelayS = 1.6f;

	/** Source des modificateurs : BSHeroStats la garde exacte, hors de la compression des bonus. */
	BESTSLAYER_API FString Source();
	/** Boss invocables, dans l'ordre du panneau et des raccourcis Ctrl 1 à 4. */
	BESTSLAYER_API TArray<FString> BossOrder();
	/** Ennemis à règle qu'on peut appeler, et leur nom sur le bouton. */
	BESTSLAYER_API TArray<FString> FoeOrder();
	BESTSLAYER_API FString FoeLabel(const FString& TypeId);
	/** Au plus autant d'ennemis debout ou en chemin : au-delà, l'entraînement devient une vague. */
	inline constexpr int32 MaxFoes = 4;
	inline constexpr bool FoeAllowed(int32 Present) { return Present < MaxFoes; }
	/** Palier suivant (Step = +1) ou précédent, en boucle ; ×1 si le palier est inconnu. */
	BESTSLAYER_API int32 DamageStep(int32 Current, int32 Step);
	/** Dégâts et recharges ; l'invincibilité n'est pas une stat. */
	BESTSLAYER_API TArray<FBSPracticeMod> Modifiers(const FBSPracticeCheats& Cheats);
	/** XP qui manque pour passer exactement au niveau suivant (≥ 1). */
	BESTSLAYER_API int32 XpToNextLevel(int32 Xp, int32 Needed);
	/** Place d'un renfort : la place voulue, écartée à ClearM m du héros et tenue à EdgeM m du centre ; contre un mur, de l'autre côté. */
	BESTSLAYER_API FVector2D AddPoint(const FVector2D& Wanted, const FVector2D& Hero, float ClearM, float EdgeM);
	/**
	 * Demi-côté du sol de combat des boss (m), comme en partie (wave_manager.gd > boss_arena_edge) : celui de la carte
	 * (arena_maps.json), sinon celui des vagues, sinon HalfSizeM + 3.
	 */
	BESTSLAYER_API float BossEdge(const FBSFlatJson& Maps, const FBSFlatJson& Waves, const FString& MapId, float HalfSizeM);
	/** Demi-côté (m) où un boss ou un héros peut être posé : à SpawnMarginM du bord des boss ou du sol jouable, le plus court des deux. */
	inline constexpr float SpawnMarginM = 4.f;
	BESTSLAYER_API float SpawnEdge(float BossEdgeM, float HalfSizeM);
	/** Arène sans fiche (l'observatoire) : ni le sol jouable ni le bord des boss ne dépassent GroundHalfM ; 0 : rien ne change. */
	BESTSLAYER_API void KeepOnGround(float GroundHalfM, float& HalfSizeM, float& BossEdgeM);
	/** Outil de développement : absent des versions publiées. */
	BESTSLAYER_API bool Available(bool bShipping);
}
