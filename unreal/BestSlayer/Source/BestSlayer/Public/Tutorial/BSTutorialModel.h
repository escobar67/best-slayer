#pragma once

// Règles du tutoriel, SANS moteur (tutorial_model.gd, `assets/data/tutorial.json`) : liste d'actions à réussir, exercice de
// la zone rouge, touches montrées, cartes d'exemple. Le décor et le héros sont dans BSTutorialStage.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hub/BSHubMoves.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuPause.h"

/** Ce qu'une étape enseigne : la couleur du cran reprend le code couleur du jeu. */
enum class EBSTutorialLesson : uint8 { Kit, Danger, Reward, Rift };

/** Une action à réussir (`checklist`). */
struct FBSTutorialGoal
{
	FString Id;
	/** Clé de traduction (« tuto.goal.move »). */
	FString Label;
	FString Event;
	float Amount = 1.f;
	/** Actions dont on montre la touche. */
	TArray<FString> Actions;
	float Progress = 0.f;
	bool bDone = false;
};

/** Une entrée du bandeau de touches (`keys`). */
struct FBSTutorialKeyRow
{
	FString Label;
	TArray<FString> Actions;
};

/** `assets/data/tutorial.json`, positions en mètres dans le plan de Godot (x à droite, z vers le sud). */
struct FBSTutorialConfig
{
	TArray<FBSTutorialGoal> Goals;
	TArray<FBSTutorialKeyRow> Keys;
	TArray<FVector2D> Dummies;
	TArray<FString> ForgeLines;
	TArray<FString> CardLines;
	TArray<FString> RiftLines;
	TArray<FString> CardRarities;
	FVector2D Cards = FVector2D(6.0, 3.0);
	FVector2D Rift = FVector2D(-6.0, 3.0);
	float ZoneRadius = 2.5f;
	float ZoneWindup = 1.2f;
	float ZoneInterval = 1.5f;
};

/** Étapes possibles pour ce héros : une pièce de kit absente ne bloque pas la liste. */
struct FBSTutorialKit
{
	bool bSkill = true;
	bool bUltimate = true;
};

/**
 * Étiquette à nommer pour un coup au mannequin : celle de l'enchaînement s'il y en a un (FBSHubMoves, comme au hub ;
 * training_dummy.gd > _move_name), sinon celle du coup. Un même coup qui touche plusieurs mannequins porte partout le même nom.
 */
class BESTSLAYER_API FBSTutorialMoves
{
public:
	/** Écart au plus entre deux mannequins touchés par le même coup (s). */
	static constexpr float SameSwingS = 0.12f;
	/** bReturnCut : le coup porte la Tranche de retour. */
	FString Read(const FString& Tag, bool bReturnCut, int32 Dummy, float Now);

private:
	FBSHubMoves Moves;
	FString LastTag;
	FString LastName;
	TArray<int32> Struck;
	float LastAt = -1.f;
};

/** Liste d'actions : chacune se valide une fois, dans n'importe quel ordre ; la consigne est la première pas encore faite. */
class BESTSLAYER_API FBSTutorialModel
{
public:
	/** Durée pendant laquelle l'action réussie reste affichée, cochée, avant la suivante (s). */
	static constexpr float DoneFlashS = 1.2f;

	void Reset(const FBSTutorialConfig& Config, const FBSTutorialKit& Kit = FBSTutorialKit());
	/** Enregistre Amount unités d'un événement ; vrai si une action vient d'être réussie. */
	bool Record(const FString& Event, float Amount = 1.f);
	int32 NumDone() const;
	int32 Num() const { return Goals.Num(); }
	bool IsComplete() const { return Goals.Num() > 0 && NumDone() == Goals.Num(); }
	const TArray<FBSTutorialGoal>& GetGoals() const { return Goals; }
	const FBSTutorialGoal* Goal(const FString& Id) const;
	/** Consigne à afficher ; nul quand tout est fait. */
	const FBSTutorialGoal* Current() const;
	bool IsCurrent(const FString& Id) const { const FBSTutorialGoal* G = Current(); return G != nullptr && G->Id == Id; }
	/** Dernière action réussie ; vide tant qu'aucune. */
	const FString& GetLastDone() const { return LastDone; }

private:
	TArray<FBSTutorialGoal> Goals;
	FString LastDone;
};

/** Exercice du télégraphe : calme, annonce sous le héros, impact. */
class BESTSLAYER_API FBSTutorialDrill
{
public:
	enum class EStep : uint8 { None, Announce, Strike };
	void Configure(float InWindup, float InInterval) { Windup = InWindup; Interval = InInterval; }
	/** Inactif : la zone en cours est annulée et le calme repart de zéro. */
	EStep Step(float Dt, bool bActive);
	bool IsWinding() const { return bWinding; }
	/** Avancée de l'annonce (0..1). */
	float Ratio() const { return bWinding && Windup > 0.f ? FMath::Clamp(Clock / Windup, 0.f, 1.f) : 0.f; }

private:
	float Windup = 1.2f;
	float Interval = 1.5f;
	float Clock = 0.f;
	bool bWinding = false;
};

