#include "UI/Menus/BSMenuOptions.h"
#include "BSMenuSilhouettes.h"
#include "Core/BSLangue.h"
#include "UI/Menus/BSKeyGlyph.h"

#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSMenuOptionsDetail
{
	using namespace BSMenuTint;

	constexpr int32 TabCount = 6;
	// La caméra d'abord : c'est ce qu'un joueur règle en premier
	constexpr int32 PlayTab = 0;
	constexpr int32 ScreenTab = 1;
	constexpr int32 VideoTab = 2;
	constexpr int32 SoundTab = 3;
	constexpr int32 ComfortTab = 4;
	constexpr int32 CommandsTab = 5;
	// Page des commandes : deux colonnes, sans défilement
	constexpr float KeyColumn = 552.f;
	constexpr float KeyCap = 142.f;
	constexpr float KeyPitch = 44.f;
	constexpr float KeyGroupH = 52.f;
	/** Textes agrandis : lignes deux fois plus hautes, réparties sur plusieurs pages. */
	constexpr float KeyPitchBig = 86.f;
	bool HasBigKeys() { return BSComfort::Get().TextScale > 1.15f; }
	float KeyStep() { return HasBigKeys() ? KeyPitchBig : KeyPitch; }

	FString KeyId(const FString& Action, bool bPad) { return FString(bPad ? TEXT("pad:") : TEXT("key:")) + Action; }
	constexpr int32 FpsSteps[] = {30, 60, 90, 120, 144, 165, 240, 0};
	constexpr int32 FpsCount = 8;

	int32 FpsIndex(int32 Limit)
	{
		for (int32 I = 0; I < FpsCount; ++I)
		{
			if (FpsSteps[I] == Limit)
			{
				return I;
			}
		}
		return FpsCount - 1;
	}

	// Pages en deux colonnes, au-dessus de l'aide
	constexpr float VideoColumn = 556.f;
	constexpr float VideoPitch = 52.f;
	constexpr float ScreenPitch = 54.f;
	constexpr float ComfortPitch = 60.f; // lue par qui a besoin de grand
	constexpr float PlayPitch = 62.f;
	// Témoins de luminosité : quatre ennemis, du plus noir au plus net
	constexpr float GaugeH = 136.f;
	constexpr float GaugeTextH = 72.f;
	constexpr float GaugeTone[] = {0.006f, 0.045f, 0.13f, 0.28f};
	/** Voile sur le jeu : presque levé là où l'on règle l'image. */
	constexpr float VeilFull = 0.72f;
	constexpr float VeilThin = 0.12f;

	/** Réglages que pose un profil : en toucher un, c'est quitter le profil. */
	const TCHAR* const ProfileRows[] = {TEXT("quality"), TEXT("rays"), TEXT("shadows"), TEXT("fx"), TEXT("lines"), TEXT("render_scale"), TEXT("adaptive"), TEXT("taa"), TEXT("ssao"), TEXT("glow"),
		TEXT("textures"), TEXT("distance"), TEXT("reflections"), TEXT("gi")};

	/** 0 : 1080 lignes, 1 : 1440, 2 : autant que l'écran. */
	int32 LinesIndex(const FBSMenuSettings& S) { return S.bNativeResolution ? 2 : (S.RenderLines >= 1440 ? 1 : 0); }

	/** −1, 0, 1, 2 en boucle : « suit la qualité graphique » d'abord. */
	int32 CycleDetail(int32 V, int32 Step) { return ((V + 1 + Step) % 4 + 4) % 4 - 1; }

	FString Percent(float V)
	{
		return BSLangue::Percent(FMath::RoundToInt(V * 100.f));
	}

	int32 Cycle(int32 V, int32 Step, int32 Count)
	{
		return ((V + Step) % Count + Count) % Count;
	}

	/** Touches de départ, sans joueur ouvert (aperçus, essais). */
	const TArray<FBSMenuCommand> StartCommands = {
		{BS_N("Se déplacer"), TEXT("Z Q S D"), TEXT("Stick gauche")},
		{BS_N("Viser"), TEXT("Souris"), TEXT("Stick droit")},
		{BS_N("Attaque"), TEXT("Clic gauche"), TEXT("RT")},
		{BS_N("Compétence"), TEXT("Clic droit"), TEXT("LT")},
		{BS_N("Ultime"), TEXT("E"), TEXT("Y")},
		{BS_N("Saut"), TEXT("Espace"), TEXT("A")},
		{BS_N("Dash"), BS_N("Maj gauche"), TEXT("RB")},
		{BS_N("Verrouiller une cible"), TEXT("A"), TEXT("R3")},
		{BS_N("Interagir"), TEXT("F"), TEXT("X")},
		{BS_N("Ouvrir les cartes en réserve"), TEXT("C"), TEXT("LB")},
		{BS_N("Fiche du héros (tenir)"), TEXT("Tab"), TEXT("Vue")},
		{BS_N("Pause"), TEXT("Échap"), TEXT("Start")},
	};
}

int32 BSMenuOptions::CinematicOf(const FBSMenuSettings& S)
{
	const int32 Wanted = FMath::Clamp(S.Cinematic, 0, 2);
	return S.bReduceMotion ? FMath::Max(Wanted, 1) : Wanted;
}

FBSMenuSettings BSMenuOptions::Clamp(const FBSMenuSettings& In)
{
	FBSMenuSettings S = In;
	for (float* V : {&S.Master, &S.Music, &S.Effects, &S.Ambience, &S.Voices, &S.Interface})
	{
		*V = FMath::Clamp(*V, 0.f, 1.f);
	}
	S.WindowMode = FMath::Clamp(S.WindowMode, 0, 2);
	S.FpsLimit = BSMenuOptionsDetail::FpsSteps[BSMenuOptionsDetail::FpsIndex(S.FpsLimit)];
	S.RenderScale = FMath::Clamp(S.RenderScale, 0.5f, 1.f);
	S.Quality = FMath::Clamp(S.Quality, 0, 3);
	S.RenderLines = FMath::Clamp(S.RenderLines, 720, 2160);
	S.Brightness = FMath::Clamp(S.Brightness, 0.7f, 1.4f);
	S.WindowLines = FMath::Max(S.WindowLines, 0);
	S.Profile = FMath::Clamp(S.Profile, 0, 3);
	const FBSMenuHudBounds& Hud = HudBounds();
	S.HudScale = FMath::Clamp(S.HudScale, Hud.ScaleMin, Hud.ScaleMax);
	S.HudOpacity = FMath::Clamp(S.HudOpacity, Hud.OpacityMin, Hud.OpacityMax);
	S.Colorblind = FMath::Clamp(S.Colorblind, 0, 3);
	S.Cinematic = FMath::Clamp(S.Cinematic, 0, 2);
	S.TextScale = FMath::Clamp(S.TextScale, BSComfort::TextMin, BSComfort::TextMax);
	S.KeyArt = FMath::Clamp(S.KeyArt, 0, 3);
	S.Language = FMath::Clamp(S.Language, 0, 2);
	S.GameSpeed = FMath::Clamp(S.GameSpeed, 0.8f, 1.f);
	S.LockMode = FMath::Clamp(S.LockMode, 0, 2);
	S.MouseSensitivity = FMath::Clamp(S.MouseSensitivity, 0.1f, 3.f);
	S.PadSensitivity = FMath::Clamp(S.PadSensitivity, 0.1f, 3.f);
	S.Fov = FMath::Clamp(S.Fov, 60.f, 110.f);
	S.Shadows = FMath::Clamp(S.Shadows, -1, 2);
	for (int32* V : {&S.EffectsQuality, &S.Textures, &S.ViewDistance, &S.Reflections, &S.GlobalLight}) { *V = FMath::Clamp(*V, -1, 2); }
	S.Sharpness = FMath::Clamp(S.Sharpness, 0.f, 1.f);
	S.VerticalLook = FMath::Clamp(S.VerticalLook, 0.3f, 2.f);
	S.StickDeadZone = FMath::Clamp(S.StickDeadZone, 0.05f, 0.5f);
	S.ScreenShake = FMath::Clamp(S.ScreenShake, 0.f, 1.f);
	S.Vibration = FMath::Clamp(S.Vibration, 0.f, 1.f);
	S.NumberSize = FMath::Clamp(S.NumberSize, 0.5f, 2.f);
	return S;
}

namespace BSMenuOptionsDetail
{
	FBSMenuHudBounds& Bounds()
	{
		static FBSMenuHudBounds Now;
		return Now;
	}
}

const FBSMenuHudBounds& BSMenuOptions::HudBounds() { return BSMenuOptionsDetail::Bounds(); }

void BSMenuOptions::SetHudBounds(const FBSFlatJson& Hud)
{
	const FBSMenuHudBounds Base;
	FBSMenuHudBounds& Now = BSMenuOptionsDetail::Bounds();
	Now.ScaleMin = Hud.NumberOr(TEXT("hud_scale_min"), Base.ScaleMin);
	Now.ScaleMax = Hud.NumberOr(TEXT("hud_scale_max"), Base.ScaleMax);
	Now.OpacityMin = Hud.NumberOr(TEXT("hud_opacity_min"), Base.OpacityMin);
	Now.OpacityMax = Hud.NumberOr(TEXT("hud_opacity_max"), Base.OpacityMax);
}

