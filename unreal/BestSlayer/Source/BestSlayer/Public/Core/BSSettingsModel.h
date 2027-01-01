#pragma once

#include "CoreMinimal.h"
#include "Core/BSSaveJson.h"
#include <map>
#include <string>
#include <vector>

/**
 * Réglages du joueur et actions remappables, en logique pure (settings_model.gd, ADR-0010).
 *
 * Une touche est un nom de FKey d'Unreal (« SpaceBar », « Gamepad_RightTrigger »). Les lettres sont gardées par POSITION,
 * sous leur nom QWERTY, comme dans Godot : « W » est la touche en haut à gauche du S, écrite Z sur un clavier AZERTY.
 * Unreal, lui, nomme une lettre par ce qu'elle écrit : FBSKeyLayout fait le passage, à l'entrée et à la sortie seulement.
 */

enum class EBSBindSlot : uint8 { Keyboard, Gamepad };

/** Action remappable. L'ordre du tableau est celui de l'écran des options. */
struct FBSInputActionDef
{
	const char* Id = "";
	const TCHAR* Label = TEXT("");
	const TCHAR* Group = TEXT("");
	/** Touches de départ ; vide : aucune dans cet emplacement. */
	const char* Keyboard = "";
	const char* Gamepad = "";
	/** Touches fixes en plus, tant qu'aucune action ne les utilise (Souris 4 pour ouvrir une offre). */
	std::vector<std::string> Extras;
	/** N'agit que pendant une offre affichée : peut partager le stick droit avec la caméra, alors suspendue. */
	bool bOffer = false;
	/** Lue par le jeu Unreal d'aujourd'hui. Sinon l'action garde sa place dans le fichier, sans se montrer au joueur. */
	bool bWired = true;
};

/** Disposition du clavier : lettre à cette position (QWERTY) ⇄ lettre que Windows annonce. Identité par défaut. */
struct BESTSLAYER_API FBSKeyLayout
{
	FBSKeyLayout();
	/** Pose Physical → Shown (« W » → « Z »). */
	void Set(char Physical, char Shown) { Letters[Physical - 'A'] = Shown; }
	/** Deux touches annonceraient la même lettre : disposition inconnue, retour à l'identité. */
	void Validate();
	std::string ToShown(const std::string& Key) const;
	std::string ToPhysical(const std::string& Key) const;
	static FBSKeyLayout Azerty();
	bool operator==(const FBSKeyLayout& O) const;

private:
	char Letters[26];
};

/** Touches choisies : une par action et par emplacement. */
struct BESTSLAYER_API FBSBindings
{
	struct FPair
	{
		std::string Keyboard;
		std::string Gamepad;
		std::string& Of(EBSBindSlot Slot) { return Slot == EBSBindSlot::Gamepad ? Gamepad : Keyboard; }
		const std::string& Of(EBSBindSlot Slot) const { return Slot == EBSBindSlot::Gamepad ? Gamepad : Keyboard; }
		bool operator==(const FPair& O) const { return Keyboard == O.Keyboard && Gamepad == O.Gamepad; }
	};
	std::map<std::string, FPair> Keys;

	/** Touche d'une action ; vide : aucune. */
	std::string Get(const std::string& Action, EBSBindSlot Slot) const;
	bool operator==(const FBSBindings& O) const { return Keys == O.Keys; }
};

/** Façon dont une touche alimente son action. */
enum class EBSMapKind : uint8
{
	Button,
	/** Pousse un axe 2D : X à droite, Y vers l'avant ou vers le haut. */
	Right, Left, Up, Down,
	/** Stick entier, analogique. */
	Stick
};

/** Une ligne à poser dans le contexte d'entrées d'Unreal. */
struct FBSMappedKey
{
	/** Identifiant de l'action, ou « move » et « look » pour les deux axes. */
	std::string Action;
	/** Nom de FKey, dans la disposition du joueur. */
	std::string Key;
	EBSMapKind Kind = EBSMapKind::Button;
};

