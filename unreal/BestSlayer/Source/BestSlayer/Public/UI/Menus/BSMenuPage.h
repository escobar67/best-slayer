#pragma once

// Boîte à outils commune des menus, SANS moteur : éléments focalisables, navigation spatiale (clavier, manette, souris),
// confirmation, événements vers le jeu, sons. Un écran décrit ses éléments (FBSMenuItem) puis les dessine (BSMenuDraw).

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuTexts.h"
#include "UI/Menus/BSTextFit.h"
#include "Core/BSLangue.h"

/** Commandes comprises par tous les menus ; le moteur y traduit clavier et manette (BSMenuWidget). */
enum class EBSMenuInput : uint8
{
	Up,
	Down,
	Left,
	Right,
	/** Entrée, Espace, A. */
	Accept,
	/** Échap, B. */
	Back,
	/** Tab, Y. */
	Details,
	/** Q / LB et E / RB : onglet précédent, suivant. */
	PrevTab,
	NextTab,
	/** Start de la manette. */
	Start,
	/** Effacement dans un champ de saisie. */
	Erase,
	/** F, X : la touche Interagir du jeu ; seul un écran ouvert par elle la lit (la forge se referme ainsi). */
	Interact
};

/** Sons d'interface, traduits en Cue par le moteur (audio_cues.json). */
enum class EBSMenuSound : uint8 { Focus, Accept, Back, Refuse, Open, HeroFocus, HeroLock, Mode, Victory, Kindle };

/** Demande au jeu : « launch », « resume », « quit »… et son argument. */
struct FBSMenuEvent
{
	FString Id;
	FString Arg;
};

/** Réglages de confort et périphérique courant. */
struct FBSMenuEnv
{
	/** Dernière commande venue d'une manette : pastilles A / B / Y au lieu de Entrée / Échap / Tab. */
	bool bPad = false;
	/** Touches d'onglets au clavier : les places Q et E d'un QWERTY, donc A et E en AZERTY. */
	FString PrevTabKey = TEXT("Q");
	FString NextTabKey = TEXT("E");
	/** Frappe et saut, tels que le joueur les a réglés : clavier, puis manette. */
	FString AttackKey[2] = {FString(TEXT("Clic gauche")), FString(TEXT("RT"))};
	FString JumpKey[2] = {FString(TEXT("Espace")), FString(TEXT("A"))};
	/** Animations réduites : tout est posé d'emblée, aucun glissement. */
	bool bReduceMotion = false;
	/** Mode photosensible : pas d'éclair. */
	bool bPhotosensitive = false;
};

enum class EBSMenuItemKind : uint8
{
	/** Grande entrée de menu (Cormorant, barre d'accent à gauche). */
	Entry,
	/** Entrée secondaire (Source Sans, filet). */
	Minor,
	/** Bouton encadré ; Primary : cuivre, un seul par écran. */
	Button,
	Primary,
	/** Ligne de réglage : libellé à gauche, valeur à droite entre deux flèches. */
	Option,
	/** Ligne de réglage continue (0..1). */
	Slider,
	/** Case d'un choix exclusif (mode, difficulté, onglet). */
	Segment,
	/** Champ de saisie. */
	Field,
	/** Zone dessinée par l'écran lui-même (héros, carte). */
	Custom
};

struct FBSMenuItem
{
	FString Id;
	FString Label;
	EBSMenuItemKind Kind = EBSMenuItemKind::Entry;
	FBSMenuRect Rect;
	/** Valeur affichée (Option, Slider, Field) ou précision sous le libellé. */
	FString Value;
	FString Note;
	/** Seconde ligne sous Note (Entry seulement). */
	FString More;
	FString Tag;
	bool bEnabled = true;
	/** Choix retenu (Segment, Custom). */
	bool bOn = false;
	/** Position du curseur (Slider). */
	float Ratio = 0.f;
	/** Avancée du focus (0..1) et de l'appui (1 → 0), animées par FBSMenuPage. */
	float Glow = 0.f;
	float Press = 0.f;
};