namespace BSTutorial
{
	/** Un pas plus long que cela n'est pas de la marche (téléportation, relance) : il n'est pas compté (m). */
	inline constexpr float MaxStepM = 2.f;

	/** Lit tutorial.json ; les événements inconnus sont écartés. Faux si la liste est vide. */
	BESTSLAYER_API bool Parse(const FBSFlatJson& Json, FBSTutorialConfig& Out, TArray<FString>& Errors);
	BESTSLAYER_API bool KnownEvent(const FString& Event);
	/** Hors de la zone au moment de l'impact, distance au sol (m). */
	BESTSLAYER_API bool Dodged(const FVector2D& Center, const FVector2D& Hero, float RadiusM);
	/** Touches d'une action (« move_left » → « Q », manette « LB ») ; vide si inconnue. */
	BESTSLAYER_API FString KeyName(const FString& Action, bool bPad);
	using FKeySource = FString (*)(const FString& Action, bool bPad);
	/** Touches réglées par le joueur (action, manette) ; vide ou non posée : touches de départ en AZERTY. */
	BESTSLAYER_API void SetKeySource(FKeySource InSource);
	/** Touches d'une liste d'actions, sans doublon : ZQSD tient en une pastille, le stick aussi. */
	/** Même nom, dit dans une phrase (« Croix » plutôt que « A » sur une manette PlayStation) ; le dessin garde KeyName. */
	BESTSLAYER_API FString SpokenKey(const FString& Action, bool bPad);
	BESTSLAYER_API TArray<FString> KeyNames(const TArray<FString>& Actions, bool bPad);
	BESTSLAYER_API EBSTutorialLesson LessonOf(const FString& GoalId);
	/** Acier : gestes du héros ; rouge : danger ; or : récompense ; violet : Faille. */
	BESTSLAYER_API FBSMenuColor LessonColor(EBSTutorialLesson Lesson);
	/** Événements qu'un coup porté par le joueur sur un mannequin valide. */
	BESTSLAYER_API TArray<FString> EventsOfHit(const FString& Tag);
	/** Distance (m) à laquelle un combo lancé compte pour un mannequin : les croissants de Sévère portent jusque-là. */
	inline constexpr float ComboNearM = 8.f;
	/** Écart (degrés) toléré entre la visée et le mannequin : l'épaule de la caméra décale la visée de près. */
	inline constexpr float ComboAimDeg = 60.f;
	/**
	 * Le coup lancé finit un combo vers un mannequin proche. Le finisher de Sévère s'écarte et rate la cible de près (choix D-03) :
	 * attendre qu'il touche bloquait la leçon.
	 */
	BESTSLAYER_API bool ClosesCombo(int32 Step, bool bFinisher, double DistanceM, float AimOffDeg);
	/** Ce nom de touche dit que l'action n'en a pas (« à régler »). */
	BESTSLAYER_API bool IsUnset(const FString& KeyLabel);
	/** Bandeau « TOUCHÉ » : la touche du dash, ou le seul conseil s'il n'en a pas. */
	BESTSLAYER_API FString MissedPhrase(const FBSMenuTexts& Texts, bool bPad);
	/**
	 * Texte de la leçon. Quelques clés ont ici une phrase propre à Unreal, sans toucher à fr.po, commun avec le jeu Godot.
	 */
	BESTSLAYER_API FString Phrase(const FBSMenuTexts& Texts, const FString& Key);
	/** Ligne de l'autel : niveaux gardés en réserve (touche à presser) ou partie mise en pause, selon le réglage. */
	/** Après les premiers choix d'un joueur neuf : où vont les suivants, et la touche. */
	BESTSLAYER_API FString ReservePhrase(bool bPad);
	BESTSLAYER_API FString CardPhrase(const FBSMenuTexts& Texts, const FString& Key, bool bReserve, bool bPad);

	/** Nom d'une technique réussie (`combo_cue` du héros : « charge_ready », « dash_followup »…) ; vide si Godot n'en dit rien. */
	BESTSLAYER_API FString ComboText(const FBSMenuTexts& Texts, const FString& Kind, bool bPad);
	/** Le même, avec la touche d'attaque réglée par le joueur. */
	BESTSLAYER_API FString ComboTextFor(const FBSMenuTexts& Texts, const FString& Kind, const FString& Attack);

	/** Premier objet de chaque rareté demandée, permis au héros (loot_items.json) ; Art : card_art.json. Déterministe. */
	BESTSLAYER_API TArray<FBSMenuPicked> SampleCards(const FBSFlatJson& Loot, const FBSFlatJson& Art, const FString& HeroId, const TArray<FString>& Rarities);
	/** Emblème d'un objet (chemin relatif à assets/ui), résolu comme card_art.json le décrit. */
	BESTSLAYER_API FString Emblem(const FBSFlatJson& Art, const FString& Id, const FString& Family, const FString& Hero, const FString& Kit);
}
