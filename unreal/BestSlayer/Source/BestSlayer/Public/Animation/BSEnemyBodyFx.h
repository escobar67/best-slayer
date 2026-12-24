#pragma once

#include "CoreMinimal.h"

/**
 * Corps visuel d'un ennemi : bascule et recul au coup, mise en scène de la mort, variante d'aspect. Logique pure,
 * portage de feedback_service.gd (_hit_react, _hit_recoil), hit_recoil_model.gd, crowd_variety.gd > death_plan,
 * enemy_variety.gd (look, death_style, death_params) et enemy_animator.gd > _stage_death.
 * Réglages : `assets/data/feedback.json > hit_react`, `> hit_common > recoil`, `> crowd_variety > death, death_styles,
 * looks`. Présentation seule : rien ici ne touche la capsule, les collisions, les dégâts ni le hasard de partie.
 * Repère : celui du modèle Godot (−Z = devant, +X = droite, +Y = haut), comme FBSEnemyPose.
 */

/** `hit_react` (bascule, rad) et `hit_common > recoil` (recul, m). Clé absente : la réaction correspondante est coupée. */
struct BESTSLAYER_API FBSHitBodyConfig
{
	bool bReact = false;
	float ReactLight = 0.15f;
	float ReactHeavy = 0.15f;
	float ReactArea = 0.15f;
	float ReactInS = 0.04f;
	float ReactBackS = 0.26f;
	bool bRecoil = false;
	float RecoilLight = 0.f;
	float RecoilHeavy = 0.f;
	float RecoilArea = 0.f;
	float RecoilLift = 0.f;
	float RecoilEliteMult = 0.5f;
	float RecoilMaxM = 0.25f;
	float RecoilInS = 0.04f;
	float RecoilBackS = 0.16f;
	/** `impact > heavy_tags` : étiquettes de coup traitées comme lourdes (finisher, plongeon…), en plus du crit et du renforcé. */
	TArray<FString> HeavyTags;
	/** Le coup compte-t-il comme lourd pour la bascule et le recul (feedback_service.gd > _hit_react, _hit_recoil) ? */
	bool IsHeavy(bool bCritOrEmpowered, const FString& Tag) const { return bCritOrEmpowered || (!Tag.IsEmpty() && HeavyTags.Contains(Tag)); }
};

/** Façons de mourir (enemy_variety.gd > DEATH_STYLES), dans cet ordre : le tirage en dépend. */
enum class EBSDeathStyle : uint8 { Chute, Avant, Projete, Agonie, Count };

/** `death_styles > styles > <style>` ; défauts = clé absente dans Godot. */
struct BESTSLAYER_API FBSDeathStyleParams
{
	float TipMult = 1.f;
	float SlideMult = 1.f;
	float TimeMult = 1.f;
	float SpinDeg = 0.f;
	float LiftM = 0.f;
	float HoldS = 0.4f;
	float ClipSlow = 0.3f;
	float ShakeM = 0.04f;
	float ShakeHz = 22.f;
};

/** `crowd_variety > death` (plan) et `> death_styles`. Poids négatif = style absent du tirage. */
struct BESTSLAYER_API FBSDeathConfig
{
	bool bPlan = false;
	float YawJitterDeg = 0.f;
	float SlideM = 0.f;
	float SlideHeavyM = 0.f;
	float SlideS = 0.25f;
	float TipMinDeg = 0.f;
	float TipMaxDeg = 0.f;
	float HeavyTipMult = 1.f;
	/** Ajout Unreal (absent de Godot, qui saute) : temps pour tourner la dépouille vers le coup et pour fondre la bascule en cours. */
	float TurnInS = 0.1f;
	float SettleS = 0.12f;
	bool bStyles = false;
	float HeavyWeights[4] = {-1.f, -1.f, -1.f, -1.f};
	float NormalWeights[4] = {-1.f, -1.f, -1.f, -1.f};
	FBSDeathStyleParams Styles[4];
};

/** Une variante de `crowd_variety > looks > types > <type>` : teinte sRGB (0..1), luminosité, rugosité, carrure. */
struct BESTSLAYER_API FBSLookVariant
{
	FString Name;
	FLinearColor Tint = FLinearColor::White;
	float Bright = 1.f;
	float RoughnessAdd = 0.f;
	float Wide = 1.f;
	float Tall = 1.f;
};

/** `crowd_variety > looks` pour un type d'ennemi. */
struct BESTSLAYER_API FBSLooksConfig
{
	bool bEnabled = false;
	float SizeJitter = 0.f;
	TArray<FBSLookVariant> Variants;
};

struct BESTSLAYER_API FBSEnemyBodyConfig
{
	FBSHitBodyConfig Hit;
	FBSDeathConfig Death;
	FBSLooksConfig Looks;
};

/** Aspect d'une instance : Tint multiplie la couleur (sRGB, peut dépasser 1), Scale = (large, haut, large) du modèle. */
struct BESTSLAYER_API FBSEnemyLook
{
	FString Name;
	FLinearColor Tint = FLinearColor::White;
	float RoughnessAdd = 0.f;
	FVector Scale = FVector(1.0, 1.0, 1.0);

	bool IsNeutral() const { return Name.IsEmpty() && (Scale - FVector(1.0, 1.0, 1.0)).SizeSquared() < 1e-12; }
	/** Teinte pour le paramètre Tint d'Unreal (linéaire), comme albedo_color de Godot converti par le shader. */
	FLinearColor LinearTint() const;
};

