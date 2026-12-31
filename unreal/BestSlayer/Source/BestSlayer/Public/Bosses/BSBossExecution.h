#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/** Geste d'exécution d'un héros (bosses.json > execution > heroes > <id>). Mètres et secondes. */
struct BESTSLAYER_API FBSExecutionGesture
{
	/** Clip propre au geste, puis celui qui le remplace tant que le modèle ne l'a pas. */
	FString Clip;
	FString Fallback;
	/** Du corps du boss au héros : au-delà de ReachM, le coup reste un coup ordinaire ; il finit l'élan à StandM. */
	float ReachM = 0.f;
	float StandM = 0.f;
	/** Durée de l'élan ; instant du coup et fin du geste, comptés depuis son départ. */
	float RushS = 0.f;
	float BlowS = 0.f;
	float EndS = 0.f;
	/** Instant du coup, en part du clip, quand le clip ne le dit pas lui-même. */
	float ClipHitShare = 0.4f;
};

/** Exécution d'un boss étourdi, identique sur chaque poste. Réglages : Data/reglages/bosses.json > execution. */
struct BESTSLAYER_API FBSBossExecutionConfig
{
	/** Le boss est à genoux depuis ce temps (s) avant que le coup soit offert : on voit le signe, puis on choisit. */
	float ArmS = 0.f;
	/** Coups de la touche d'attaque qui la déclenchent. */
	TArray<FName> Tags;
	/** Dégâts du coup : part des PV max du boss, sans critique ni bonus. */
	float HealthShare = 0.f;
	/** Recul du boss après le coup, et temps (s) où il reste à genoux une fois le geste fini. */
	float RecoilM = 0.f;
	float RecoilS = 0.f;
	float AfterS = 0.f;
	/** Ralenti au coup : allure et durée réelle (s). */
	float SlowPace = 1.f;
	float SlowS = 0.f;
	/** Caméra : bras raccourci (m), champ resserré (degrés), montée et retour (s). */
	float CloseM = 0.f;
	float CloseFovDeg = 0.f;
	float CloseInS = 0.1f;
	float CloseOutS = 0.3f;
	/** L'image se rabaisse pour garder ce point du héros (m au-dessus de ses pieds) au-dessus de cette hauteur d'écran (1 = bord bas). */
	float HeroKeepM = 0.f;
	float HeroScreen = 1.f;
	/** Secousse du coup (0 à 1), à l'image et à la manette. */
	float Trauma = 0.f;
	/** Son du départ et sons du coup (audio.json). */
	FString RushSound;
	TArray<FString> BlowSounds;
	TMap<FName, FBSExecutionGesture> Heroes;

	/** Vide, donc éteinte, si la section manque (données de Godot). Une section incomplète se signale et reste éteinte. */
	void Load(const FBSFlatJson& Bosses, TArray<FString>& OutErrors);
	bool IsOn() const { return Heroes.Num() > 0 && HealthShare > 0.f; }
	const FBSExecutionGesture* Of(FName HeroId) const { return Heroes.Find(HeroId); }
	/** Durée réelle du geste (s) ; bSlowed : seul, le ralenti retient toute la partie. En ligne il ne retient que l'image. */
	float RealSeconds(FName HeroId, bool bSlowed) const;
	/** Clip à jouer : le geste s'il existe, sinon son remplaçant. */
	FString ClipFor(FName HeroId, const TFunction<bool(const FString&)>& Has) const;
	/** Resserrement de la caméra (0 à 1), AgeS après le départ d'un geste dont le coup tombe à BlowS et qui finit à EndS. */
	float CloseUp(float AgeS, float BlowS, float EndS) const;
};

/** Où en est l'exécution d'un étourdissement. L'ordre est celui du protocole réseau. */
enum class EBSExecutionStep : uint8
{
	/** Pas d'étourdissement, ou il vient de commencer. */
	None,
	/** Offerte : le signe se voit. */
	Open,
	/** Un héros s'élance. */
	Rush,
	/** Le coup est porté, le geste s'achève. */
	Struck,
	/** Finie : plus rien à prendre sur cet étourdissement. */
	Done,
	/** Coupée avant le coup (boss mort, phase, héros à terre). */
	Cancelled,
	Count
};

/** Ce qui vient d'arriver au pas d'une exécution. */
enum class EBSExecutionBeat : uint8 { None, Opened, Blow, Over };

/**
 * L'exécution vue par l'autorité : une par étourdissement, un seul héros, pas fixe de 1/60 s. Elle ne connaît ni acteur ni
 * hasard : à entrées égales, la même suite d'instants.
 */
class BESTSLAYER_API FBSBossExecution
{
public:
	/** Le boss tombe à genoux : une exécution sera offerte après ArmS. */
	void StunBegan(const FBSBossExecutionConfig& Config);
	/** Ce coup la déclenche-t-il ? GapM : du corps du boss au héros. */
	bool Accepts(const FBSBossExecutionConfig& Config, FName HeroId, FName Tag, float GapM) const;
	/** Le héros s'élance ; faux si elle n'est pas offerte. */
	bool Begin(const FBSBossExecutionConfig& Config, FName HeroId);
	/** Un pas. */
	EBSExecutionBeat Tick();
	/** Boss mort, changement de phase, héros à terre ou parti : vrai si un geste était en cours. Le coup déjà porté reste acquis. */
	bool Cancel();
	/** L'étourdissement est fini : ce qui n'a pas été pris est perdu. */
	void StunEnded();

	EBSExecutionStep GetStep() const { return Step; }
	/** Copie d'un invité : l'hôte a parlé. */
	void Follow(EBSExecutionStep Told) { Step = Told; }
	bool IsOffered() const { return Step == EBSExecutionStep::Open; }
	bool IsPlaying() const { return Step == EBSExecutionStep::Rush || Step == EBSExecutionStep::Struck; }
	/** Pas restants avant la fin du geste. */
	int32 TicksLeft() const { return FMath::Max(EndTicks - Ticks, 0); }

private:
	EBSExecutionStep Step = EBSExecutionStep::None;
	bool bPending = false;
	int32 ArmTicks = 0;
	int32 Ticks = 0;
	int32 BlowTicks = 0;
	int32 EndTicks = 0;
};