FString BSMenuOptions::HelpOf(const FString& Id)
{
	struct FHelp
	{
		const TCHAR* Id;
		const TCHAR* Text;
	};
	static const FHelp Rows[] = {
		{TEXT("master"), BS_N("Règle tous les sons du jeu d'un coup.")},
		{TEXT("music"), BS_N("Musique des menus, des vagues et des boss.")},
		{TEXT("effects"), BS_N("Coups, explosions, ennemis et héros.")},
		{TEXT("ambience"), BS_N("Bruits de fond de l'arène : machines, vent, foule.")},
		{TEXT("voices"), BS_N("Souffles, douleur et cris des héros.")},
		{TEXT("interface"), BS_N("Sons des menus, des cartes et des ramassages.")},
		{TEXT("night"), BS_N("Les gros coups baissent, les bruits faibles montent : tout s'entend sans réveiller personne.")},
		{TEXT("mono"), BS_N("Coups et dangers arrivent pareils aux deux oreilles ; musique et ambiance gardent leur largeur. Les sous-titres donnent la direction.")},
		{TEXT("profile"), BS_N("« Ce PC » suit la mesure de ta machine. « 60 images/s » coupe les rayons et vise la fluidité.")},
		{TEXT("measure"), BS_N("Quelques secondes de calcul, image figée, puis les réglages de ce PC se posent tout seuls.")},
		{TEXT("window"), BS_N("Le plein écran fenêtré laisse passer d'un programme à l'autre sans coupure.")},
		{TEXT("window_size"), BS_N("Taille de la fenêtre ou du plein écran. Sans effet en plein écran fenêtré, qui prend tout l'écran.")},
		{TEXT("vsync"), BS_N("Évite que l'image se déchire, au prix d'un léger retard des commandes.")},
		{TEXT("fps"), BS_N("Plafonne les images par seconde : moins de bruit et de chaleur.")},
		{TEXT("brightness"), BS_N("Monte-la si les ennemis se perdent dans les coins sombres de l'arène.")},
		{TEXT("quality"), BS_N("Lumières, reflets et effets. À baisser si le jeu saccade.")},
		{TEXT("rays"), BS_N("Lumière et ombres plus justes, calculées par la carte graphique. Le réglage le plus coûteux.")},
		{TEXT("lines"), BS_N("Finesse avant agrandissement. 1080p suffit souvent en 4K : l'image est reconstruite, les textes restent nets.")},
		{TEXT("render_scale"), BS_N("Baisse la finesse de la 3D pour gagner en fluidité ; les textes restent nets.")},
		{TEXT("adaptive"), BS_N("Quand la vague est trop lourde, la 3D perd un peu de finesse au lieu de saccader, puis la retrouve.")},
		{TEXT("shadows"), BS_N("Finesse des ombres, à part de la qualité graphique.")},
		{TEXT("fx"), BS_N("Quantité de particules et de lumières des effets.")},
		{TEXT("fov"), BS_N("Largeur de ce que montre la caméra. Plus large : on voit venir, mais tout est plus petit.")},
		{TEXT("taa"), BS_N("Adoucit les bords et reconstruit la finesse perdue. À couper si l'image paraît floue.")},
		{TEXT("ssao"), BS_N("Ombres douces dans les creux et sous les objets.")},
		{TEXT("glow"), BS_N("Lueur autour des lumières vives et des effets.")},
		{TEXT("textures"), BS_N("Finesse des matières. Joue surtout sur la mémoire de la carte graphique.")},
		{TEXT("distance"), BS_N("Jusqu'où le décor garde tous ses détails. Soulage aussi le processeur.")},
		{TEXT("reflections"), BS_N("Reflets sur le métal, l'eau et les sols polis.")},
		{TEXT("gi"), BS_N("Lumière qui rebondit d'un mur à l'autre. Pèse lourd sur la carte graphique.")},
		{TEXT("sharpness"), BS_N("Accentue les contours. Utile quand la 3D est calculée plus petite que l'écran.")},
		{TEXT("blur"), BS_N("Traînée quand la caméra tourne. Coupé, les ennemis restent nets.")},
		{TEXT("show_fps"), BS_N("Petit compteur en haut de l'écran, en partie comme dans les menus.")},
		{TEXT("background"), BS_N("Le jeu s'entend encore quand tu passes sur une autre fenêtre.")},
		{TEXT("vertical"), BS_N("Vitesse de haut en bas, par rapport à celle de gauche à droite. Souris et stick.")},
		{TEXT("invert_x"), BS_N("Pousser à droite fait regarder à gauche.")},
		{TEXT("dead_zone"), BS_N("Monte-la si la caméra ou le héros bouge tout seul, baisse-la pour des sticks plus vifs.")},
		{TEXT("vibration"), BS_N("Force des vibrations de la manette.")},
		{TEXT("shake"), BS_N("Force des secousses de caméra aux impacts.")},
		{TEXT("mouse"), BS_N("Vitesse de la caméra à la souris.")},
		{TEXT("pad"), BS_N("Vitesse de la caméra au stick droit.")},
		{TEXT("invert"), BS_N("Pousser vers le haut fait regarder vers le bas.")},
		{TEXT("assist"), BS_N("Le stick ralentit près d'un ennemi et les coups se tournent vers lui.")},
		{TEXT("lock"), BS_N("Garde ta caméra sur un ennemi : un appui, ou tant que tu tiens la touche. Bouge la vue d'un coup sec pour changer de cible.")},
		{TEXT("lock_next"), BS_N("Ta cible tombe : la plus proche dans ton champ prend sa place.")},
		{TEXT("boss_framing"), BS_N("La caméra recule et se relève pour te montrer le boss entier, avec le bras qui prépare son coup.")},
		{TEXT("aim_cursor"), BS_N("Petit viseur au centre : il s'écarte à chaque attaque et cerne l'ennemi à portée.")},
		{TEXT("hitstop"), BS_N("L'image se fige un court instant quand un coup porte.")},
		{TEXT("numbers"), BS_N("Taille des dégâts affichés au-dessus des ennemis.")},
		{TEXT("hud_scale"), BS_N("Taille de la vie, des capacités, de l'or et des objets pendant la partie.")},
		{TEXT("hud_opacity"), BS_N("Rend l'affichage de la partie plus discret.")},
		{TEXT("language"), BS_N("Français ou anglais, tout de suite. En ligne, chacun garde la sienne.")},
		{TEXT("text_scale"), BS_N("Agrandit tous les textes, en partie et dans les menus. Joue de loin : 130 % ou plus.")},
		{TEXT("contrast"), BS_N("Textes plus clairs, fonds plus sombres, ombres plus nettes.")},
		{TEXT("key_art"), BS_N("Dessin des boutons à l'écran. Si ta manette n'est pas reconnue, choisis-la ici.")},
		{TEXT("captions"), BS_N("Écrit les sons qui préviennent d'un danger, avec leur direction.")},
		{TEXT("hold"), BS_N("Pour l'attaque et la fiche du héros. Appuyer : un appui suffit à les tenir, le suivant les relâche.")},
		{TEXT("speed"), BS_N("Ralentit toute la partie en solo. En ligne, le jeu reste à 100 %.")},
		{TEXT("colorblind"), BS_N("Change les couleurs de danger pour qu'elles restent faciles à distinguer.")},
		{TEXT("cinematic"), BS_N("Arrivée et mort des boss et du héros : complets, plan fixe, ou sans coupure.")},
		{TEXT("reserve"), BS_N("Les cartes attendent ta touche au lieu de couper le combat.")},
		{TEXT("motion"), BS_N("Moins de secousses et de mouvements de caméra ; menus sans animation.")},
		{TEXT("flash"), BS_N("Adoucit les éclairs blancs et les lumières qui clignotent.")},
	};
	for (const FHelp& Row : Rows)
	{
		if (Id == FString(Row.Id)) { return BSLangue::Tr(FString(Row.Text)); }
	}
	return FString();
}

float BSMenuOptions::BusVolume(const FBSMenuSettings& S, float Bus)
{
	return FMath::Clamp(S.Master, 0.f, 1.f) * FMath::Clamp(Bus, 0.f, 1.f);
}