/** Plan de mort (crowd_variety.gd > death_plan) : Yaw (rad, autour de +Y Godot), Push (x, z), Slide (m), Tip (rad). */
struct BESTSLAYER_API FBSDeathPlan
{
	float Yaw = 0.f;
	FVector2D Push = FVector2D(0.0, 0.0);
	float SlideM = 0.f;
	float Tip = 0.f;
	float SlideS = 0.f;
};

/** État de la dépouille à un instant : lacet (rad), bascule (0..1 de l'avancée, valeur cible Tip), glissade (x, z monde Godot, m), hauteur (m), secousse (x, z du modèle, m), allure du clip. */
struct BESTSLAYER_API FBSCorpseFrame
{
	float Yaw = 0.f;
	float TipK = 0.f;
	FVector2D Slide = FVector2D(0.0, 0.0);
	float Lift = 0.f;
	FVector2D Shake = FVector2D(0.0, 0.0);
	float ClipRate = 1.f;
};

namespace BSEnemyBodyFx
{
	BESTSLAYER_API const char* StyleKey(EBSDeathStyle Style);

	/** enemy_variety.gd > look : variante tirée par l'identifiant, ±SizeJitter de taille. Neutre sans variantes. */
	BESTSLAYER_API FBSEnemyLook Look(const FBSLooksConfig& Cfg, int64 Id);

	/** enemy_variety.gd > death_style : tirage pondéré dans HeavyWeights ou NormalWeights ; Chute si rien n'est réglé. */
	BESTSLAYER_API EBSDeathStyle DeathStyle(const FBSDeathConfig& Cfg, int64 Id, bool bHeavy);

	/** crowd_variety.gd > death_plan. Push et Facing : à plat (x, z) du repère Godot ; Push = de l'origine du coup vers la cible. */
	BESTSLAYER_API FBSDeathPlan DeathPlan(const FBSDeathConfig& Cfg, int64 Id, const FVector2D& Push, const FVector2D& Facing, bool bHeavy);

	/** feedback_service.gd > _hit_react : bascule visée (X = tangage, + = buste en arrière ; Y = roulis, + = vers la gauche). */
	BESTSLAYER_API FVector2D ReactLean(const FBSHitBodyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bArea);

	/** hit_recoil_model.gd > offset, dans le repère du modèle : recul à plat dans le sens du coup + sursaut `lift`. */
	BESTSLAYER_API FVector RecoilOffset(const FBSHitBodyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bArea, bool bElite);

	/** Courbes des Tween de Godot (TRANS_BACK, TRANS_CUBIC, TRANS_QUAD), t dans [0, 1]. */
	BESTSLAYER_API float BackOut(float T);
	BESTSLAYER_API float CubicOut(float T);
	BESTSLAYER_API float QuadOut(float T);
	BESTSLAYER_API float QuadIn(float T);
}

/** Bascule et recul d'un ennemi touché : aller linéaire depuis la pose en cours, retour avec rebond (TRANS_BACK). */
class BESTSLAYER_API FBSHitBody
{
public:
	/** Un coup d'un héros : PushLocal = du frappeur vers l'ennemi, repère du modèle. Remplace la réaction en cours. */
	void Kick(const FBSHitBodyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bArea, bool bElite);
	void Tick(float Dt);
	/** Bascule (rad) : X tangage, Y roulis. */
	FVector2D GetLean() const { return FVector2D(Lean.Value.X, Lean.Value.Y); }
	/** Recul (m, repère du modèle). */
	FVector GetOffset() const { return Recoil.Value; }
	bool IsIdle() const { return !Lean.bActive && !Recoil.bActive; }

private:
	struct FChannel
	{
		FVector From = FVector::ZeroVector;
		FVector Peak = FVector::ZeroVector;
		FVector Value = FVector::ZeroVector;
		float Age = 0.f;
		float InS = 0.04f;
		float BackS = 0.2f;
		bool bActive = false;
		void Start(const FVector& Target, float In, float Back);
		void Tick(float Dt);
	};
	FChannel Lean;
	FChannel Recoil;
};

/** Mise en scène d'une dépouille (enemy_animator.gd > _stage_death), lue à chaque image depuis l'instant de la mort. */
class BESTSLAYER_API FBSCorpseStage
{
public:
	/** VisualScale : taille du corps (soulèvement du « projeté »). Sans plan ni style : neutre. */
	static FBSCorpseStage Make(const FBSDeathConfig& Cfg, int64 Id, const FVector2D& Push, const FVector2D& Facing, bool bHeavy,
		float VisualScale);

	FBSCorpseFrame At(float T) const;
	/** Temps ajouté avant la fin de la chute (agonie : geste ralenti), à ajouter à la durée du clip. */
	float ExtraFallS() const { return Extra; }
	EBSDeathStyle GetStyle() const { return Style; }
	float GetTip() const { return Tip; }
	float GetSlide() const { return Slide; }
	const FBSDeathPlan& GetPlan() const { return Plan; }

private:
	FBSDeathPlan Plan;
	EBSDeathStyle Style = EBSDeathStyle::Chute;
	FVector2D Push = FVector2D(0.0, 0.0);
	float Yaw = 0.f;
	float Slide = 0.f;
	float SlideS = 0.25f;
	float Tip = 0.f;
	float Delay = 0.f;
	float Extra = 0.f;
	float Lift = 0.f;
	float Slow = 1.f;
	float ShakeM = 0.f;
	float ShakeHz = 0.f;
};
