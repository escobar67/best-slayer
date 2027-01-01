#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuTexts.h"

/** Pièce du kit d'un héros (attaque, compétence, passif, ultime). */
struct FBSMenuKitPiece
{
	FString Piece;
	FString Label;
	FString Name;
	FString Text;
	/** Emblème peint de la pièce, relatif à assets/ui. */
	FString Art;
};

struct FBSMenuStatBar
{
	FString Label;
	FString Value;
	/** Part du meilleur héros du roster (0..1). */
	float Ratio = 0.f;
};

struct FBSMenuCombo
{
	FString Name;
	FString Input;
	FString Effect;
};

struct FBSMenuHero
{
	FString Id;
	FString Name;
	FString Role;
	/** « Bretteur polyvalent · mêlée et lancer ». */
	FString Style;
	/** Prise en main : 1 accessible, 2 intermédiaire, 3 exigeante. */
	int32 Difficulty = 1;
	FString DifficultyText;
	TArray<FBSMenuStatBar> Stats;
	TArray<FBSMenuKitPiece> Kit;
	TArray<FBSMenuCombo> Combos;
	FBSMenuColor Color;
	/** Illustration en pied (assets/ui) : zone de l'image en fractions, fond de studio du peintre, visage. */
	FString Art;
	/** Le même, détouré et à mi-corps (Data/heros, cut_heroes.py) : à poser sur un tissu ou une plaque. */
	FString Cut;
	FBSMenuRect ArtUv;
	/** Zones de l'image à fondre dans le fond : débris des voisins de la planche. */
	TArray<FBSMenuRect> HideUv;
	FBSMenuRect FaceUv;
	FBSMenuColor Ground;
	bool bLocked = false;
	/** Défi à réussir, ou « Bientôt disponible ». */
	FString LockText;
};

struct FBSMenuChoice
{
	FString Id;
	FString Label;
	FString Sub;
	/** Vignette (cartes seulement). */
	FString Art;
	FString Tag;
	bool bLocked = false;
	/** Difficulté : vies de réserve en solo. */
	int32 Lives = 0;
	/** Mode : dernière vague. */
	int32 Waves = 0;
};

/** Épreuve du Banc d'épreuve : un malus choisi, qui vaut un ou deux poinçons (mutators.json > epreuve). */
struct FBSMenuTrial
{
	FString Id;
	FString Label;
	FString Text;
	int32 Stamps = 1;
	/** Elle retire les vies de réserve : sans objet quand la difficulté n'en laisse aucune. */
	bool bNeedsLives = false;
	/** À plusieurs, quand la règle s'y lit autrement ; vide : le même texte. */
	FString TeamText;
};

/** Texte d'une carte (« carte:id ») ou d'un mutateur (« mutateur:id »). */
struct FBSMenuHearthNote
{
	FString Id;
	FString Text;
	/** Emblème de la carte, relatif à assets/ui ; vide pour un mutateur. */
	FString Art;
};

struct FBSMenuCreditEntry
{
	FString Title;
	TArray<FString> Lines;
};

struct FBSMenuCreditSection
{
	FString Title;
	TArray<FBSMenuCreditEntry> Entries;
};

/** Minutage de l'écran de fin (hud.json > end_screen_anim, end_screen_lock*, victory_beat_s). */
struct FBSMenuEndTuning
{
	float LockS = 0.8f;
	float QuietS = 0.35f;
	float LockMaxS = 2.5f;
	float BeatS = 0.9f;
	float TitleS = 0.45f;
	float TitleFrom = 1.6f;
	float FlashAt = 0.12f;
	float FlashS = 0.7f;
	float FlashAlpha = 0.45f;
	float HeadAt = 0.35f;
	float HeadS = 0.4f;
	float LeftAt = 0.6f;
	float RightAt = 0.75f;
	float ColS = 0.45f;
	float SlidePx = 60.f;
	float CountAt = 0.75f;
	float CountS = 1.1f;
	float PmAt = 1.2f;
	float PmS = 0.7f;
	float ObjectivesAt = 1.4f;
	float ObjectiveGap = 0.28f;
	float ObjectiveS = 0.3f;
	float RankDelay = 0.1f;
	float RankS = 0.7f;
	float ItemsAt = 0.9f;
	float ItemsGap = 0.14f;
	float ItemsS = 0.4f;
	float BarsAt = 1.3f;
	float BarsS = 0.8f;
	float ButtonsAt = 0.6f;
	float ButtonsS = 0.4f;
	int32 SourceKeep = 3;
	int32 MaxSources = 6;
	int32 MaxItems = 3;
	float MinItemShare = 0.05f;
};