float* FBSMenuOptionsScreen::SliderOf(const FString& Id, float& Lo, float& Hi, float& Step)
{
	auto Is = [&Id](const TCHAR* Name) { return Id == FString(Name); };
	Lo = 0.f;
	Hi = 1.f;
	Step = 0.05f;
	if (Is(TEXT("master"))) { return &Settings.Master; }
	if (Is(TEXT("music"))) { return &Settings.Music; }
	if (Is(TEXT("effects"))) { return &Settings.Effects; }
	if (Is(TEXT("ambience"))) { return &Settings.Ambience; }
	if (Is(TEXT("voices"))) { return &Settings.Voices; }
	if (Is(TEXT("interface"))) { return &Settings.Interface; }
	if (Is(TEXT("render_scale"))) { Lo = 0.5f; return &Settings.RenderScale; }
	if (Is(TEXT("brightness"))) { Lo = 0.7f; Hi = 1.4f; return &Settings.Brightness; }
	if (Is(TEXT("hud_scale"))) { Lo = BSMenuOptions::HudBounds().ScaleMin; Hi = BSMenuOptions::HudBounds().ScaleMax; return &Settings.HudScale; }
	if (Is(TEXT("hud_opacity"))) { Lo = BSMenuOptions::HudBounds().OpacityMin; Hi = BSMenuOptions::HudBounds().OpacityMax; return &Settings.HudOpacity; }
	if (Is(TEXT("text_scale"))) { Lo = BSComfort::TextMin; Hi = BSComfort::TextMax; return &Settings.TextScale; }
	if (Is(TEXT("speed"))) { Lo = 0.8f; return &Settings.GameSpeed; }
	if (Is(TEXT("mouse"))) { Lo = 0.1f; Hi = 3.f; return &Settings.MouseSensitivity; }
	if (Is(TEXT("pad"))) { Lo = 0.1f; Hi = 3.f; return &Settings.PadSensitivity; }
	if (Is(TEXT("vertical"))) { Lo = 0.3f; Hi = 2.f; return &Settings.VerticalLook; }
	if (Is(TEXT("dead_zone"))) { Lo = 0.05f; Hi = 0.5f; return &Settings.StickDeadZone; }
	if (Is(TEXT("sharpness"))) { return &Settings.Sharpness; }
	if (Is(TEXT("fov"))) { Lo = 60.f; Hi = 110.f; Step = 1.f; return &Settings.Fov; }
	if (Is(TEXT("shake"))) { return &Settings.ScreenShake; }
	if (Is(TEXT("numbers"))) { Lo = 0.5f; Hi = 2.f; Step = 0.1f; return &Settings.NumberSize; }
	if (Is(TEXT("vibration"))) { return &Settings.Vibration; }
	return nullptr;
}