/** Réglages, hors touches. Les défauts sont ceux du jeu ; les bornes sont dans BSSettingsModel::Visit. */
struct FBSGameSettings
{
	// Image
	/** 0 plein écran, 1 plein écran fenêtré, 2 fenêtre (EWindowMode). */
	int32 WindowMode = 1;
	bool bVSync = true;
	/** 0 : illimité. */
	int32 FpsCap = 0;
	/** Échelle de rendu 3D voulue ; EffectiveRenderScale donne celle à appliquer. */
	double RenderScale = 1.0;
	/** 3D à la taille de l'écran, sans plafond. */
	bool bNativeResolution = false;
	/** Sinon, hauteur au plus de la 3D (px), agrandie ensuite par TSR. */
	int32 RenderLines = 1080;
	/** Finesse baissée quand la cadence chute (FBSFrameGuard). */
	bool bAdaptive = true;
	/** Lumière et ombres par rayons matériels, si la carte en a. */
	bool bHardwareRays = true;
	/** 1 : la luminosité voulue par le jeu. */
	double Brightness = 1.0;
	/** Hauteur de la fenêtre ou du plein écran exclusif (px) ; 0 : choisie par le jeu. */
	int32 WindowLines = 0;
	/** EBSImageProfile : 0 selon le PC, 1 60 images/s, 2 belle image, 3 personnalisée. */
	int32 Profile = 3;
	/** Dernier passage du banc d'essai (négatif : jamais) et carte mesurée : une autre carte se remesure. */
	double BenchGpu = -1.0;
	double BenchCpu = -1.0;
	int32 BenchCard = 0;
	/** 0 basse … 3 très haute. */
	int32 Quality = 3;
	/** Lissage temporel (TSR). */
	bool bTemporalAA = true;
	/** Champ de vision vertical, en degrés. */
	double Fov = 70.0;
	bool bAmbientOcclusion = true;
	bool bGlow = true;
	/** −1 suit la qualité d'ensemble, 0 aucune, 1 moyennes, 2 élevées. */
	int32 Shadows = -1;
	/** −1 suit la qualité d'ensemble, 0 bas, 1 moyen, 2 haut. */
	int32 Effects = -1;
	/** Mêmes valeurs qu'Effects, pour chaque poste que les joueurs règlent à part. */
	int32 Textures = -1;
	int32 ViewDistance = -1;
	int32 Reflections = -1;
	int32 GlobalLight = -1;
	/** Accentuation des contours, 0 à 1 ; 0 : l'image du jeu. */
	double Sharpness = 0.0;
	/** Coupé au départ : il effaçait les ennemis quand la caméra tourne (DefaultEngine.ini). */
	bool bMotionBlur = false;
	bool bShowFps = false;

	// Volumes, 0 à 1
	double Master = 1.0;
	double Music = 0.7;
	double Sfx = 1.0;
	double Ambience = 0.9;
	double Voices = 1.0;
	double Interface = 0.8;
	/** Le jeu s'entend encore quand une autre fenêtre est devant. */
	bool bBackgroundSound = false;

	// Jeu
	/** Multiplicateurs de la sensibilité de base. */
	double MouseSensitivity = 1.0;
	double PadSensitivity = 1.0;
	/** Vitesse de haut en bas, par rapport à celle de gauche à droite. */
	double VerticalLook = 1.0;
	bool bInvertY = false;
	bool bInvertX = false;
	/** Part de la course d'un stick qui ne fait rien : un stick usé ne dérive pas. */
	double StickDeadZone = 0.2;
	double ScreenShake = 1.0;
	double Vibration = 1.0;
	bool bHitstop = true;
	bool bPhotosensitive = false;
	bool bReduceMotion = false;
	double NumberSize = 1.0;
	/** Plans de caméra des arrivées et des morts : 0 complets, 1 réduits, 2 aucun. */
	int32 Cinematic = 0;
	bool bAimCursor = true;
	bool bAimAssist = true;
	/** Verrouillage de cible : 0 appuyer pour prendre et lâcher, 1 tenir, 2 désactivé (jamais imposé). */
	int32 LockMode = 0;
	/** Cible verrouillée abattue : la suivante est prise toute seule. */
	bool bLockNext = true;
	/** La caméra recule et se relève pour garder un boss géant entier. */
	bool bBossFraming = true;
	/** Solo : les niveaux gagnés attendent la touche « ouvrir une offre » au lieu de couper le combat. */
	bool bOfferReserve = true;
	/** Essai : plafond de dégâts par seconde au lieu de la longue invulnérabilité. */
	bool bDamageCap = false;
	double HudScale = 1.0;
	double HudOpacity = 1.0;
	double UiScale = 1.25;
	/** 1 à 1,5 : tous les textes, menus et HUD (BSComfort). */
	double TextScale = 1.0;
	bool bHighContrast = false;
	/** Dessin des boutons : 0 selon la manette, 1 Xbox, 2 PlayStation. */
	int32 KeyArt = 0;
	/** Un appui garde l'attaque ou la fiche tenue ; le suivant la relâche. */
	bool bHoldToggle = false;
	/** Les sons du monde arrivent pareils aux deux oreilles ; écarts entre fort et faible réduits. */
	bool bMono = false;
	bool bNight = false;
	/** Sons importants écrits à l'écran, avec leur direction. */
	bool bCaptions = false;
	/** Solo : vitesse du jeu, 0,8 à 1. */
	double GameSpeed = 1.0;
	/** 0 aucun, 1 protanopie, 2 deutéranopie, 3 tritanopie. */
	int32 Colorblind = 0;
	/** 0 langue du système, 1 français, 2 anglais. */
	int32 Language = 0;
};