/** Étiquette de coup → pièce du kit ou effet d'objet (hud.json > end_recap). */
struct FBSMenuTagRule
{
	FString Tag;
	/** « attack », « combos », « skill », « ultimate », « passive », « reflect » ou « item:<effet> ». */
	FString Piece;
};

struct FBSMenuObjective
{
	FString Id;
	FString Label;
	int32 Pm = 0;
};

/** Fichiers du jeu dont les menus ont besoin (lus par le moteur ou par les tests cloud). */
struct FBSMenuFiles
{
	FString Po;
	FBSFlatJson Hud;
	FBSFlatJson Maps;
	FBSFlatJson MapArt;
	FBSFlatJson Waves;
	FBSFlatJson Meta;
	/** Cartes et mutateurs : leurs textes au Foyer, et les épreuves du Banc d'épreuve. */
	FBSFlatJson Items;
	FBSFlatJson Mutators;
	/** Emblème de chaque carte (card_art.json) ; illisible : le signe du palier à la place. */
	FBSFlatJson CardArt;
	FBSFlatJson Credits;
	/** Version du jeu et formulaire des bugs (alpha.json). */
	FBSFlatJson Alpha;
	/** Version des données d'équilibrage (data_manifest.json > data_version). */
	int32 DataVersion = 0;
	/** Année écrite dans la mention d'Epic : l'année en cours, jamais avant celle de l'écriture. */
	int32 Year = 2026;
	/** Textes livrés avec les polices, ligne à ligne, dans l'ordre de credits.json > license_files ; vide : illisible. */
	TArray<TArray<FString>> LicenseTexts;
	/** Fichiers de données illisibles, à nommer au joueur. */
	TArray<FString> Damaged;
	/** Dans l'ordre de BSMenuCatalog::HeroIds. */
	TArray<FBSFlatJson> Heroes;
};

/** Contenu réellement jouable : ce qui n'est pas dans une liste non vide s'affiche verrouillé, « Bientôt disponible ». */
struct FBSMenuAvailability
{
	TArray<FString> Heroes;
	TArray<FString> Maps;
	TArray<FString> Modes;
	/** Mode propre au jeu Unreal (ex. la partie courte), en tête de liste. */
	TArray<FBSMenuChoice> ExtraModes;
	/** Dernière vague de la partie : un objectif de vague plus lointain est écarté (0 : aucun filtre). */
	int32 MaxWave = 0;
	/** Entrées de l'accueil sans destination pour l'instant (« tutorial », « practice »…) : cachées. */
	TArray<FString> HiddenEntries;
};