/** Ensemble d'éléments d'un écran : un seul focus, déplacé dans la direction demandée vers l'élément le plus proche. */
class BESTSLAYER_API FBSMenuPage
{
public:
	TArray<FBSMenuItem> Items;
	int32 Focus = -1;

	/** Remplace les éléments en gardant le focus et les animations des éléments de même identifiant. */
	void Set(const TArray<FBSMenuItem>& NewItems, const FString& DefaultFocus = FString());
	FBSMenuItem* Find(const FString& Id);
	const FBSMenuItem* Find(const FString& Id) const;
	int32 IndexOf(const FString& Id) const;
	const FBSMenuItem* Focused() const { return Items.IsValidIndex(Focus) ? &Items[Focus] : nullptr; }
	FString FocusId() const;
	/** Vrai si le focus a changé. Un élément désactivé garde le focus possible s'il porte une explication (Note). */
	bool SetFocus(const FString& Id);
	/** Déplace le focus ; sans voisin dans cette direction, reboucle à l'opposé (haut / bas seulement). */
	bool Move(EBSMenuInput Dir);
	/** Élément sous le pointeur, −1 sinon. */
	int32 At(const FBSMenuPoint& P) const;
	void Tick(float Dt, bool bInstant);

	static bool Reachable(const FBSMenuItem& Item) { return Item.bEnabled || !Item.Note.IsEmpty(); }
};

/** Fenêtre « Oui / Non » : le focus commence sur Non, un appui distrait n'abandonne jamais une partie. */
/** Matières des écrans (BSMenuDraw.h). */
enum class EBSMatter : uint8;

struct FBSMenuConfirm
{
	bool bOpen = false;
	FString Title;
	FString Text;
	/** Événement émis si oui. */
	FBSMenuEvent OnYes;
	FBSMenuPage Page;
	float Time = 0.f;
};

/**
 * Écran de menu sans moteur. Le widget Unreal lui transmet taille, temps et commandes, le dessine, puis vide Events et Sounds.
 */
class BESTSLAYER_API FBSMenuScreen
{
public:
	explicit FBSMenuScreen(const FBSMenuTexts& InTexts) : Texts(InTexts) {}
	virtual ~FBSMenuScreen() = default;
	FBSMenuScreen(const FBSMenuScreen&) = delete;
	FBSMenuScreen& operator=(const FBSMenuScreen&) = delete;

	FBSMenuEnv Env;
	/** De quoi est faite la fenêtre qui demande confirmation : la matière du lieu, l'ardoise par défaut. */
	virtual EBSMatter Stuff() const;
	TArray<FBSMenuEvent> Events;
	TArray<EBSMenuSound> Sounds;

	/** Largeur de l'écran dans la base 1080p. À appeler avant le premier dessin et à chaque changement. */
	void Resize(float NewWidth);
	void Tick(float Dt);
	void Input(EBSMenuInput In);
	void PointerMove(const FBSMenuPoint& P);
	void PointerDown(const FBSMenuPoint& P);
	/** Le bouton de la souris est relâché (fin du glissement d'un curseur). */
	void PointerUp()
	{
		DragId = FString();
		OnRelease();
	}
	/** Touche de validation relâchée, ou écran qui perd la main : un maintien en cours s'arrête. */
	void Release() { OnRelease(); }
	/** Molette : +1 vers le haut. */
	void Wheel(float Delta) { OnWheel(Delta); }
	/** Caractères tapés ou collés dans le champ en cours de saisie. */
	virtual void Typed(const FString&) {}
	/** Texte collé : par défaut comme s'il était tapé. */
	virtual void Pasted(const FString& Text) { Typed(Text); }
	/** Vrai quand un collage a une destination. */
	virtual bool WantsPaste() const { return IsTyping(); }
	/** Vrai pendant une saisie : les lettres vont au champ, pas aux raccourcis. */
	virtual bool IsTyping() const { return false; }
	/** Vrai pendant le choix d'une touche : clavier, souris et manette vont à KeyPressed, plus à la navigation. */
	virtual bool WantsKey() const { return false; }
	/** Vrai si la touche Interagir du joueur referme l'écran : elle passe alors devant les raccourcis de menu. */
	virtual bool ClosesOnInteract() const { return bInteractCloses; }
	/** Ouvert depuis une station du hub : la touche Interagir et Start le referment. */
	bool bInteractCloses = false;
	/** Touche enfoncée, en nom de FKey (« SpaceBar », « Gamepad_RightTrigger »). */
	virtual void KeyPressed(const FString&) {}
	void Paint(IBSMenuCanvas& Canvas) const;