/** Ce que les réglages font de la caméra : facteurs signés, à multiplier par la vitesse de base. Un seul calcul pour tous les modes de jeu. */
struct FBSLookScale
{
	float MouseX = 1.f;
	float MouseY = 1.f;
	float PadX = 1.f;
	float PadY = 1.f;
};

namespace BSSettingsModel
{
	constexpr int32 FileVersion = 1;
	/** Hauteur de rendu de la 3D : au-delà, elle est calculée en Full HD puis agrandie. */
	constexpr int32 RenderHeight = 1080;

	/**
	 * Parcourt tous les réglages avec leur clé de fichier et leurs bornes : lecture, écriture, bornes et accès par clé passent
	 * tous par ici. V reçoit Flag(section, nom, bool&), Number(section, nom, double&, min, max), Whole(section, nom, int32&,
	 * min, max) et Choice(section, nom, int32&, noms).
	 */
	template <typename TSettings, typename TVisitor>
	void Visit(TSettings& S, TVisitor&& V)
	{
		V.Whole("video", "window_mode", S.WindowMode, 0, 2);
		V.Flag("video", "vsync", S.bVSync);
		V.Whole("video", "fps_cap", S.FpsCap, 0, 360);
		V.Number("video", "scale_3d", S.RenderScale, 0.5, 1.0);
		V.Flag("video", "native_resolution", S.bNativeResolution);
		V.Whole("video", "render_lines", S.RenderLines, 720, 2160);
		V.Flag("video", "adaptive_resolution", S.bAdaptive);
		V.Flag("video", "hardware_rays", S.bHardwareRays);
		V.Number("video", "brightness", S.Brightness, 0.7, 1.4);
		V.Whole("video", "window_lines", S.WindowLines, 0, 4320);
		V.Whole("video", "profile", S.Profile, 0, 3);
		V.Number("video", "bench_gpu", S.BenchGpu, -1.0, 100000.0);
		V.Number("video", "bench_cpu", S.BenchCpu, -1.0, 100000.0);
		V.Whole("video", "bench_card", S.BenchCard, 0, 2147483647);
		V.Whole("video", "quality", S.Quality, 0, 3);
		V.Flag("video", "taa", S.bTemporalAA);
		V.Number("video", "fov", S.Fov, 60.0, 110.0);
		V.Flag("video", "ssao", S.bAmbientOcclusion);
		V.Flag("video", "glow", S.bGlow);
		V.Whole("video", "shadows", S.Shadows, -1, 2);
		V.Whole("video", "fx_quality", S.Effects, -1, 2);
		V.Whole("video", "textures", S.Textures, -1, 2);
		V.Whole("video", "view_distance", S.ViewDistance, -1, 2);
		V.Whole("video", "reflections", S.Reflections, -1, 2);
		V.Whole("video", "global_light", S.GlobalLight, -1, 2);
		V.Number("video", "sharpness", S.Sharpness, 0.0, 1.0);
		V.Flag("video", "motion_blur", S.bMotionBlur);
		V.Flag("video", "show_fps", S.bShowFps);

		V.Number("audio", "master", S.Master, 0.0, 1.0);
		V.Number("audio", "music", S.Music, 0.0, 1.0);
		V.Number("audio", "sfx", S.Sfx, 0.0, 1.0);
		V.Number("audio", "ambience", S.Ambience, 0.0, 1.0);
		V.Number("audio", "voices", S.Voices, 0.0, 1.0);
		V.Number("audio", "ui", S.Interface, 0.0, 1.0);
		V.Flag("audio", "mono", S.bMono);
		V.Flag("audio", "night_mode", S.bNight);
		V.Flag("audio", "background", S.bBackgroundSound);

		V.Number("gameplay", "mouse_sensitivity", S.MouseSensitivity, 0.1, 3.0);
		V.Number("gameplay", "gamepad_sensitivity", S.PadSensitivity, 0.1, 3.0);
		V.Number("gameplay", "vertical_look", S.VerticalLook, 0.3, 2.0);
		V.Flag("gameplay", "invert_y", S.bInvertY);
		V.Flag("gameplay", "invert_x", S.bInvertX);
		V.Number("gameplay", "stick_dead_zone", S.StickDeadZone, 0.05, 0.5);
		V.Number("gameplay", "screen_shake", S.ScreenShake, 0.0, 1.0);
		V.Number("gameplay", "vibration", S.Vibration, 0.0, 1.0);
		V.Flag("gameplay", "hitstop", S.bHitstop);
		V.Flag("gameplay", "photosensitive", S.bPhotosensitive);
		V.Flag("gameplay", "reduce_motion", S.bReduceMotion);
		V.Number("gameplay", "number_size", S.NumberSize, 0.5, 2.0);
		V.Choice("gameplay", "cinematic_camera", S.Cinematic, {"full", "reduced", "off"});
		V.Flag("gameplay", "aim_cursor", S.bAimCursor);
		V.Flag("gameplay", "aim_assist", S.bAimAssist);
		V.Choice("gameplay", "target_lock", S.LockMode, {"toggle", "hold", "off"});
		V.Flag("gameplay", "target_lock_next", S.bLockNext);
		V.Flag("gameplay", "boss_framing", S.bBossFraming);
		V.Flag("gameplay", "offer_reserve", S.bOfferReserve);
		V.Flag("gameplay", "damage_cap", S.bDamageCap);
		// Bornes les plus larges entre hud.json et l'écran des options : aucune valeur proposée au joueur n'est refusée
		V.Number("gameplay", "hud_scale", S.HudScale, 0.75, 1.3);
		V.Number("gameplay", "hud_opacity", S.HudOpacity, 0.4, 1.0);
		V.Number("gameplay", "ui_scale", S.UiScale, 0.9, 1.6);
		V.Number("gameplay", "text_scale", S.TextScale, 1.0, 1.5);
		V.Flag("gameplay", "high_contrast", S.bHighContrast);
		V.Choice("gameplay", "key_art", S.KeyArt, {"auto", "xbox", "playstation", "switch"});
		V.Flag("gameplay", "hold_toggle", S.bHoldToggle);
		V.Flag("gameplay", "sound_captions", S.bCaptions);
		V.Number("gameplay", "game_speed", S.GameSpeed, 0.8, 1.0);
		V.Choice("gameplay", "colorblind_mode", S.Colorblind, {"none", "protanopia", "deuteranopia", "tritanopia"});
		V.Choice("gameplay", "language", S.Language, {"auto", "fr", "en"});
	}

