#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/**
 * Gestes d'objets (cartes croisées, mutations de forge, braises) : un déclencheur du héros, une condition, une forme qui
 * frappe, un gain. Chaque geste s'écrit dans `loot_items.json > gestes.<id>`, sans code ; sans cette section, aucun geste
 * n'existe et le jeu est celui de Godot. Un objet ou une mutation le porte par son `special` = l'id du geste.
 *
 * Règles : aucun hasard ; l'id commence par « geste_ » (étiquette du coup : il ne compte jamais comme une attaque) ; une
 * mort causée par un geste ne relance aucun geste d'élimination.
 */
struct BESTSLAYER_API FBSItemGesture
{
	enum class EOn : uint8
	{
		/** Frappe d'attaque qui touche : une par geste d'arme, qu'elle touche un ennemi ou dix. */
		Attack,
		/** Coup du kit dont l'étiquette est dans Tags (compétence, ultime, lames…). */
		Kit,
		Finisher, Skill, DashStart, DashEnd, Kill,
		/** Coup reçu, hors brûlures. */
		Hurt
	};
	enum class EShape : uint8
	{
		None, Burst,
		/** Lame droite dans l'axe du coup. */
		Line,
		/** Count lames, SpreadDeg degrés entre deux voisines. */
		Fan,
		/** Croix centrée sur le point : deux lames de Length m. */
		Cross,
		/** Trace du dash, de son départ à son arrivée. */
		Path,
		/** Du point touché jusqu'au héros, là où il est quand le geste part. */
		Back
	};
	enum class EAt : uint8 { Hero, Blow, Front };

	FString Id;
	FString Color = TEXT("#ffffff");
	FString Sound;
	EOn On = EOn::Attack;
	TArray<FString> Tags;
	int32 Every = 1;
	int32 CooldownTicks = 0;
	/** Seulement dans ce délai après un dash ou une compétence (0 = toujours), une seule fois par dash ou compétence. */
	int32 AfterDashTicks = 0;
	int32 AfterSkillTicks = 0;
	/** Seulement sous cette part des PV max ; 0 = toujours. */
	float BelowHealth = 0.f;

	EShape Shape = EShape::None;
	EAt At = EAt::Hero;
	/** Les frappes suivantes partent du héros, où qu'il soit. */
	bool bFollow = false;
	float Ahead = 0.f;
	float Radius = 0.f;
	float Length = 0.f;
	float HalfWidth = 0.f;
	int32 Count = 1;
	float SpreadDeg = 0.f;
	float Damage = 0.f;
	/** Dégâts ajoutés par point d'armure du héros. */
	float ArmorRatio = 0.f;
	float Knockback = 0.f;
	/** Vitesse d'attraction vers le centre (m/s) ; la dernière frappe, elle, garde Knockback s'il y en a plusieurs. */
	float Pull = 0.f;
	float Stun = 0.f;
	/** Duel : dégâts multipliés quand la frappe ne trouve qu'un ennemi. Foule : part ajoutée par ennemi de plus dans la frappe, 5 au plus. */
	float AloneMult = 1.f;
	float CrowdAdd = 0.f;
	int32 DelayTicks = 0;
	int32 Pulses = 1;
	int32 IntervalTicks = 0;
	float LastMult = 1.f;
	/** Part des coups reçus mise de côté, rendue en dégâts au prochain déclenchement ; StoreCap = plafond. */
	float StoreRatio = 0.f;
	float StoreCap = 0.f;

	/** Gains du héros au déclenchement. Heal : part des PV max. */
	float Heal = 0.f;
	float Ward = 0.f;
	int32 WardTicks = 0;
	float CutSkill = 0.f;
	float CutDash = 0.f;
	/** Ce héros gagne DashFor s de dash à la place du reste de compétence : la sienne a un plancher de recharge. */
	FString DashHero;
	float DashFor = 0.f;
	bool bResetDash = false;
	float Shake = 0.f;
	/** Force ajoutée par exemplaire porté au-delà du premier (1 = double). */
	float Stack = 1.f;

	/** Force de la frappe selon le nombre d'ennemis qu'elle trouve. */
	float Reach(int32 Found) const { return Found <= 1 ? AloneMult : 1.f + CrowdAdd * static_cast<float>(FMath::Min(Found - 1, 5)); }
	float Power(int32 Worn) const { return Worn <= 0 ? 0.f : 1.f + static_cast<float>(Worn - 1) * Stack; }
	static bool IsGestureTag(const FString& Tag) { return Tag.StartsWith(TEXT("geste_")); }
	/** Lit `gestes` dans l'ordre du fichier ; une valeur inconnue est une erreur nommée. */
	static bool LoadAll(const FBSFlatJson& LootItems, TArray<FBSItemGesture>& Out, TArray<FString>& OutErrors);
};

/** Mémoire des gestes d'un héros, sur son horloge. */
struct BESTSLAYER_API FBSItemGestureState
{
	struct FOne
	{
		int32 Counter = 0;
		int32 ReadyTick = 0;
		float Stored = 0.f;
		/** Numéro du dash ou de la compétence déjà dépensé. */
		int32 SpentWindow = 0;
	};
	struct FPending
	{
		int32 Gesture = 0;
		FVector Point = FVector(0, 0, 0);
		FVector From = FVector(0, 0, 0);
		FVector Dir = FVector(1, 0, 0);
		int32 NextTick = 0;
		int32 Left = 1;
		float Bonus = 0.f;
	};
	TArray<FOne> Each;
	TArray<FPending> Pending;
	int32 DashTick = -100000;
	int32 SkillTick = -100000;
	/** Numéros des dernières frappes comptées par les gestes « tous les N coups » : deux vols peuvent se croiser. */
	static constexpr int32 BlowMemory = 6;
	int32 Blows[BlowMemory] = {};
	int32 NextBlow = 0;
	/** Vrai la première fois qu'une frappe est vue ; une frappe sans numéro (0) compte à chaque fois. */
	bool Count(int32 Blow);
	int32 Dashes = 0;
	int32 Skills = 0;
	/** Gestes partis depuis la création (tests, simulation). */
	int32 Fired = 0;
};