void FBSMenuOptionsScreen::Rebuild()
{
	using namespace BSMenuOptionsDetail;
	TArray<FBSMenuItem> Out;
	const FBSMenuRect F = Frame();
	const float X = F.X + 48.f;
	const float W = F.W - 96.f;
	const FString Tabs[TabCount] = {T(TEXT("options.jeu")), BS_TR("Écran"), BS_TR("Graphismes"), T(TEXT("options.audio")), BS_TR("Confort"), T(TEXT("options.commandes"))};
	const float TabW = (W - static_cast<float>(TabCount - 1) * 12.f) / static_cast<float>(TabCount);
	for (int32 I = 0; I < TabCount; ++I)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("tab:")) + FString::FromInt(I);
		It.Label = Tabs[I];
		It.Kind = EBSMenuItemKind::Segment;
		It.bOn = I == Tab;
		It.Rect = {X + (TabW + 12.f) * static_cast<float>(I), F.Y + 122.f, TabW, 56.f};
		Out.Add(It);
	}
	float Y = F.Y + 206.f;
	Heads.Reset();
	constexpr float Pitches[TabCount] = {PlayPitch, ScreenPitch, VideoPitch, 68.f, ComfortPitch, 68.f};
	const float Pitch = Pitches[Tab];
	float RowX = X;
	float RowW = W;
	auto Row = [&](const TCHAR* Id, const FString& Label, EBSMenuItemKind Kind, const FString& Value, float Ratio)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Kind = Kind;
		It.Value = Value;
		It.Ratio = Ratio;
		It.Rect = {RowX, Y, RowW, Pitch - 4.f};
		Y += Pitch;
		Out.Add(It);
	};
	auto Slide = [&](const TCHAR* Id, const FString& Label)
	{
		float Lo = 0.f;
		float Hi = 1.f;
		float Step = 0.05f;
		const float* V = SliderOf(FString(Id), Lo, Hi, Step);
		const FString Shown = V == &Settings.Fov ? FString::FromInt(FMath::RoundToInt(Settings.Fov)) + FString(TEXT("\u00A0°")) : Percent(V != nullptr ? *V : 0.f);
		Row(Id, Label, EBSMenuItemKind::Slider, Shown, V != nullptr ? (*V - Lo) / (Hi - Lo) : 0.f);
	};
	auto Pick = [&](const TCHAR* Id, const FString& Label, const FString& Value) { Row(Id, Label, EBSMenuItemKind::Option, Value, 0.f); };
	auto Switch = [&](const TCHAR* Id, const FString& Label, bool bOn) { Pick(Id, Label, (bOn ? BS_TR("réglage|Oui") : BS_TR("réglage|Non"))); };
	const auto Column = [&](float At, float Top)
	{
		RowX = At;
		RowW = VideoColumn;
		Y = Top;
	};
	const auto Head = [&](const FString& Title)
	{
		Heads.Add(FKeyGroup{Title, RowX, Y + 24.f});
		Y += 38.f;
	};
	Gauge = FBSMenuRect();
	const float RightX = F.Right() - 48.f - VideoColumn;
	if (Tab == SoundTab)
	{
		Slide(TEXT("master"), T(TEXT("options.volume_general")));
		Slide(TEXT("music"), T(TEXT("options.musique")));
		Slide(TEXT("effects"), T(TEXT("options.effets")));
		Slide(TEXT("ambience"), BS_TR("Ambiance"));
		Slide(TEXT("voices"), BS_TR("Voix"));   // souffles et cris des héros (S1) : il règle de nouveau quelque chose
		Slide(TEXT("interface"), T(TEXT("options.interface")));
		Switch(TEXT("night"), BS_TR("Mode nuit"), Settings.bNight);
		Switch(TEXT("mono"), BS_TR("Son mono"), Settings.bMono);
		Switch(TEXT("background"), BS_TR("Son en arrière-plan"), Settings.bBackgroundSound);
	}
	else if (Tab == ScreenTab)
	{
		const TCHAR* Modes[] = {TEXT("options.plein_ecran"), TEXT("options.plein_ecran_fenetre"), TEXT("options.fenetre")};
		const float Top = Y;
		Column(X, Top);
		Head(BS_TR("Image"));
		Slide(TEXT("brightness"), BS_TR("Luminosité"));
		Gauge = {RowX, Y + 8.f, RowW, GaugeH};
		Y = Gauge.Bottom() + GaugeTextH;
		Head(BS_TR("Affichage"));
		const bool bBorderless = Settings.WindowMode == 1;
		Pick(TEXT("window"), T(TEXT("options.mode_d_affichage")), Machine.bWindow ? T(Modes[Settings.WindowMode]) : BS_TR("Celui de l'éditeur"));
		Out[Out.Num() - 1].bEnabled = Machine.bWindow;
		Pick(TEXT("window_size"), BS_TR("Taille"), !Machine.bWindow || bBorderless || Settings.WindowLines == 0 ? BS_TR("Automatique") : FString::FromInt(Settings.WindowLines) + FString(TEXT("p")));
		Out[Out.Num() - 1].bEnabled = Machine.bWindow && !bBorderless;
		Slide(TEXT("fov"), T(TEXT("options.champ_de_vision")));
		Column(RightX, Top);
		Head(BS_TR("images|Cadence"));
		Pick(TEXT("fps"), T(TEXT("options.limite_d_images_s")),
			Settings.FpsLimit == 0 ? T(TEXT("options.illimite")) : Texts.Format(TEXT("options.fps"), {FString::FromInt(Settings.FpsLimit)}));
		Switch(TEXT("vsync"), T(TEXT("options.synchronisation_verticale")), Settings.bVSync);
		Switch(TEXT("show_fps"), BS_TR("Afficher les images/s"), Settings.bShowFps);
		Head(BS_TR("Finesse de l'image"));
		const FString Ceil[] = {FString(TEXT("1080p")), FString(TEXT("1440p")), BS_TR("Tout l'écran")};
		Pick(TEXT("lines"), BS_TR("Résolution 3D max"), Ceil[LinesIndex(Settings)]);
		Slide(TEXT("render_scale"), BS_TR("Résolution 3D"));
		// À la taille de l'écran, l'échelle ne commande plus rien
		Out[Out.Num() - 1].bEnabled = !Settings.bNativeResolution;
		Switch(TEXT("adaptive"), BS_TR("Résolution dynamique"), Settings.bAdaptive);
		Slide(TEXT("sharpness"), BS_TR("Netteté"));
	}
	else if (Tab == VideoTab)
	{
		const FString Levels[] = {T(TEXT("options.fx_quality.low")), T(TEXT("options.fx_quality.medium")), T(TEXT("options.fx_quality.high")), BS_TR("Très haute")};
		const FString Details[] = {BS_SAY("Auto (%s)", Levels[Settings.Quality]), Levels[0], Levels[1], Levels[3]}; // BSSettingsSubsystem, LevelOf : 0, 1 et 3
		if (Machine.ForProfile)
		{
			const FString Profiles[] = {BS_TR("Ce PC"), BS_TR("60 images/s"), BS_TR("Belle image"), BS_TR("Personnalisée")};
			Pick(TEXT("profile"), BS_TR("Image réglée pour"), Profiles[Settings.Profile]);
		}
		const float Top = Y + 6.f;
		Column(X, Top);
		Head(BS_TR("Détail"));
		Pick(TEXT("quality"), BS_TR("Qualité graphique"), Levels[Settings.Quality]);
		Pick(TEXT("textures"), BS_TR("Textures"), Details[Settings.Textures + 1]);
		Pick(TEXT("shadows"), T(TEXT("options.ombres")), Details[Settings.Shadows + 1]);
		Pick(TEXT("fx"), T(TEXT("options.fx_quality")), Details[Settings.EffectsQuality + 1]);
		Pick(TEXT("distance"), BS_TR("Décor lointain"), Details[Settings.ViewDistance + 1]);
		if (Machine.ForProfile)
		{
			Y += 8.f;
			Head(BS_TR("Ce PC"));
			FBSMenuItem Measure;
			Measure.Id = TEXT("measure");
			Measure.Label = Machine.Bench.IsEmpty() ? BS_TR("Mesurer ce PC") : BS_TR("Mesurer à nouveau");
			Measure.Kind = EBSMenuItemKind::Button;
			Measure.Rect = {RowX + RowW - 250.f, Y + 6.f, 250.f, 48.f};
			Out.Add(Measure);
		}
		Column(RightX, Top);
		Head(BS_TR("Lumière"));
		Pick(TEXT("gi"), BS_TR("Éclairage"), Details[Settings.GlobalLight + 1]);
		Pick(TEXT("reflections"), BS_TR("Reflets"), Details[Settings.Reflections + 1]);
		Switch(TEXT("rays"), BS_TR("Ray tracing"), Settings.bHardwareRays);
		if (!Machine.bRays)
		{
			Out[Out.Num() - 1].Value = BS_TR("Non pris en charge");
			Out[Out.Num() - 1].bEnabled = false;
		}
		Switch(TEXT("ssao"), BS_TR("Ombres de contact"), Settings.bAmbientOcclusion);
		Switch(TEXT("glow"), T(TEXT("options.halo_lumineux_glow")), Settings.bGlow);
		Y += 8.f;
		Head(BS_TR("Mouvement"));
		Switch(TEXT("taa"), T(TEXT("options.taa")), Settings.bTemporalAA);
		// « Moins d'animation » le coupe d'office
		Switch(TEXT("blur"), BS_TR("Flou de mouvement"), Settings.bMotionBlur && !Settings.bReduceMotion);
		Out[Out.Num() - 1].bEnabled = !Settings.bReduceMotion;
	}
	else if (Tab == PlayTab)
	{
		const float Top = Y;
		Column(X, Top);
		if (bAimWired)
		{
			Head(BS_TR("Souris et caméra"));
			Slide(TEXT("mouse"), T(TEXT("options.sensibilite_souris")));
			Slide(TEXT("vertical"), BS_TR("Vitesse verticale"));
			Switch(TEXT("invert"), T(TEXT("options.inverser_l_axe_vertical")), Settings.bInvertY);
			Switch(TEXT("invert_x"), BS_TR("Inverser l'axe horizontal"), Settings.bInvertX);
		}
		Head(BS_TR("Manette"));
		if (bAimWired) { Slide(TEXT("pad"), T(TEXT("options.sensibilite_manette"))); }
		Slide(TEXT("dead_zone"), BS_TR("Zone morte des sticks"));
		Slide(TEXT("vibration"), BS_TR("Vibrations"));
		Column(RightX, Top);
		Head(BS_TR("Combat"));
		Switch(TEXT("assist"), BS_TR("Aide à la visée"), Settings.bAimAssist);
		const TCHAR* Locks[] = {BS_N("Appuyer"), BS_N("Tenir"), BS_N("Jamais")};
		Pick(TEXT("lock"), BS_TR("Verrouillage de cible"), BSLangue::Tr(FString(Locks[Settings.LockMode])));
		Switch(TEXT("lock_next"), BS_TR("Cible suivante auto"), Settings.bLockNext);
		Out[Out.Num() - 1].bEnabled = Settings.LockMode < 2;
		Switch(TEXT("aim_cursor"), T(TEXT("options.aim_cursor")), Settings.bAimCursor);
		Switch(TEXT("reserve"), BS_TR("Cartes en réserve"), Settings.bOfferReserve);
		Head(BS_TR("Impacts"));
		Slide(TEXT("shake"), T(TEXT("options.secousse_de_l_ecran")));
		Switch(TEXT("hitstop"), T(TEXT("options.arret_sur_image_a")), Settings.bHitstop);
	}
	else if (Tab == ComfortTab)
	{
		const TCHAR* Blind[] = {TEXT("options.colorblind.none"), TEXT("options.colorblind.protanopia"), TEXT("options.colorblind.deuteranopia"), TEXT("options.colorblind.tritanopia")};
		const float Top = Y;
		Column(X, Top);
		Head(BS_TR("Lire"));
		const FString Tongues[] = {BS_TR("Celle du système"), FString(TEXT("Français")), FString(TEXT("English"))};
		Pick(TEXT("language"), BS_TR("Langue"), Tongues[Settings.Language]);
		Slide(TEXT("text_scale"), BS_TR("Taille des textes"));
		Switch(TEXT("contrast"), BS_TR("Contraste élevé"), Settings.bHighContrast);
		const FString Arts[] = {BS_TR("Selon la manette"), FString(TEXT("Xbox")), FString(TEXT("PlayStation")), FString(TEXT("Switch"))};
		Pick(TEXT("key_art"), BS_TR("Boutons affichés"), Arts[Settings.KeyArt]);
		Slide(TEXT("hud_scale"), T(TEXT("options.hud_scale")));
		Slide(TEXT("hud_opacity"), T(TEXT("options.hud_opacity")));
		Slide(TEXT("numbers"), BS_TR("Taille des dégâts"));
		Pick(TEXT("colorblind"), T(TEXT("options.colorblind_mode")), T(Blind[Settings.Colorblind]));
		Column(F.Right() - 48.f - VideoColumn, Top);
		Head(BS_TR("Jouer"));
		Pick(TEXT("hold"), BS_TR("Touches à maintenir"), (Settings.bHoldToggle ? BS_TR("Appuyer") : BS_TR("Maintenir")));
		Slide(TEXT("speed"), BS_TR("Vitesse en solo"));
		Switch(TEXT("captions"), BS_TR("Sous-titrer les sons"), Settings.bCaptions);
		const TCHAR* Shots[] = {TEXT("options.cinematic_camera.full"), TEXT("options.cinematic_camera.reduced"), TEXT("options.cinematic_camera.off")};
		Pick(TEXT("cinematic"), BS_TR("Plans de cinéma"), T(Shots[Settings.Cinematic]));
		Switch(TEXT("boss_framing"), BS_TR("Caméra des grands boss"), Settings.bBossFraming);
		Switch(TEXT("motion"), BS_TR("Moins d'animation"), Settings.bReduceMotion);
		Switch(TEXT("flash"), T(TEXT("options.attenuer_les_flashs")), Settings.bPhotosensitive);
	}
	KeyLines.Reset();
	KeyGroups.Reset();
	if (Tab == CommandsTab && Keys != nullptr) { LayKeys(Out); }
	FBSMenuItem Close;
	Close.Id = TEXT("close");
	Close.Label = T(TEXT("menu.back"));
	Close.Tag = Env.bPad ? TEXT("B") : TEXT("Échap");
	Close.Kind = EBSMenuItemKind::Button;
	Close.Rect = {F.Right() - 48.f - 260.f, F.Bottom() - 88.f, 260.f, 56.f};
	Out.Add(Close);
	FBSMenuItem Reset = Close;
	Reset.Id = TEXT("defaults");
	Reset.Label = BS_TR("Valeurs par défaut");
	Reset.Tag = FString();
	Reset.Rect = {X, F.Bottom() - 88.f, 300.f, 56.f};
	if (Tab == CommandsTab)
	{
		Reset.Id = TEXT("default_keys");
		Reset.Label = BS_TR("Touches d'origine");
	}
	if (Tab != CommandsTab || Keys != nullptr) { Out.Add(Reset); }
	if (Tab == CommandsTab && KeyPages > 1)
	{
		FBSMenuItem Turn = Close;
		Turn.Id = TEXT("keys_page");
		Turn.Tag = FString();
		Turn.Label = BS_SAY("Page %d / %d", KeyPage + 1, KeyPages);
		Turn.Rect = {F.X + F.W * 0.5f - 110.f, F.Bottom() - 88.f, 220.f, 56.f};
		Out.Add(Turn);
	}
	Page.Set(Out, FString(TEXT("tab:")) + FString::FromInt(Tab));
}