	/** Lit une section ; une valeur absente, d'un autre type ou non finie garde le défaut, les autres sont bornées. */
	BESTSLAYER_API FBSGameSettings Read(const FBSSaveValue& Root);
	/** Écrit dans Root, sans toucher aux clés inconnues (réglages d'une version plus récente). */
	BESTSLAYER_API void Write(const FBSGameSettings& S, FBSSaveValue& Root);
	/** Accès par clé « section/nom ». Faux si la clé n'existe pas ou si la valeur est du mauvais type. */
	BESTSLAYER_API bool Set(FBSGameSettings& S, const std::string& Key, const FBSSaveValue& Value);
	BESTSLAYER_API FBSSaveValue Get(const FBSGameSettings& S, const std::string& Key);

	BESTSLAYER_API FBSLookScale LookOf(const FBSGameSettings& S);

	/** Échelle 3D à appliquer : celle du joueur, réduite pour ne pas dépasser MaxLines lignes (4K en 1080 : 0,5). */
	BESTSLAYER_API double EffectiveRenderScale(int32 WindowHeight, double Wanted, bool bNative, int32 MaxLines = RenderHeight);
	/** Qualité du jeu (0 basse à 3 épique) → r.MaterialQualityLevel, qu'Unreal numérote 0 bas, 2 moyen, 1 haut, 3 épique. Règle le détail des corps. */
	constexpr int32 MaterialQualityLevel(int32 Quality) { return Quality <= 0 ? 0 : (Quality == 1 ? 2 : (Quality == 2 ? 1 : 3)); }
	/** « fr » ou « en », d'après le réglage et la langue du système (« fr_CA », « de-DE »). */
	BESTSLAYER_API std::string LanguageOf(int32 Setting, const std::string& SystemLocale);