	float GetWidth() const { return Width; }
	float GetTime() const { return Time; }
	const FBSMenuPage& GetPage() const { return Page; }
	const FBSMenuConfirm& GetConfirm() const { return Confirm; }
	bool HasEvent(const FString& Id) const;

private:
	/** Appareil des pastilles affichées (A ou Entrée). */
	bool bTagsForPad = false;
	/** Écartement retenu pour la taille de texte du joueur (dessin seulement). */
	mutable FBSTextFit::FMemory TextRoom;

protected:
	/** Dernière position du pointeur : un menu qui s'ouvre sous une souris immobile ne vole pas le focus. */
	FBSMenuPoint LastPointer{-1.f, -1.f};
	const FBSMenuTexts& Texts;
	FBSMenuPage Page;
	FBSMenuConfirm Confirm;
	float Width = 1920.f;
	/** Taille de texte pour laquelle les places sont calculées. */
	float LaidScale = 1.f;
	/** Langue dans laquelle les éléments sont écrits (BSLangue::Revision). */
	int32 LaidLangue = 0;
	float Time = 0.f;

	/** Reconstruit les éléments (taille, état ou périphérique changés). */
	virtual void Rebuild() = 0;
	virtual void OnTick(float) {}
	/** Bouton ou touche de validation relâchés. */
	virtual void OnRelease() {}
	virtual void OnAccept(const FBSMenuItem& Item) = 0;
	virtual void OnBack() = 0;
	/** Gauche / droite sur une ligne de réglage : Step = −1 ou +1. */
	virtual void OnAdjust(const FBSMenuItem&, int32) {}
	/** Curseur posé à la souris (0..1). */
	virtual void OnSlide(const FBSMenuItem&, float) {}
	virtual void OnFocus(const FBSMenuItem&) { Sounds.Add(EBSMenuSound::Focus); }
	virtual void OnWheel(float) {}
	/** Réponse « Oui » d'une confirmation ; par défaut l'événement part vers le jeu. */
	virtual void OnConfirmed(const FBSMenuEvent& E) { Events.Add(E); }
	/** Commandes propres à l'écran, avant la navigation : vrai si consommée. */
	virtual bool OnInput(EBSMenuInput) { return false; }
	virtual void OnPaint(IBSMenuCanvas& Canvas) const = 0;
	/** Faux pendant une entrée en scène : les commandes sont ignorées (ou la font sauter). */
	virtual bool AcceptsInput() const { return true; }
	/** Vrai pendant une saisie au clavier : survoler un autre élément ne la coupe pas. */
	virtual bool IgnoresHover() const { return false; }

	FString T(const FString& Key) const { return Texts.Get(Key); }
	void Emit(const FString& Id, const FString& Arg = FString()) { Events.Add(FBSMenuEvent{Id, Arg}); }
	void Sound(EBSMenuSound S) { Sounds.Add(S); }
	void Ask(const FString& Title, const FString& Text, const FString& Yes, const FString& No, const FBSMenuEvent& OnYes);
	void DrawItems(IBSMenuCanvas& Canvas) const;

private:
	FString DragId;
	void Activate(FBSMenuPage& P, int32 Index);
	void SlideTo(const FBSMenuPoint& P);
	void LayoutConfirm();
};
