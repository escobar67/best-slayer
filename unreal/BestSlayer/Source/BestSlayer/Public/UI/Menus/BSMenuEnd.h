#pragma once

#include "CoreMinimal.h"
#include "Match/BSTeamDeeds.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuHearth.h"
#include "UI/Menus/BSMenuPage.h"
#include "UI/Menus/BSMenuPause.h"

/** Dégâts infligés par étiquette de coup (« attack_1 », « boomerang », effet d'objet…). */
struct FBSMenuTagDamage
{
	FString Tag;
	int64 Damage = 0;
};

/** Meilleur temps de la longueur jouée ; Time 0 : aucune victoire de cette longueur, rien ne s'affiche. */
struct FBSMenuRunRecord
{
	bool bShort = false;
	/** Posé par cette partie. */
	bool bNew = false;
	float Time = 0.f;
	float Pace = 1.f;
};

/** Progression de maîtrise gagnée pendant la partie (rapport de MetaModel). */
struct FBSMenuMasteryReport
{
	bool bKnown = false;
	int32 Gained = 0;
	bool bCapped = false;
	int32 PmBefore = 0;
	TArray<FBSMenuObjective> Done;
	/** Noms débloqués (« Brèche », titres…). */
	TArray<FString> Unlocked;
	/** Braises gagnées et paliers rallumés. */
	FBSMenuHearthGain Hearth;
	FBSMenuRunRecord Record;
};

/** Résultat d'une partie, rempli par le jeu. Une valeur négative ne s'affiche pas. */
struct FBSMenuEndRun
{
	bool bWon = false;
	/** La mise en scène a déjà joué le motif de victoire. */
	bool bChimed = false;
	FString Boss;
	/** Cause de la défaite : « Plus de réapparition », « Temps écoulé »… */
	FString Cause;
	FString Hero;
	FString Map;
	int32 Wave = 0;
	int32 FinalWave = 0;
	int32 Level = 0;
	float Time = 0.f;
	int32 Kills = 0;
	int64 Damage = -1;
	/** Mode infini seulement : ailleurs, le nombre de boss vaincus n'apprend rien. */
	int32 Bosses = -1;
	TArray<FBSMenuTagDamage> ByTag;
	TArray<FBSMenuPicked> Picked;
	FBSMenuMasteryReport Mastery;
	bool bHub = true;
	bool bTraining = false;
	/** Partie en ligne : « Rejouer ensemble » ramène l'équipe au salon ; partir émet d'abord « online.leave ». */
	bool bOnline = false;
	bool bHost = false;
	/** Défaite : ce qui a porté le dernier coup (« tireur ») ; sa leçon s'écrit sous son nom. */
	FString FoeId;
	/** Défaite face à un boss : son identifiant et la vie qui lui restait en % ; 0 : aucun. */
	FString BossId;
	int32 BossLeft = 0;
	/** Équipe : ce que chacun a fait, et l'emplacement de ce joueur. Un seul nom ou aucun : rien ne s'affiche. */
	TArray<FBSTeamMate> Team;
	int32 MySlot = 0;
};

struct FBSMenuSource
{
	/** Pièce du kit, « item:<effet> » ou « other ». */
	FString Key;
	FString Label;
	int64 Damage = 0;
	float Share = 0.f;
	FString Rarity;
};

struct FBSMenuDecisive
{
	FString Name;
	FString Rarity;
	FString Reason;
	FString Emblem;
	/** Part des dégâts faits par l'effet de l'objet lui-même ; négative : elle ne se mesure pas (il renforce un coup du héros). */
	float Share = -1.f;
	int32 Count = 1;
	int32 Pick = 0;
};

struct FBSMenuMasteryView
{
	FString RankText;
	FString ProgressText;
	FString NextText;
	float RatioBefore = 0.f;
	float RatioAfter = 0.f;
	bool bRankUp = false;
};