/** Les groupes remplissent la colonne de gauche jusqu'à la moitié des lignes, puis celle de droite ; en grand, chaque colonne jusqu'au bas. */
void FBSMenuOptionsScreen::LayKeys(TArray<FBSMenuItem>& Out)
{
	using namespace BSMenuOptionsDetail;
	const FBSMenuRect F = Frame();
	const float Top = F.Y + 236.f;
	float X = F.X + 48.f;
	float Y = Top;
	FString Group;
	const TArray<FBSMenuKeyRow> Rows = Keys->Rows();
	const bool bBig = HasBigKeys();
	const float Step = KeyStep();
	const float Foot = F.Bottom() - 146.f;
	int32 Leaf = 0;
	const auto RowsOf = [&Rows](int32 From)
	{
		int32 N = 0;
		while (From + N < Rows.Num() && Rows[From + N].Group == Rows[From].Group) { ++N; }
		return static_cast<float>(N);
	};
	// Combien de pages : la mise en place se fait à blanc, puis pour de bon
	const auto NextColumn = [&](int32& Page01, float& ColX, float& RowY)
	{
		Page01 += ColX > F.X + 100.f ? 1 : 0;
		ColX = ColX > F.X + 100.f ? F.X + 48.f : F.Right() - 48.f - KeyColumn;
		RowY = Top;
	};
	KeyPages = 1;
	if (bBig)
	{
		float ColX = X;
		float RowY = Top;
		int32 Last = 0;
		for (int32 I = 0; I < Rows.Num(); I += FMath::RoundToInt(RowsOf(I)))
		{
			const float High = KeyGroupH - 32.f + RowsOf(I) * Step;
			if (RowY > Top && RowY + High > Foot) { NextColumn(Last, ColX, RowY); }
			RowY += High + 32.f;
		}
		KeyPages = Last + 1;
	}
	KeyPage = FMath::Clamp(KeyPage, 0, KeyPages - 1);
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const FBSMenuKeyRow& Row = Rows[I];
		if (I == 0 || !(Row.Group == Group))
		{
			if (bBig)
			{
				if (Y > Top && Y + KeyGroupH - 32.f + RowsOf(I) * Step > Foot) { NextColumn(Leaf, X, Y); }
			}
			else if (I * 2 >= Rows.Num() && X < F.X + 100.f)
			{
				X = F.Right() - 48.f - KeyColumn;
				Y = Top;
			}
			Group = Row.Group;
			if (Leaf == KeyPage) { KeyGroups.Add(FKeyGroup{Group, X, Y}); }
			Y += KeyGroupH - 32.f;
		}
		const FBSMenuRect Line{X, Y, KeyColumn, Step - (bBig ? 12.f : 6.f)};
		if (Leaf == KeyPage) { KeyLines.Add(FKeyLine{Row, Line}); }
		for (int32 Slot01 = 0; Slot01 < 2 && Leaf == KeyPage; ++Slot01)
		{
			FBSMenuItem It;
			It.Id = KeyId(Row.Id, Slot01 == 1);
			It.Label = Row.Keys[Slot01];
			It.Kind = EBSMenuItemKind::Custom;
			It.Rect = {Line.Right() - KeyCap * static_cast<float>(2 - Slot01) - (Slot01 == 0 ? 10.f : 0.f), Y, KeyCap, Line.H};
			Out.Add(It);
		}
		Y += Step;
		// Dernière ligne du groupe : de l'air avant le titre suivant
		if (I + 1 < Rows.Num() && !(Rows[I + 1].Group == Group)) { Y += 32.f; }
	}
}

void FBSMenuOptionsScreen::KeyPressed(const FString& KeyName)
{
	if (!WantsKey()) { return; }
	// Second clic d'un double-clic sur la case : il ouvrait la capture, il ne choisit rien
	if (CaptureTime < 0.25f && KeyName.Contains(TEXT("MouseButton"))) { return; }
	Keys->Press(KeyName);
	FollowKey();
}

void FBSMenuOptionsScreen::FollowKey()
{
	if (Keys->IsAsking())
	{
		Ask((Keys->IsForPad() ? BS_TR("Bouton déjà pris") : BS_TR("Touche déjà prise")), Keys->Message(), (Keys->IsLossy() ? BS_TR("Remplacer") : BS_TR("Échanger")), T(TEXT("confirm.cancel")), {TEXT("swap_key"), FString()});
	}
	else if (!Keys->IsWaiting()) { AfterKey(false); }
	else { Sound(EBSMenuSound::Refuse); }
}

/** La capture vient de finir, avec ou sans nouvelle touche. */
void FBSMenuOptionsScreen::AfterKey(bool bAnswered)
{
	const TArray<FKeyLine> Old = KeyLines;
	Rebuild();
	Fresh.Reset();
	for (int32 I = 0; I < KeyLines.Num() && I < Old.Num(); ++I)
	{
		for (int32 Slot01 = 0; Slot01 < 2; ++Slot01)
		{
			if (KeyLines[I].Row.Keys[Slot01] == Old[I].Row.Keys[Slot01]) { continue; }
			// Les touches changées s'allument un instant : un échange se voit des deux côtés
			Fresh.Add(BSMenuOptionsDetail::KeyId(KeyLines[I].Row.Id, Slot01 == 1));
		}
	}
	FreshAge = 0.f;
	Notice = FString();
	if (!bAnswered) { Sound(Fresh.Num() > 0 ? EBSMenuSound::Accept : EBSMenuSound::Back); }
}

float FBSMenuOptionsScreen::VeilWanted() const
{
	using namespace BSMenuOptionsDetail;
	return Tab == ScreenTab || Tab == VideoTab ? VeilThin : VeilFull;
}

void FBSMenuOptionsScreen::OnTick(float Dt)
{
	Veil = Env.bReduceMotion ? VeilWanted() : FMath::Lerp(Veil, VeilWanted(), FMath::Clamp(Dt * 8.f, 0.f, 1.f));
	if (!Keys) { return; }
	FreshAge += Dt;
	if (Keys->IsAsking() && !Confirm.bOpen)
	{
		// « Annuler », Échap ou B dans la fenêtre d'échange
		Keys->Answer(false);
		return;
	}
	if (!Keys->IsWaiting()) { return; }
	CaptureTime += Dt;
	Keys->Tick(Dt);
	if (!Keys->IsWaiting())
	{
		AfterKey(false);
		Notice = BS_TR("Aucun appui : rien n'a changé.");
	}
}

void FBSMenuOptionsScreen::SetTab(int32 Next)
{
	const int32 Wrapped = BSMenuOptionsDetail::Cycle(Next, 0, BSMenuOptionsDetail::TabCount);
	if (Wrapped == Tab)
	{
		return;
	}
	Tab = Wrapped;
	Rebuild();
	Page.SetFocus(FString(TEXT("tab:")) + FString::FromInt(Tab));
	Sound(EBSMenuSound::Mode);
}

void FBSMenuOptionsScreen::Changed(bool bSound)
{
	Settings = BSMenuOptions::Clamp(Settings);
	Env.bReduceMotion = Settings.bReduceMotion;
	Env.bPhotosensitive = Settings.bPhotosensitive;
	Rebuild();
	if (bSound)
	{
		Sound(EBSMenuSound::Focus);
	}
	// Un glissement de souris change la valeur plusieurs fois par image : une seule demande en attente suffit
	if (!HasEvent(TEXT("settings")))
	{
		Emit(TEXT("settings"));
	}
}

void FBSMenuOptionsScreen::Touched(const FString& Id)
{
	for (const TCHAR* Row : BSMenuOptionsDetail::ProfileRows)
	{
		if (Id == FString(Row)) { Settings.Profile = 3; }
	}
}

void FBSMenuOptionsScreen::PickProfile(int32 Profile)
{
	if (Machine.ForProfile) { Settings = Machine.ForProfile(Settings, Profile); }
}

void FBSMenuOptionsScreen::OnAccept(const FBSMenuItem& Item)
{
	if (Item.Id.StartsWith(TEXT("tab:")))
	{
		for (int32 I = 0; I < BSMenuOptionsDetail::TabCount; ++I)
		{
			if (Item.Id == FString(TEXT("tab:")) + FString::FromInt(I))
			{
				SetTab(I);
				return;
			}
		}
	}
	else if (Item.Id == FString(TEXT("close")))
	{
		OnBack();
	}
	else if (Item.Id == FString(TEXT("measure")))
	{
		Sound(EBSMenuSound::Accept);
		Emit(TEXT("measure"));
	}
	else if (Item.Id.StartsWith(TEXT("key:")) || Item.Id.StartsWith(TEXT("pad:")))
	{
		CaptureTime = 0.f;
		Keys->Begin(Item.Id.Mid(4, 64), Item.Id.StartsWith(TEXT("pad:")));
		Sound(EBSMenuSound::Open);
	}
	else if (Item.Id == FString(TEXT("keys_page")))
	{
		KeyPage = (KeyPage + 1) % FMath::Max(KeyPages, 1);
		Rebuild();
		Sound(EBSMenuSound::Mode);
	}
	else if (Item.Id == FString(TEXT("default_keys")))
	{
		Ask(BS_TR("Rétablir les touches ?"), BS_TR("Clavier, souris et manette reprennent toutes leurs touches d'origine."), T(TEXT("confirm.ok")), T(TEXT("confirm.cancel")), {TEXT("default_keys"), FString()});
	}
	else if (Item.Id == FString(TEXT("defaults")))
	{
		Ask(BS_TR("Rétablir cette page ?"), BS_TR("Elle reprend ses valeurs par défaut. Les autres onglets ne changent pas."), T(TEXT("confirm.ok")), T(TEXT("confirm.cancel")), {TEXT("defaults"), FString()});
	}
	else if (Item.Kind == EBSMenuItemKind::Option)
	{
		OnAdjust(Item, 1);
	}
}