/** Tout ce que les menus affichent et qui vient des données : héros, cartes, modes, difficultés, crédits, textes. */
struct BESTSLAYER_API FBSMenuCatalog
{
	FBSMenuTexts Texts;
	TArray<FBSMenuHero> Heroes;
	TArray<FBSMenuChoice> Maps;
	TArray<FBSMenuChoice> Modes;
	TArray<FBSMenuChoice> Difficulties;
	/** Débordement au salon en ligne : son mode, sa difficulté et sa carte, fixes. Absent des listes de l'accueil. */
	FBSMenuChoice Versus, VersusLevel, VersusMap;
	/** Couleur de J1 à J4 en coop (arena_waves.json > revive.marker_colors). */
	TArray<FBSMenuColor> PlayerColors;
	FString DefaultMap;
	FString DefaultMode;
	FString DefaultDifficulty;
	TArray<FBSMenuCreditSection> Credits;
	/** Licences entières des polices : un titre, puis un paragraphe par ligne. */
	TArray<FBSMenuCreditEntry> Licenses;
	/** « Alpha 0.2.0 · build 4 · données v287 » ; vide si alpha.json manque. */
	FString Version;
	/** Formulaire « Signaler un bug », version comprise ; vide : le bouton n'existe pas. */
	FString BugUrl;
	/** Données abîmées, fichiers nommés ; vide : tout va bien. */
	FString DataNotice;
	FBSMenuEndTuning End;
	TArray<FBSMenuTagRule> TagRules;
	/** Nom de la transformation à qui appartient un geste (Tag : l'effet, Piece : le nom) : le bilan la nomme parmi les sources de dégâts. */
	TArray<FBSMenuTagRule> FormNames;
	TArray<FBSMenuObjective> Objectives;
	TArray<FBSMenuTrial> Trials;
	TArray<FBSMenuHearthNote> HearthNotes;
	/** Image d'une carte qui n'a pas la sienne. */
	FString CardFallback = FString(TEXT("cards/emblem_defaut.png"));
	int32 RankMax = 50;
	float RankBase = 100.f;
	float RankExponent = 1.5f;
	float StationMarginPx = 24.f;
	TArray<FString> HiddenEntries;

	FString T(const FString& Key) const { return Texts.Get(Key); }
	const FBSMenuHero* Hero(const FString& Id) const;
	const FBSMenuChoice* Map(const FString& Id) const;
	int32 HeroIndex(const FString& Id) const;
	/** Points cumulés pour atteindre un rang : base × rang^exposant (meta_model.gd > rank_threshold). */
	int32 RankThreshold(int32 Rank) const;
	int32 RankFor(int32 Pm) const;
	/** Ce que fait une carte ou un mutateur, ou l'ambiance d'une arène ; vide pour le reste. */
	FString HearthNote(const FString& Kind, const FString& Target) const;
	/** Illustration d'un palier : emblème de la carte ou vignette de l'arène ; vide : il n'en a pas. */
	FString HearthArt(const FString& Kind, const FString& Target) const;
	/** Images des épreuves du Banc, à lire avant de l'ouvrir. */
	TArray<FString> TrialArt() const;
};

namespace BSMenuCatalog
{
	/** Ordre du roster (hero_roster.gd > IDS). */
	BESTSLAYER_API const TArray<FString>& HeroIds();
	/** Construit le catalogue ; Errors nomme ce qui manque. Faux si aucun héros ou aucun texte. */
	BESTSLAYER_API bool Build(const FBSMenuFiles& Files, const FBSMenuAvailability& Available, FBSMenuCatalog& Out, TArray<FString>& Errors);
	/** Contenu réellement jouable dans Unreal aujourd'hui : le Fantassin sur La Fonderie, FinalWave vagues puis le boss. */
	BESTSLAYER_API FBSMenuAvailability ShortRun(int32 FinalWave = 3);
	/** Version publiée : ni Entraînement, ni duel d'essai de l'observatoire, qui passe par lui. */
	BESTSLAYER_API void HideTestEntries(FBSMenuAvailability& Open);
	/** Partie complète : les quatre héros, les deux modes solo, et les arènes que le jeu Unreal sait construire. */
	BESTSLAYER_API FBSMenuAvailability FullGame(const TArray<FString>& Maps);
	/** Adresse du formulaire avec la version en paramètre (build_info.gd > bug_url) ; vide sans adresse https. */
	BESTSLAYER_API FString BugUrl(const FBSFlatJson& Alpha, int32 DataVersion);
	/** Recolle les lignes coupées à la main d'un texte de licence : une ligne vide sépare deux paragraphes, les filets tombent. */
	BESTSLAYER_API TArray<FString> Paragraphs(const TArray<FString>& Lines);
	/** Indice d'un choix (0 s'il manque). */
	BESTSLAYER_API int32 IndexOf(const TArray<FBSMenuChoice>& Choices, const FString& Id);
}
