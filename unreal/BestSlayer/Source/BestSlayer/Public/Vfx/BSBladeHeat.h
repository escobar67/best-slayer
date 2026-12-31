#pragma once

#include "CoreMinimal.h"

struct FBSAaaAura;
class FBSFlatJson;

/** Lame du Fantassin qui monte en puissance (vfx.json > blade_heat) : une lecture du combo, jamais un dégât de plus. */
struct BESTSLAYER_API FBSBladeHeatLook
{
	bool bEnabled = false;
	/** Chaleur prise par chaque coup du combo, 0 à 1. */
	TArray<float> Levels;
	/** Force de l'entaille de chaque coup ; 1 : comme avant. */
	TArray<float> BuildUp;
	/** Teinte de la lame tiède ; le blanc n'arrive qu'avec le dernier coup. */
	FLinearColor Tint = FLinearColor(1.f, 1.f, 1.f);
	/** Ajouts à chaleur 1, en parts du repos (Fill : force de l'éclat qui remplit la lame). */
	float AuraAdd = 0.f, WidthAdd = 0.f, FillAdd = 0.f, FillCm = 0.f;
	/** Éclats brefs d'un coup et du dernier, puis leur demi-vie (s). */
	float StrikeFlash = 0.f, ReleaseFlash = 0.f, FlashHalfS = 0.05f;
	/** Temps tenu puis demi-vie du refroidissement (s) : combo en cours, puis dernier coup. */
	float HoldS = 0.7f, CoolHalfS = 0.18f, ReleaseHoldS = 0.32f, ReleaseHalfS = 0.24f;
	int32 Embers = 0;
	float EmberGapS = 0.09f;
	/** Chaleur montrée au moins, quand le rebond a rempli l'arme (Q-06) : les deux jauges ne se contredisent pas. */
	float ReboundFloor = 0.f;
	/** Part de la lueur ajoutée qui s'efface quand un danger est annoncé tout près. */
	float CalmShare = 0.f;

	void Load(const FBSFlatJson& Json, const FString& Prefix);
	/** Force de l'entaille du coup Step ; 1 sans réglage, jamais plus en mode photosensible. */
	float Power(int32 Step, bool bGentle = false) const;
	/** Valeur du rang Step, la dernière au-delà ; Default si la liste est vide. */
	static float At(const TArray<float>& List, int32 Step, float Default);
};

/** Éclat de l'aura le long de la lame (cm depuis la garde) : une perle froide, la lame entière quand elle chauffe. */
struct BESTSLAYER_API FBSBladeFill
{
	float AtCm = 0.f, WidthCm = 7.f, Force = 0.f;
};

struct FBSCombatEventData;

/** Chaleur de la lame à cet instant. Logique pure : UBSAaaHeroLook la donne à l'aura, ABSAaaWorld lâche les braises. */
struct BESTSLAYER_API FBSBladeHeat
{
	FBSBladeHeatLook Look;
	/** Mode photosensible : ni éclat ni blanc soudain au dernier coup, la lame reste turquoise. */
	bool bGentle = false;

	/** Événement du combat : un coup simple du combo qui commence à frapper chauffe la lame, le reste ne fait rien. */
	void Hear(const FBSCombatEventData& Event);
	/** Un coup simple du combo part ; bRelease : le dernier, la lame éclate puis retombe. */
	void Strike(int32 Step, bool bRelease);
	/** Rebound et Calm, 0 à 1 : chaleur du rebond, danger annoncé tout près. */
	void Tick(float Dt, float Rebound, float Calm);
	void Reset();
	/** Vrai une fois par braise à lâcher. */
	bool TakeEmber();

	/** Chaleur seule, 0 à 1, sans l'éclat. */
	float GetHeat() const { return Shown; }
	/** Chaleur et éclat, adoucis près d'un danger : ce qui se voit. */
	float Glow() const { return (Shown + Flash) * Soft; }
	float AuraMult() const { return 1.f + Look.AuraAdd * Glow(); }
	float WidthMult() const { return 1.f + Look.WidthAdd * Glow(); }
	/** L'éclat qui court (PearlCm) s'élargit et se pose au milieu de la lame. */
	FBSBladeFill Fill(float PearlCm, const FBSAaaAura& Aura) const;
	/** Teintes de l'aura : tiède, elle vire à Tint ; pleine, elle blanchit. */
	FLinearColor Warm(const FLinearColor& Rest) const;
	/** Cœur de l'aura : blanc au repos, il prend la teinte pendant la montée et ne redevient blanc qu'au dernier coup. */
	FLinearColor Core(const FLinearColor& Rest) const;

private:
	float Heat = 0.f, Shown = 0.f, Flash = 0.f, Soft = 1.f;
	/** Chaleur du coup en cours : une lame encore blanche y redescend vite quand un combo repart. */
	float Goal = 0.f;
	float Hold = 0.f, Half = 0.2f;
	float EmberIn = 0.f;
	int32 EmbersLeft = 0;
	bool bEmberDue = false;
};