void FBSMenuOptionsScreen::OnBack()
{
	Sound(EBSMenuSound::Back);
	Emit(TEXT("close"));
}

bool FBSMenuOptionsScreen::OnInput(EBSMenuInput In)
{
	const FBSMenuItem* const Cell = Page.Focused();
	if (In == EBSMenuInput::Details && Keys != nullptr && Cell != nullptr && Cell->Kind == EBSMenuItemKind::Custom)
	{
		if (Keys->Restore(Cell->Id.Mid(4, 64), Cell->Id.StartsWith(TEXT("pad:")))) { FollowKey(); }
		else { Sound(EBSMenuSound::Refuse); }
		return true;
	}
	if (In == EBSMenuInput::Erase && Keys != nullptr && Cell != nullptr && Cell->Kind == EBSMenuItemKind::Custom)
	{
		const bool bPadCell = Cell->Id.StartsWith(TEXT("pad:"));
		if (const FString Loss = Keys->ClearLoss(Cell->Id.Mid(4, 64), bPadCell); !Loss.IsEmpty())
		{
			// Sans elle, la partie ne se joue plus à cet appareil : jamais sur un seul appui
			Ask((bPadCell ? BS_TR("Vider ce bouton ?") : BS_TR("Vider cette touche ?")), Loss, BS_TR("Vider"), T(TEXT("confirm.cancel")), {FString(TEXT("clear_key")), Cell->Id});
			return true;
		}
		const bool bDone = Keys->Clear(Cell->Id.Mid(4, 64), bPadCell);
		Sound(bDone ? EBSMenuSound::Accept : EBSMenuSound::Refuse);
		if (bDone) { Rebuild(); }
		return true;
	}
	if (HasColumns() && (In == EBSMenuInput::Up || In == EBSMenuInput::Down) && Cell != nullptr && !Cell->Id.StartsWith(TEXT("tab:")))
	{
		// Gauche et droite règlent la ligne : haut et bas passent d'une colonne à l'autre, dans l'ordre de lecture
		const int32 Way = In == EBSMenuInput::Down ? 1 : -1;
		for (int32 I = Page.Focus + Way; I >= 0 && I < Page.Items.Num(); I += Way)
		{
			const FBSMenuItem& Next = Page.Items[I];
			if (!Next.bEnabled) { continue; }
			if (Next.Id.StartsWith(TEXT("tab:"))) { break; }
			Page.SetFocus(Next.Id);
			Sound(EBSMenuSound::Focus);
			return true;
		}
		if (Way > 0) { return true; }
	}
	if (In == EBSMenuInput::PrevTab || In == EBSMenuInput::NextTab)
	{
		SetTab(Tab + (In == EBSMenuInput::NextTab ? 1 : -1));
		return true;
	}
	return false;
}

void FBSMenuOptionsScreen::OnAdjust(const FBSMenuItem& Item, int32 Step)
{
	using namespace BSMenuOptionsDetail;
	float Lo = 0.f;
	float Hi = 1.f;
	float Unit = 0.05f;
	if (float* V = SliderOf(Item.Id, Lo, Hi, Unit))
	{
		*V = FMath::Clamp(static_cast<float>(FMath::RoundToInt(*V / Unit) + Step) * Unit, Lo, Hi);
		Touched(Item.Id);
		Changed(true);
		return;
	}
	auto Is = [&Item](const TCHAR* Name) { return Item.Id == FString(Name); };
	if (Is(TEXT("window"))) { Settings.WindowMode = Cycle(Settings.WindowMode, Step, 3); }
	else if (Is(TEXT("vsync"))) { Settings.bVSync = !Settings.bVSync; }
	else if (Is(TEXT("fps"))) { Settings.FpsLimit = FpsSteps[Cycle(FpsIndex(Settings.FpsLimit), Step, FpsCount)]; }
	else if (Is(TEXT("quality"))) { Settings.Quality = Cycle(Settings.Quality, Step, 4); }
	else if (Is(TEXT("colorblind"))) { Settings.Colorblind = Cycle(Settings.Colorblind, Step, 4); }
	else if (Is(TEXT("contrast"))) { Settings.bHighContrast = !Settings.bHighContrast; }
	else if (Is(TEXT("key_art"))) { Settings.KeyArt = Cycle(Settings.KeyArt, Step, 4); }
	else if (Is(TEXT("night"))) { Settings.bNight = !Settings.bNight; }
	else if (Is(TEXT("mono"))) { Settings.bMono = !Settings.bMono; }
	else if (Is(TEXT("language"))) { Settings.Language = Cycle(Settings.Language, Step, 3); }
	else if (Is(TEXT("captions"))) { Settings.bCaptions = !Settings.bCaptions; }
	else if (Is(TEXT("hold"))) { Settings.bHoldToggle = !Settings.bHoldToggle; }
	else if (Is(TEXT("cinematic"))) { Settings.Cinematic = Cycle(Settings.Cinematic, Step, 3); }
	else if (Is(TEXT("motion"))) { Settings.bReduceMotion = !Settings.bReduceMotion; }
	else if (Is(TEXT("flash"))) { Settings.bPhotosensitive = !Settings.bPhotosensitive; }
	else if (Is(TEXT("reserve"))) { Settings.bOfferReserve = !Settings.bOfferReserve; }
	else if (Is(TEXT("invert"))) { Settings.bInvertY = !Settings.bInvertY; }
	else if (Is(TEXT("invert_x"))) { Settings.bInvertX = !Settings.bInvertX; }
	else if (Is(TEXT("textures"))) { Settings.Textures = CycleDetail(Settings.Textures, Step); }
	else if (Is(TEXT("distance"))) { Settings.ViewDistance = CycleDetail(Settings.ViewDistance, Step); }
	else if (Is(TEXT("reflections"))) { Settings.Reflections = CycleDetail(Settings.Reflections, Step); }
	else if (Is(TEXT("gi"))) { Settings.GlobalLight = CycleDetail(Settings.GlobalLight, Step); }
	else if (Is(TEXT("blur"))) { Settings.bMotionBlur = !Settings.bMotionBlur; }
	else if (Is(TEXT("show_fps"))) { Settings.bShowFps = !Settings.bShowFps; }
	else if (Is(TEXT("background"))) { Settings.bBackgroundSound = !Settings.bBackgroundSound; }
	else if (Is(TEXT("shadows"))) { Settings.Shadows = CycleDetail(Settings.Shadows, Step); }
	else if (Is(TEXT("fx"))) { Settings.EffectsQuality = CycleDetail(Settings.EffectsQuality, Step); }
	else if (Is(TEXT("lines")))
	{
		const int32 Next = Cycle(LinesIndex(Settings), Step, 3);
		Settings.bNativeResolution = Next == 2;
		if (Next < 2) { Settings.RenderLines = Next == 1 ? 1440 : 1080; }
	}
	else if (Is(TEXT("window_size")))
	{
		int32 At = 0;
		for (int32 I = 0; I < Machine.WindowLines.Num(); ++I) { if (Machine.WindowLines[I] == Settings.WindowLines) { At = I; } }
		Settings.WindowLines = Machine.WindowLines.Num() > 0 ? Machine.WindowLines[Cycle(At, Step, Machine.WindowLines.Num())] : 0;
	}
	else if (Is(TEXT("adaptive"))) { Settings.bAdaptive = !Settings.bAdaptive; }
	else if (Is(TEXT("rays"))) { Settings.bHardwareRays = !Settings.bHardwareRays; }
	// « Personnalisée » se constate, elle ne se choisit pas
	else if (Is(TEXT("profile"))) { PickProfile(Settings.Profile >= 3 ? (Step > 0 ? 0 : 2) : Cycle(Settings.Profile, Step, 3)); }
	else if (Is(TEXT("taa"))) { Settings.bTemporalAA = !Settings.bTemporalAA; }
	else if (Is(TEXT("ssao"))) { Settings.bAmbientOcclusion = !Settings.bAmbientOcclusion; }
	else if (Is(TEXT("glow"))) { Settings.bGlow = !Settings.bGlow; }
	else if (Is(TEXT("aim_cursor"))) { Settings.bAimCursor = !Settings.bAimCursor; }
	else if (Is(TEXT("hitstop"))) { Settings.bHitstop = !Settings.bHitstop; }
	else if (Is(TEXT("lock"))) { Settings.LockMode = Cycle(Settings.LockMode, Step, 3); }
	else if (Is(TEXT("lock_next"))) { Settings.bLockNext = !Settings.bLockNext; }
	else if (Is(TEXT("boss_framing"))) { Settings.bBossFraming = !Settings.bBossFraming; }
	else if (Is(TEXT("assist"))) { Settings.bAimAssist = !Settings.bAimAssist; }
	else { return; }
	Touched(Item.Id);
	Changed(true);
}

