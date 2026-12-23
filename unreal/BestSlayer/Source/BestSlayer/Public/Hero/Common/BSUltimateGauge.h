#pragma once

#include "CoreMinimal.h"

/**
 * Jauge d'ultime d'un héros (GDD Héros & compétences R4, F2), portée de `src/gameplay/player/ultimate_gauge.gd`.
 * Logique pure, sans moteur. Gains lus dans `heroes/<id>.json > ultimate` : `gain_hit` (par ennemi touché), `gain_kill`,
 * `gain_burst`, `gain_interrupt`, `gain_per_5_damage_taken` ; plafond `charge_max`. Les coups de l'ultime (étiquettes
 * `ultimate.tags`) ne remplissent pas la jauge. Elle ne se vide jamais seule et se garde à la mort.
 */
class BESTSLAYER_API FBSUltimateGauge
{
public:
	/** Tranche de dégâts subis qui rapporte `gain_per_5_damage_taken` (F2). */
	static constexpr float DamageSlice = 5.f;

	float Charge = 0.f;
	float MaxCharge = 100.f;
	float GainHitValue = 0.f;
	float GainKillValue = 0.f;
	float GainBurstValue = 0.f;
	float GainInterruptValue = 0.f;
	float DamageGain = 0.f;
	/** Étiquettes des coups de l'ultime (ne remplissent pas la jauge). */
	TArray<FString> UltimateTags;
	/** Part des gains pris sur les monstres : touches, victimes, dégâts subis (Débordement : ult_monster_gain_mult). */
	float MonsterMult = 1.f;

	/** Événements de gain (Godot GAIN_KEYS). */
	enum class EEvent : uint8 { Hit, Kill, Burst, Interrupt };

	/** Réglages du bloc `ultimate` ; la charge est ramenée sous le nouveau plafond (jamais sous 1). */
	void Configure(float InChargeMax, float InGainHit, float InGainKill, float InGainBurst, float InGainInterrupt,
		float InGainPer5DamageTaken, const TArray<FString>& InTags);

	/** Gain pour Count occurrences d'un événement ; renvoie le gain réel. */
	float Gain(EEvent Event, int32 Count = 1);
	/** Gain d'un événement × Mult (Débordement : monstres × ult_monster_gain_mult). */
	float GainScaled(EEvent Event, float Mult);
	/** Coup porté : ignoré si son étiquette est celle de l'ultime. */
	float GainHit(const FString& Tag);
	/** La prochaine touche a frappé un héros adverse (PvP) : le mode de jeu a déjà donné son gain, GainHit la saute. */
	void SkipNextHit() { bSkipHit = true; }
	/** Dégâts subis : + gain par tranche complète de 5, le reste est gardé. */
	float TakeDamage(float Amount);
	/** Ajout brut, plafonné ; renvoie le gain réel. */
	float Add(float Amount);

	bool IsFull() const { return Charge >= MaxCharge; }
	float Ratio() const { return Charge / MaxCharge; }
	/** Vide la jauge si elle est pleine (lancement de l'ultime) ; faux sans rien changer sinon. */
	bool Consume();
	/** Fixe la valeur, bornée à [0 ; plafond]. */
	void SetCharge(float Value);
	/** Fin de partie : jauge à 0 et reliquat de dégâts oublié. */
	void Reset();

	/** Vrai à l'appel qui suit le remplissage (une seule fois) : HUD, son « jauge pleine ». */
	bool ConsumeFilledSignal();

private:
	float EventValue(EEvent Event) const;
	float DamageAcc = 0.f;
	bool bFilledSignal = false;
	bool bSkipHit = false;
};