	// --- Actions et touches ---------------------------------------------------------------------------------------------
	BESTSLAYER_API const std::vector<FBSInputActionDef>& Actions();
	/** Nul si l'action n'existe pas. */
	BESTSLAYER_API const FBSInputActionDef* FindAction(const std::string& Id);
	BESTSLAYER_API FBSBindings DefaultBindings();
	BESTSLAYER_API EBSBindSlot SlotOf(const std::string& Key);
	/** Maj, Ctrl et Alt : les deux côtés du clavier sont la même touche (« RightShift » → « LeftShift »). */
	BESTSLAYER_API std::string Canonical(const std::string& Key);
	/** Touche connue et libre : ni réservée (Échap, F11, Start), ni mouvement de souris. */
	BESTSLAYER_API bool IsBindable(const std::string& Key);
	/** Faux : la molette, qui ne se tient pas, pour une action qui se tient (se déplacer, tourner la caméra, fiche, relance, interagir : forger se tient). */
	BESTSLAYER_API bool CanServe(const std::string& Action, const std::string& Key);
	/** « Gamepad_LeftStick_Up » → stick « Gamepad_Left2D » et sens Up. Faux si la touche n'est pas un sens de stick. */
	BESTSLAYER_API bool StickSideOf(const std::string& Key, std::string& Stick, EBSMapKind& Side);
	/** Part (0 à 1) d'un stick poussé dans un sens, portée dans le sens de l'axe voulu ; le sens opposé ne donne rien. X et Y : stick, puis résultat. */
	BESTSLAYER_API void StickSide(EBSMapKind From, EBSMapKind To, float& X, float& Y);
	/** Nom affiché, dans la disposition du joueur (« Espace », « Clic gauche », « RT ») ; « — » sans touche. */
	BESTSLAYER_API FString LabelOf(const std::string& Key, const FBSKeyLayout& Layout = FBSKeyLayout());

	/** Les deux actions peuvent avoir la même touche : une offre, et la caméra qu'elle suspend. */
	BESTSLAYER_API bool CanShare(const std::string& A, const std::string& B);
	/** Première action qui utilise déjà Key ; vide s'il n'y en a pas. */
	BESTSLAYER_API std::string FindConflict(const FBSBindings& B, const std::string& Action, const std::string& Key);
	/**
	 * Donne Key à Action. Les actions qui l'utilisaient reçoivent l'ancienne touche (échange) ; rend leurs identifiants.
	 * Sans effet si l'action ou la touche n'est pas valable.
	 */
	BESTSLAYER_API std::vector<std::string> Assign(FBSBindings& B, const std::string& Action, const std::string& Key);
	/** Actions, parmi celles que le jeu lit, qui n'auraient plus rien dans cet emplacement si Action prenait Key. */
	BESTSLAYER_API std::vector<std::string> LeftWithout(const FBSBindings& B, const std::string& Action, const std::string& Key);
	BESTSLAYER_API std::vector<std::string> EffectiveExtras(const FBSBindings& B, const std::string& Action);
	/** Actions qui ont une touche de clavier au départ et n'en ont plus. */
	BESTSLAYER_API std::vector<std::string> MissingKeyboard(const FBSBindings& B);

	/**
	 * Fichier → touches : touche inconnue ou réservée → défaut ; deux actions n'ont jamais la même. Une action absente du
	 * fichier (ajoutée par une mise à jour) cède toujours : elle ne défait aucun choix du joueur.
	 */
	BESTSLAYER_API FBSBindings ReadBindings(const FBSSaveValue& Saved);
	BESTSLAYER_API FBSSaveValue WriteBindings(const FBSBindings& B);

	/** Toutes les lignes du contexte d'entrées : touches choisies, touches fixes, sticks entiers quand c'est possible. */
	BESTSLAYER_API std::vector<FBSMappedKey> Resolve(const FBSBindings& B, const FBSKeyLayout& Layout);

	// --- Touches fixes : étal et pause, une seule liste pour la partie, la page des commandes et les invites ---------------
	/** Touches qui achètent l'article Slot (0 à 2), telles qu'Unreal les annonce : chiffres, rangée AZERTY, pavé, flèches, croix. */
	BESTSLAYER_API std::vector<std::string> ShopKeys(int32 Slot);
	BESTSLAYER_API std::vector<std::string> PauseKeys();
	/** L'autre nom de la même touche, avec ou sans Maj en AZERTY (« One » et « Ampersand ») ; vide pour les autres. */
	BESTSLAYER_API std::string TwinOf(const std::string& Key);
	/** Celles que le joueur n'a pas prises pour une action de combat (Mapped : Resolve) ; les deux noms d'une touche cèdent ensemble. */
	BESTSLAYER_API std::vector<std::string> FreeKeys(const std::vector<std::string>& Fixed, const std::vector<FBSMappedKey>& Mapped);
	/** Celle à montrer parmi plusieurs qui font la même chose : le chiffre d'abord (« 1 », jamais « & »), sinon la première. */
	BESTSLAYER_API std::string BestKey(const std::vector<std::string>& Shown, EBSBindSlot Slot);
}