void FBSMenuOptionsScreen::OnSlide(const FBSMenuItem& Item, float Ratio)
{
	float Lo = 0.f;
	float Hi = 1.f;
	float Unit = 0.05f;
	if (float* V = SliderOf(Item.Id, Lo, Hi, Unit))
	{
		const float Next = FMath::Clamp(Lo + (Hi - Lo) * Ratio, Lo, Hi);
		const float Grain = Unit >= 1.f ? Unit : 0.01f;   // des degrés entiers, sinon le pour cent
		const float Snapped = static_cast<float>(FMath::RoundToInt(Next / Grain)) * Grain;
		if (FMath::Abs(Snapped - *V) > 0.001f)
		{
			*V = Snapped;
			Touched(Item.Id);
			Changed(false);
		}
	}
}

void FBSMenuOptionsScreen::RestoreTab()
{
	using namespace BSMenuOptionsDetail;
	const FBSMenuSettings Start;
	const auto Back = [this, &Start](auto... Fields) { ((Settings.*Fields = Start.*Fields), ...); };
	using S = FBSMenuSettings;
	if (Tab == PlayTab)
	{
		Back(&S::MouseSensitivity, &S::VerticalLook, &S::bInvertY, &S::bInvertX, &S::PadSensitivity, &S::StickDeadZone, &S::Vibration, &S::bAimAssist, &S::LockMode, &S::bLockNext,
			&S::bAimCursor, &S::bOfferReserve, &S::ScreenShake, &S::bHitstop);
	}
	else if (Tab == ScreenTab)
	{
		Back(&S::Brightness, &S::WindowMode, &S::WindowLines, &S::Fov, &S::FpsLimit, &S::bVSync, &S::bShowFps, &S::bNativeResolution, &S::RenderLines, &S::RenderScale, &S::bAdaptive, &S::Sharpness);
		if (Settings.Profile < 3) { PickProfile(Settings.Profile); } // la résolution fait partie du profil d'image
	}
	else if (Tab == VideoTab)
	{
		Back(&S::Quality, &S::Textures, &S::Shadows, &S::EffectsQuality, &S::ViewDistance, &S::GlobalLight, &S::Reflections, &S::bHardwareRays, &S::bAmbientOcclusion, &S::bGlow, &S::bTemporalAA, &S::bMotionBlur);
		PickProfile(0); // l'image de départ est celle de ce PC, pas le maximum
	}
	else if (Tab == ComfortTab)
	{
		// La langue reste : la perdre ici rendrait la page illisible à qui vient de la choisir
		Back(&S::TextScale, &S::bHighContrast, &S::KeyArt, &S::HudScale, &S::HudOpacity, &S::NumberSize, &S::Colorblind, &S::bHoldToggle, &S::GameSpeed, &S::bCaptions, &S::Cinematic, &S::bBossFraming,
			&S::bReduceMotion, &S::bPhotosensitive);
	}
	else
	{
		Back(&S::Master, &S::Music, &S::Effects, &S::Ambience, &S::Voices, &S::Interface, &S::bNight, &S::bMono, &S::bBackgroundSound);
	}
}

void FBSMenuOptionsScreen::OnConfirmed(const FBSMenuEvent& E)
{
	if (E.Id == FString(TEXT("defaults")))
	{
		RestoreTab();
		Changed(false);
		return;
	}
	if (E.Id == FString(TEXT("clear_key")))
	{
		Keys->Clear(E.Arg.Mid(4, 64), E.Arg.StartsWith(TEXT("pad:")));
		Rebuild();
		return;
	}
	if (E.Id == FString(TEXT("swap_key")) || E.Id == FString(TEXT("default_keys")))
	{
		if (E.Id == FString(TEXT("swap_key"))) { Keys->Answer(true); }
		else { Keys->ResetAll(); }
		AfterKey(true);
		return;
	}
	Events.Add(E);
}

EBSMatter FBSMenuOptionsScreen::Stuff() const { return EBSMatter::Brass; }

void FBSMenuOptionsScreen::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSMenuOptionsDetail;
	const float W = C.Width();
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.18f);
	if (bOverGame)
	{
		C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround.WithA(Veil * K));
	}
	else
	{
		C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround);
		C.ImageCover(TEXT("../../unreal/BestSlayer/Data/fonds/accueil.jpg"), {0.f, 0.f, W, IBSMenuCanvas::Height}, {0.62f, 0.5f}, FBSMenuColor{0.5f, 0.5f, 0.5f, 1.f});
		C.Box({0.f, 0.f, W, IBSMenuCanvas::Height}, InkGround.WithA(0.4f));
	}
	const FBSMenuLayer Layer(C, K, 0.f, 14.f * (1.f - K));
	const FBSMenuRect F = Frame();
	BSMenuDraw::Panel(C, F, Steel.WithA(0.8f), 0.94f, EBSMatter::Brass);
	C.Text(F.X + 48.f, F.Y + 84.f, BS_TR("Options"), BSMenuDraw::Title(60.f));
	const float TabX = BSMenuDraw::KeyHintRight(C, F.Right() - 48.f, F.Y + 80.f, FString(Env.bPad ? TEXT("RB") : *Env.NextTabKey), BS_TR("Onglets"));
	BSMenuDraw::KeyHintRight(C, TabX - 4.f, F.Y + 80.f, FString(Env.bPad ? TEXT("LB") : *Env.PrevTabKey), FString());
	if (Tab == CommandsTab && Keys != nullptr) { PaintKeys(C); }
	else if (Tab == CommandsTab)
	{
		const float X = F.X + 48.f;
		const float RowW = F.W - 96.f;
		C.Text(X + RowW * 0.42f, F.Y + 236.f, BS_TR("Clavier et souris"), BSMenuDraw::Label(18.f, Steel));
		C.Text(X + RowW * 0.74f, F.Y + 236.f, BS_TR("Manette"), BSMenuDraw::Label(18.f, Steel));
		float Y = F.Y + 254.f;
		for (const FBSMenuCommand& Cmd : StartCommands)
		{
			C.Box({X, Y + 51.f, RowW, 1.f}, Steel.WithA(0.12f));
			C.Text(X + 24.f, Y + 34.f, BSLangue::Tr(Cmd.Action), BSMenuDraw::Body(21.f));
			BSKeyGlyph::Draw(C, X + RowW * 0.42f, Y + 26.f, Cmd.Keys, BSMenuDraw::KeyHeight(C), 1.f, BSKeyGlyph::EPad::No);
			BSKeyGlyph::Draw(C, X + RowW * 0.74f, Y + 26.f, Cmd.Pad, BSMenuDraw::KeyHeight(C), 1.f, BSKeyGlyph::EPad::Yes);
			Y += 52.f;
		}
	}
	for (const FKeyGroup& G : Heads) { BSMenuDraw::Section(C, G.X, G.Y, VideoColumn, G.Title); }
	if (Tab == VideoTab && Machine.ForProfile)
	{
		if (const FBSMenuItem* At = Page.Find(TEXT("measure")))
		{
			const float Left = F.X + 48.f + 24.f;
			(void)C.Paragraph(Left, At->Rect.Y + 20.f, At->Rect.X - Left - 20.f, Machine.Bench.IsEmpty() ? BS_TR("Pas encore mesuré.") : Machine.Bench, BSMenuDraw::Body(18.f, Dim), 24.f, 2);
		}
	}
	if (Tab == ScreenTab) { PaintGauge(C); }
	DrawItems(C);
	if (const FBSMenuItem* Now = Page.Focused())
	{
		FString Help = BSMenuOptions::HelpOf(Now->Id);
		if (Now->Kind == EBSMenuItemKind::Custom)
		{
			bool bLost = false;
			FString Also;
			for (const FKeyLine& L : KeyLines)
			{
				for (int32 Slot01 = 0; Slot01 < 2; ++Slot01)
				{
					if (!(KeyId(L.Row.Id, Slot01 == 1) == Now->Id)) { continue; }
					bLost = L.Row.bLost[Slot01];
					Also = L.Row.Also[Slot01];
				}
			}
			const FString How = Env.bPad ? BS_SAY("%s : changer. %s : origine. %s : vider.", BSKeyGlyph::Spoken(TEXT("A")), BSKeyGlyph::Spoken(TEXT("Y")), BSKeyGlyph::Spoken(TEXT("X")))
				: BS_TR("Entrée ou clic : changer. Tab : origine. Retour arrière : vider.");
			if (bLost) { Help = BS_TR("Cette action ne répond plus ici.") + FString(TEXT(" ")) + How; }
			else if (!Also.IsEmpty()) { Help = BS_SAY("Répond aussi à %s.", Also) + FString(TEXT(" ")) + How; }
			else { Help = How + FString(TEXT(" ")) + BS_SAY("Échap, F11 et %s restent fixes.", BSKeyGlyph::Spoken(Keys->PadCancelLabel(), BSKeyGlyph::EPad::Yes)); }
			if (!Notice.IsEmpty() && FreshAge < 3.f) { Help = Notice; }
		}
		const float Inset = Tab == CommandsTab ? 48.f : 72.f; // au bord des libellés de la page
		C.TextFit(F.X + Inset, F.Bottom() - 108.f, F.W - 2.f * Inset, Help, BSMenuDraw::Body(20.f, Soft), 18.f);
	}
	if (WantsKey()) { PaintCapture(C); }
}