/** Calculs de l'écran de fin (end_screen_model.gd, end_recap_model.gd). */
namespace BSMenuEndModel
{
	/** « BOSS FINAL TERRASSÉ  ·  LE CONTREMAÎTRE », vide sans victoire. */
	BESTSLAYER_API FString Kicker(const FBSMenuTexts& Texts, const FBSMenuEndRun& Run);
	/** Une seule cause de défaite : ce qui a tué, sinon la règle qui a fini la partie (temps écoulé, abandon…). */
	BESTSLAYER_API FString Cause(const FBSMenuEndRun& Run);
	/** Face au nom de la cause : « Il lui restait 12 % », ou « Le Grand Recycleur : 12 % » si un autre a porté le coup. */
	BESTSLAYER_API FString BossLeftText(const FBSMenuEndRun& Run);
	/** Le lieu derrière la fin : l'arène où la partie s'est jouée, à son heure (render_lieux.py, fonds_fin.py) ; arène inconnue : la Fonderie. */
	BESTSLAYER_API FString PlaceFile(const FBSMenuCatalog& Catalog, const FString& MapId, bool bWon);
	/** « Nouveau record en partie courte », ou celui qui reste à battre ; toujours celui de la longueur jouée. */
	BESTSLAYER_API FString RecordText(const FBSMenuRunRecord& Record);
	BESTSLAYER_API FString Subtitle(const FBSMenuTexts& Texts, const FBSMenuEndRun& Run, const FString& HeroName);
	BESTSLAYER_API FString Classify(const FBSMenuCatalog& Catalog, const FString& Tag);
	/** D'où viennent les dégâts, du plus fort au plus faible ; « Autres coups » ferme la liste. */
	BESTSLAYER_API TArray<FBSMenuSource> Sources(const FBSMenuCatalog& Catalog, const FBSMenuEndRun& Run);
	/** Garde les Keep premières lignes et regroupe le reste (« 3 autres sources »). */
	BESTSLAYER_API TArray<FBSMenuSource> Compact(const FBSMenuTexts& Texts, const TArray<FBSMenuSource>& Rows, int32 Keep);
	/** Parts affichées, en pour cent entiers, dont la somme fait 100 ; une part sous 0,5 % garde la sienne (« < 1 % »). */
	BESTSLAYER_API TArray<FBSMenuSource> Rounded(const TArray<FBSMenuSource>& Rows);
	BESTSLAYER_API TArray<FBSMenuDecisive> Decisive(const FBSMenuCatalog& Catalog, const FBSMenuEndRun& Run);
	BESTSLAYER_API FBSMenuMasteryView Mastery(const FBSMenuCatalog& Catalog, const FBSMenuMasteryReport& Report);
	/** Titre qui s'abat : de From à 1 avec un léger dépassement. */
	BESTSLAYER_API float Slam(float T, float Start, float Duration, float From);
	/** Éclair du titre : 1 → 0 au carré. */
	BESTSLAYER_API float Flash(float T, float At, float Duration);
}

/** Victoire et défaite, même mise en page. Événements : « replay », « hub » (ou « home » sans hub). */
class BESTSLAYER_API FBSMenuEnd : public FBSMenuScreen
{
public:
	FBSMenuEnd(const FBSMenuCatalog& InCatalog, const FBSMenuEndRun& InRun);
	/** Les boutons sont-ils actifs ? Le joueur martèle encore l'attaque quand l'écran arrive. */
	bool IsReady() const { return bReady; }
	bool ShowsDetails() const { return bDetails; }
	/** Session finie pendant le bilan : « Rejouer » et « Accueil » redeviennent ceux d'une partie seule. */
	void GoOffline();

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnConfirmed(const FBSMenuEvent& E) override;
	virtual void OnBack() override;
	virtual bool OnInput(EBSMenuInput In) override;
	virtual bool AcceptsInput() const override { return bReady; }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FBSMenuEndRun Run;
	/** Lieu de fond, retenu avant que le nom de l'arène ne remplace son identifiant. */
	FString Scene;
	bool bCold = false;
	TArray<FBSMenuSource> AllSources;
	TArray<FBSMenuDecisive> Items;
	FBSMenuMasteryView View;
	bool bReady = false;
	bool bDetails = false;
	bool bChimed = false;
	bool bKindled = false;
	float LastPress = -1.f;

	float Step(float Start, float Duration) const;
	void PaintWon(IBSMenuCanvas& C, float Veil) const;
	void PaintLost(IBSMenuCanvas& C, float Veil) const;
	void PaintVerdict(IBSMenuCanvas& C, float X, float W) const;
	float TeamHeight(float RowH) const;
	void PaintTeam(IBSMenuCanvas& C, float X, float Y, float W, float RowH) const;
	void PaintMastery(IBSMenuCanvas& C, float X, float Y, float W) const;
	void PaintSources(IBSMenuCanvas& C, float X, float Y, float W) const;
	void PaintUnlock(IBSMenuCanvas& C, const FBSMenuRect& R) const;
	FString LeaveId() const { return FString(Run.bHub && !Run.bOnline ? TEXT("hub") : TEXT("home")); }
	void Leave();
};