/**
 * Quatre ennemis dans le noir de l'arène. La luminosité ne touche que la 3D, pas les menus : les témoins refont ici le même calcul
 * (puissance 1 / luminosité, celle du gamma de la vue dans UBSSettingsSubsystem::ApplyRendering).
 */
void FBSMenuOptionsScreen::PaintGauge(IBSMenuCanvas& C) const
{
	using namespace BSMenuOptionsDetail;
	const FBSMenuRect& R = Gauge;
	const FBSMenuColor Black{0.f, 0.f, 0.f, 1.f};
	C.Box(R, Black);
	C.Frame(R, 1.f, Steel.WithA(0.28f));
	const float Foot = R.Bottom() - 14.f;
	const float Unit = (R.H - 30.f) / static_cast<float>(BSMenuSilhouettes::Rows);
	const auto Foe = [&](int32 I, const auto& Bars)
	{
		const float Tone = FMath::Pow(GaugeTone[I], 1.f / FMath::Max(Settings.Brightness, 0.1f));
		const FBSMenuColor Lit{Tone, Tone, Tone, 1.f};
		const float Mid = R.X + R.W * (0.125f + 0.25f * static_cast<float>(I));
		for (const BSMenuSilhouettes::FBar& B : Bars)
		{
			C.Box({Mid + static_cast<float>(B.X0) * Unit, Foot - static_cast<float>(B.Y1) * Unit, static_cast<float>(B.X1 - B.X0) * Unit, static_cast<float>(B.Y1 - B.Y0) * Unit}, Lit);
		}
	};
	Foe(0, BSMenuSilhouettes::Petard);
	Foe(1, BSMenuSilhouettes::Faucheur);
	Foe(2, BSMenuSilhouettes::Tireur);
	Foe(3, BSMenuSilhouettes::Tank);
	(void)C.Paragraph(R.X + 24.f, R.Bottom() + 26.f, R.W - 48.f, BS_TR("La deuxième forme se devine à peine. La première reste invisible."), BSMenuDraw::Body(18.f, Soft), 24.f, 2);
}

void FBSMenuOptionsScreen::PaintKeys(IBSMenuCanvas& C) const
{
	using namespace BSMenuOptionsDetail;
	for (const FKeyGroup& G : KeyGroups)
	{
		BSMenuDraw::Section(C, G.X, G.Y, KeyColumn - 2.f * KeyCap - 24.f, G.Title);
	}
	// En-têtes une fois par colonne, au-dessus des touches
	const float HeadY = Frame().Y + 236.f;
	float Done = -1.f;
	for (const FKeyLine& L : KeyLines)
	{
		if (L.Rect.X > Done + 1.f)
		{
			Done = L.Rect.X;
			const FBSMenuTextStyle Head = BSMenuDraw::Body(18.f, Dim).Aligned(EBSMenuAlign::Center);
			C.Text(L.Rect.Right() - KeyCap * 1.5f - 10.f, HeadY, BS_TR("Clavier, souris"), Head);
			C.Text(L.Rect.Right() - KeyCap * 0.5f, HeadY, BS_TR("Manette"), Head);
		}
	}
	for (const FKeyLine& L : KeyLines)
	{
		const float Base = L.Rect.Y + L.Rect.H * 0.5f + 8.f;
		bool bRow = false;
		for (int32 Slot01 = 0; Slot01 < 2; ++Slot01)
		{
			const FBSMenuItem* It = Page.Find(KeyId(L.Row.Id, Slot01 == 1));
			if (It == nullptr) { continue; }
			const bool bOn = Page.FocusId() == It->Id && !Confirm.bOpen;
			bRow = bRow || bOn;
			const FBSMenuRect& R = It->Rect;
			const bool bLost = L.Row.bLost[Slot01];
			C.Box(R, InkGround.WithA(0.7f));
			const float Flash = Fresh.Contains(It->Id) ? 1.f - BSMenuDraw::Ease(FreshAge, 0.25f, 0.65f) : 0.f;
			C.Box(R, Steel.WithA(0.08f + 0.2f * It->Glow + (Env.bPhotosensitive ? 0.2f : 0.45f) * Flash));
			C.Frame(R, 1.f, bOn ? Ink : (bLost ? Red : Steel.WithA(0.28f)));
			const FString& Shown = L.Row.Keys[Slot01];
			if (Shown.IsEmpty() || Shown == FString(TEXT("—")))
			{
				C.Text(R.X + R.W * 0.5f, Base, Shown, BSMenuDraw::Strong(20.f, bLost ? FBSMenuColor{1.f, 0.60f, 0.52f, 1.f} : Dim).Aligned(EBSMenuAlign::Center));
				continue;
			}
			// Un clic ou un stick prend la place de son dessin ; un nom trop long rapetisse avec sa touche
			const BSKeyGlyph::EPad Device = Slot01 == 1 ? BSKeyGlyph::EPad::Yes : BSKeyGlyph::EPad::No;
			const float Tall = HasBigKeys() ? 33.f * BSComfort::Get().TextScale : 33.f;
			const float H = Tall * FMath::Min((R.W - 12.f) / FMath::Max(BSKeyGlyph::Width(C, Shown, Tall, Device), 1.f), 1.f);
			BSKeyGlyph::Draw(C, R.X + (R.W - BSKeyGlyph::Width(C, Shown, H, Device)) * 0.5f, R.Y + R.H * 0.5f, Shown, H, 1.f, Device);
		}
		const FBSMenuTextStyle Name = BSMenuDraw::Body(20.f, bRow ? Ink : Soft);
		const float Room = KeyColumn - 2.f * KeyCap - 24.f;
		const float Wide = BSComfort::Grown(20.f) / 20.f;
		// En grand, un nom long passe sur deux lignes au lieu de rapetisser
		const TArray<FString> Said = HasBigKeys() ? C.Wrap(L.Row.Label, Name, Room) : TArray<FString>{L.Row.Label};
		for (int32 I = 0; I < Said.Num(); ++I) { C.TextFit(L.Rect.X, Base + 20.f * Wide * 1.12f * (static_cast<float>(I) - 0.5f * static_cast<float>(Said.Num() - 1)), Room, Said[I], Name, 18.f); }
	}
}

/** Fenêtre « appuie sur une touche » : l'action, ce qu'on attend, et le temps qui reste. */
void FBSMenuOptionsScreen::PaintCapture(IBSMenuCanvas& C) const
{
	using namespace BSMenuOptionsDetail;
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(CaptureTime, 0.f, 0.16f);
	C.Box({0.f, 0.f, C.Width(), IBSMenuCanvas::Height}, FBSMenuColor{0.f, 0.f, 0.f, 0.62f * K});
	const FBSMenuLayer Layer(C, K, 0.f, 12.f * (1.f - K));
	const FBSMenuRect B = BSMenuDraw::ConfirmBox(Width);
	BSMenuDraw::Panel(C, B, Steel, 0.98f, EBSMatter::Brass);
	C.Text(B.X + 48.f, B.Y + 52.f, (Keys->IsForPad() ? BS_TR("MANETTE") : BS_TR("CLAVIER ET SOURIS")), BSMenuDraw::Label(18.f, Steel));
	C.TextFit(B.X + 48.f, B.Y + 108.f, B.W - 96.f, Keys->ActionLabel(), BSMenuDraw::Title(44.f), 30.f);
	(void)C.Paragraph(B.X + 48.f, B.Y + 166.f, B.W - 96.f, Keys->Message(), BSMenuDraw::Body(22.f), 31.f, 3);
	const float KeyY = B.Bottom() - 74.f;
	C.Text(B.X + 48.f, KeyY, BS_SAY("Actuelle : %s", BSKeyGlyph::Spoken(Keys->CurrentLabel())), BSMenuDraw::Body(20.f, Dim));
	BSMenuDraw::KeyHintRight(C, B.Right() - 48.f, KeyY, Env.bPad ? (Keys->IsForPad() ? Keys->PadCancelLabel() : FString(TEXT("B"))) : FString(TEXT("Échap")), T(TEXT("confirm.cancel")));
	const FBSMenuRect Left{B.X + 48.f, B.Bottom() - 44.f, B.W - 96.f, 4.f};
	C.Box(Left, Steel.WithA(0.18f));
	C.Box({Left.X, Left.Y, Left.W * FMath::Clamp(Keys->TimeShare(), 0.f, 1.f), Left.H}, SteelLight);
}
