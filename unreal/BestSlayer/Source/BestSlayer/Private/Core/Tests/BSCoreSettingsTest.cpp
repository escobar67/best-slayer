#include "../../Tests/BSTestMacros.h"
#include "BSCoreGodotGolden.h"
#include "Core/BSLastDevice.h"
#include "Core/BSSaveNotice.h"
#include "Core/BSSettingsStore.h"

#include <limits>
#include <algorithm>

// Réglages et touches : mêmes cas que tests/unit/settings, puis ce que Unreal demande en plus (dispositions, sticks).

namespace BSCoreSettingsTestHelp
{
	constexpr EBSBindSlot KbSlot = EBSBindSlot::Keyboard;
	constexpr EBSBindSlot PadSlot = EBSBindSlot::Gamepad;

	bool HasLine(const std::vector<FBSMappedKey>& Lines, const char* Action, const char* Key, EBSMapKind Kind)
	{
		for (const FBSMappedKey& L : Lines)
		{
			if (L.Action == Action && L.Key == Key && L.Kind == Kind)
			{
				return true;
			}
		}
		return false;
	}

	/** Deux actions qui ne peuvent pas partager une touche n'ont jamais la même. */
	bool NoConflict(const FBSBindings& B)
	{
		for (const FBSInputActionDef& A : BSSettingsModel::Actions())
		{
			if (!BSSettingsModel::FindConflict(B, A.Id, B.Get(A.Id, KbSlot)).empty() || !BSSettingsModel::FindConflict(B, A.Id, B.Get(A.Id, PadSlot)).empty())
			{
				return false;
			}
		}
		return true;
	}
}

using namespace BSCoreSettingsTestHelp;

BS_TEST(FBSCoreSettingsRead, "BestSlayer.Core.Reglages.LectureTolerante")
{
	const FBSGameSettings Start = BSSettingsModel::Read(FBSSaveValue());
	BS_EQ("plein écran fenêtré", Start.WindowMode, 1);
	BS_NEAR("champ de vision", Start.Fov, 70.0, 0.0);
	FBSSaveValue Root;
	BSSaveJson::Parse(R"({"video":{"window_mode":9,"fov":200,"vsync":"oui","quality":2.4},"audio":{"master":"fort","music":-4,"sfx":0.5},
		"gameplay":{"colorblind_mode":"tritanopia","cinematic_camera":"cinema","language":2,"ui_scale":1.4}})", Root);
	const FBSGameSettings S = BSSettingsModel::Read(Root);
	BS_EQ("mode borné", S.WindowMode, 2);
	BS_NEAR("fov borné", S.Fov, 110.0, 0.0);
	BS_TRUE("texte à la place d'un oui/non", S.bVSync);
	BS_EQ("entier", S.Quality, 2);
	BS_NEAR("volume en texte", S.Master, 1.0, 0.0);
	BS_NEAR("volume négatif", S.Music, 0.0, 0.0);
	BS_NEAR("volume juste gardé", S.Sfx, 0.5, 0.0);
	BS_EQ("daltonisme", S.Colorblind, 3);
	BS_EQ("choix inconnu", S.Cinematic, 0);
	BS_EQ("choix d'un autre type", S.Language, 0);
	BS_NEAR("taille des écrans", S.UiScale, 1.4, 0.0);
	FBSGameSettings Broken;
	Broken.Fov = std::numeric_limits<double>::quiet_NaN();
	FBSSaveValue Out = FBSSaveValue::Object();
	BSSettingsModel::Write(Broken, Out);
	BS_NEAR("jamais de NaN écrit", Out["video"]["fov"].AsDouble(-1.0), 60.0, 0.0);
	BS_PASS;
}

BS_TEST(FBSCoreSettingsMaterialQuality, "BestSlayer.Core.Reglages.QualiteDesMatieres")
{
	// Unreal numérote 0 bas, 1 haut, 2 moyen, 3 épique : la qualité Moyenne du jeu doit donner le calcul moyen, pas le haut
	constexpr int32 Expected[4] = {0, 2, 1, 3};
	for (int32 Quality = 0; Quality < 4; ++Quality)
	{
		BS_EQ("niveau des matières", BSSettingsModel::MaterialQualityLevel(Quality), Expected[Quality]);
	}
	BS_EQ("sous la borne", BSSettingsModel::MaterialQualityLevel(-1), 0);
	BS_PASS;
}

BS_TEST(FBSCoreSettingsRender, "BestSlayer.Core.Reglages.ImageEtLangue")
{
	for (const BSCoreGodotGolden::FScale& G : BSCoreGodotGolden::Scales)
	{
		BS_NEAR("échelle de Godot", BSSettingsModel::EffectiveRenderScale(G.Height, G.Wanted, false), G.Applied, 1e-12);
	}
	BS_NEAR("taille native", BSSettingsModel::EffectiveRenderScale(2160, 0.5, true), 1.0, 0.0);
	BS_TRUE("langue du système", BSSettingsModel::LanguageOf(0, "fr-CA") == "fr" && BSSettingsModel::LanguageOf(0, "de-DE") == "en" && BSSettingsModel::LanguageOf(0, "fry") == "en");
	BS_TRUE("langue choisie", BSSettingsModel::LanguageOf(1, "en") == "fr" && BSSettingsModel::LanguageOf(2, "fr") == "en");
	BS_PASS;
}

BS_TEST(FBSCoreBindDefaults, "BestSlayer.Core.Touches.Depart")
{
	const FBSBindings B = BSSettingsModel::DefaultBindings();
	BS_EQ("actions", static_cast<int32>(B.Keys.size()), static_cast<int32>(BSSettingsModel::Actions().size()));
	BS_TRUE("aucun conflit", NoConflict(B));
	BS_TRUE("rien ne manque au clavier", BSSettingsModel::MissingKeyboard(B).empty());
	for (const FBSInputActionDef& A : BSSettingsModel::Actions())
	{
		for (const EBSBindSlot Slot : {KbSlot, PadSlot})
		{
			const std::string Key = B.Get(A.Id, Slot);
			BS_TRUE("touches valables", Key.empty() || (BSSettingsModel::IsBindable(Key) && BSSettingsModel::SlotOf(Key) == Slot));
		}
		for (const std::string& Key : A.Extras)
		{
			BS_TRUE("touches valables", BSSettingsModel::IsBindable(Key));
		}
		BS_EQ("touches fixes libres", static_cast<int32>(BSSettingsModel::EffectiveExtras(B, A.Id).size()), static_cast<int32>(A.Extras.size()));
	}
	BS_FALSE("Échap réservée", BSSettingsModel::IsBindable("Escape"));
	BS_FALSE("F11 réservée", BSSettingsModel::IsBindable("F11"));
	BS_TRUE("F1 et F12", BSSettingsModel::IsBindable("F1") && BSSettingsModel::IsBindable("F12") && !BSSettingsModel::IsBindable("F13"));
	BS_FALSE("souris en mouvement", BSSettingsModel::IsBindable("Mouse2D"));
	BS_PASS;
}

BS_TEST(FBSCoreBindSwap, "BestSlayer.Core.Touches.Echange")
{
	FBSBindings B = BSSettingsModel::DefaultBindings();
	BS_TRUE("libre", BSSettingsModel::Assign(B, "jump", "X").empty());
	const std::vector<std::string> Swapped = BSSettingsModel::Assign(B, "skill", "LeftMouseButton");
	BS_TRUE("une action échangée", Swapped.size() == 1 && Swapped[0] == "attack");
	BS_TRUE("échange", B.Get("skill", KbSlot) == "LeftMouseButton" && B.Get("attack", KbSlot) == "RightMouseButton");
	BS_TRUE("manette intacte", B.Get("attack", PadSlot) == "Gamepad_RightTrigger");
	BS_TRUE("Maj droite = Maj", BSSettingsModel::Assign(B, "dash", "RightShift").empty() && B.Get("dash", KbSlot) == "LeftShift");
	const FBSBindings Before = B;
	BSSettingsModel::Assign(B, "jump", "Escape");
	BSSettingsModel::Assign(B, "voler", "K");
	BS_TRUE("refusées", B == Before);

	// Stick droit partagé par la caméra et les offres : l'ultime le prend, les deux actions le perdent
	B = BSSettingsModel::DefaultBindings();
	BS_TRUE("partage permis", BSSettingsModel::CanShare("offer_prev", "look_left") && !BSSettingsModel::CanShare("offer_prev", "attack"));
	BS_EQ("deux échanges", static_cast<int32>(BSSettingsModel::Assign(B, "ultimate", "Gamepad_RightStick_Left").size()), 2);
	BS_TRUE("toujours aucun conflit", NoConflict(B));
	BS_TRUE("les deux gardent l'ancienne touche", B.Get("look_left", PadSlot) == "Gamepad_FaceButton_Top" && B.Get("offer_prev", PadSlot) == "Gamepad_FaceButton_Top");

	// Le joueur prend Souris 4 : la touche fixe s'efface
	B = BSSettingsModel::DefaultBindings();
	BSSettingsModel::Assign(B, "dash", "ThumbMouseButton");
	BS_TRUE("touche fixe retirée", BSSettingsModel::EffectiveExtras(B, "open_offer").empty());

	// Toute suite de changements garde la règle
	B = BSSettingsModel::DefaultBindings();
	const std::vector<FBSInputActionDef>& All = BSSettingsModel::Actions();
	const std::vector<std::string> Keys = {"Gamepad_RightStick_Left", "Gamepad_LeftStick_Up", "Gamepad_FaceButton_Top", "Gamepad_DPad_Up", "Q", "E", "MouseScrollUp", "Tab", "Gamepad_RightTrigger"};
	uint32 Seed = 7;
	for (int32 I = 0; I < 4000; ++I)
	{
		Seed = Seed * 1664525u + 1013904223u;
		BSSettingsModel::Assign(B, All[(Seed >> 8) % All.size()].Id, Keys[(Seed >> 20) % Keys.size()]);
		if (!NoConflict(B))
		{
			BS_TRUE("conflit après une suite de changements", false);
			break;
		}
	}
	BS_PASS;
}

BS_TEST(FBSCoreBindFile, "BestSlayer.Core.Touches.Fichier")
{
	FBSBindings B = BSSettingsModel::DefaultBindings();
	BSSettingsModel::Assign(B, "attack", "K");
	B.Keys["pvp_sends"].Keyboard.clear();
	BS_TRUE("aller-retour, touche vide comprise", BSSettingsModel::ReadBindings(BSSettingsModel::WriteBindings(B)) == B);
	BS_TRUE("touche manquante signalée", BSSettingsModel::MissingKeyboard(B) == std::vector<std::string>{"pvp_sends"});

	FBSSaveValue Saved;
	BSSaveJson::Parse(R"({"jump":{"kb":"Zzz","pad":"SpaceBar"},"dash":{"kb":12},"skill":{"kb":"Escape"},"attack":{"kb":"J"},"voler":{"kb":"P"}})", Saved);
	const FBSBindings Read = BSSettingsModel::ReadBindings(Saved);
	BS_TRUE("touches fausses : départ", Read.Get("jump", KbSlot) == "SpaceBar" && Read.Get("jump", PadSlot) == "Gamepad_FaceButton_Bottom" && Read.Get("dash", KbSlot) == "LeftShift" && Read.Get("skill", KbSlot) == "RightMouseButton");
	BS_TRUE("touche juste gardée", Read.Get("attack", KbSlot) == "J");
	BSSaveJson::Parse(R"({"jump":{"kb":"J","pad":"Gamepad_DPad_Up"},"attack":{"kb":"J"},"offer_reroll":{"pad":"Gamepad_FaceButton_Bottom"}})", Saved);
	const FBSBindings Doubles = BSSettingsModel::ReadBindings(Saved);
	BS_TRUE("doublon : clavier au départ", Doubles.Get("attack", KbSlot) == "LeftMouseButton" && Doubles.Get("jump", KbSlot) == "SpaceBar");
	BS_TRUE("manette gardée", Doubles.Get("jump", PadSlot) == "Gamepad_DPad_Up");
	// Réglage d'avant : interagir sur la molette. Il reprend F, ou la touche laissée par l'action qui a pris F
	BSSaveJson::Parse(R"({"interact":{"kb":"MouseScrollUp"},"attack":{"kb":"J"}})", Saved);
	const FBSBindings Wheel = BSSettingsModel::ReadBindings(Saved);
	BS_TRUE("interagir se tient de nouveau, le reste est gardé", Wheel.Get("interact", KbSlot) == "F" && Wheel.Get("attack", KbSlot) == "J");
	BSSaveJson::Parse(R"({"interact":{"kb":"MouseScrollUp"},"skill":{"kb":"F"}})", Saved);
	const FBSBindings Swapped = BSSettingsModel::ReadBindings(Saved);
	BS_TRUE("F déjà prise : touche libérée", Swapped.Get("skill", KbSlot) == "F" && Swapped.Get("interact", KbSlot) == "RightMouseButton");
	// Le vrai fichier d'alors : l'échange avait donné F à une carte
	for (const char* Offer : {"offer_prev", "offer_next"})
	{
		B = BSSettingsModel::DefaultBindings();
		std::swap(B.Keys["interact"].Keyboard, B.Keys[Offer].Keyboard);
		BS_TRUE("échange défait", BSSettingsModel::ReadBindings(BSSettingsModel::WriteBindings(B)) == BSSettingsModel::DefaultBindings());
	}
	// Une autre action a pris F depuis, et l'attaque la molette : interagir garde une touche
	B = BSSettingsModel::DefaultBindings();
	B.Keys["attack"].Keyboard = "MouseScrollUp";
	B.Keys["offer_prev"].Keyboard = "LeftMouseButton";
	BSSettingsModel::Assign(B, "attack", "F");
	FBSBindings Look = BSSettingsModel::DefaultBindings();
	BSSettingsModel::Assign(Look, "look_left", "F");
	BS_TRUE("F prise par une action sans touche : une voisine", Look.Get("look_left", KbSlot) == "F" && Look.Get("interact", KbSlot) == "H"
		&& BSSettingsModel::ReadBindings(BSSettingsModel::WriteBindings(Look)) == Look);
	FBSSaveValue Without = BSSettingsModel::WriteBindings(Look);
	Without.Remove("interact");
	BS_TRUE("même chose à la relecture", BSSettingsModel::ReadBindings(Without).Get("interact", KbSlot) == "H");
	BS_TRUE("jamais sans touche", B.Get("attack", KbSlot) == "F" && B.Get("interact", KbSlot) == "H" && BSSettingsModel::FindConflict(B, "interact", "H").empty());

	// Fichier d'une version plus ancienne : l'action qui lui manque ne défait aucun choix
	B = BSSettingsModel::DefaultBindings();
	BSSettingsModel::Assign(B, "attack", "K");
	BSSettingsModel::Assign(B, "dash", "E");
	FBSSaveValue Old = BSSettingsModel::WriteBindings(B);
	Old.Remove("ultimate");
	const FBSBindings Newer = BSSettingsModel::ReadBindings(Old);
	BS_TRUE("choix gardés", Newer.Get("attack", KbSlot) == "K" && Newer.Get("dash", KbSlot) == "E");
	BS_TRUE("la nouvelle action prend la touche libérée", Newer.Get("ultimate", KbSlot) == "LeftShift");
	// Touche libérée déjà reprise par une autre action : aucune plutôt qu'un doublon
	B = BSSettingsModel::DefaultBindings();
	B.Keys["dash"].Keyboard = "E";
	B.Keys["jump"].Keyboard = "LeftShift";
	Old = BSSettingsModel::WriteBindings(B);
	Old.Remove("ultimate");
	const FBSBindings Crowded = BSSettingsModel::ReadBindings(Old);
	BS_TRUE("sans touche, signalée", Crowded.Get("dash", KbSlot) == "E" && Crowded.Get("jump", KbSlot) == "LeftShift"
		&& BSSettingsModel::MissingKeyboard(Crowded) == std::vector<std::string>{"ultimate"});
	BS_PASS;
}

BS_TEST(FBSCoreKeyLayout, "BestSlayer.Core.Touches.Azerty")
{
	const FBSKeyLayout Fr = FBSKeyLayout::Azerty();
	const FBSBindings B = BSSettingsModel::DefaultBindings();
	const std::vector<FBSMappedKey> Lines = BSSettingsModel::Resolve(B, Fr);
	BS_TRUE("ZQSD", HasLine(Lines, "move", "Z", EBSMapKind::Up) && HasLine(Lines, "move", "Q", EBSMapKind::Left)
		&& HasLine(Lines, "move", "S", EBSMapKind::Down) && HasLine(Lines, "move", "D", EBSMapKind::Right));
	BS_FALSE("plus de W", HasLine(Lines, "move", "W", EBSMapKind::Up));
	BS_TRUE("affiché", BSSettingsModel::LabelOf("W", Fr) == FString(TEXT("Z")) && BSSettingsModel::LabelOf("W") == FString(TEXT("W")));
	BS_TRUE("aller-retour", Fr.ToPhysical("A") == "Q" && Fr.ToPhysical(Fr.ToShown("W")) == "W" && Fr.ToPhysical("SpaceBar") == "SpaceBar");
	FBSKeyLayout Odd;
	Odd.Set('W', 'Z');
	Odd.Validate();
	BS_TRUE("disposition incohérente : ignorée", Odd.ToShown("W") == "W");
	BS_TRUE("sans touche", BSSettingsModel::LabelOf("") == FString(TEXT("—")));
	BS_PASS;
}

BS_TEST(FBSCoreResolve, "BestSlayer.Core.Touches.LignesDEntree")
{
	FBSBindings B = BSSettingsModel::DefaultBindings();
	std::vector<FBSMappedKey> Lines = BSSettingsModel::Resolve(B, FBSKeyLayout());
	BS_TRUE("sticks entiers", HasLine(Lines, "move", "Gamepad_Left2D", EBSMapKind::Stick) && HasLine(Lines, "look", "Gamepad_Right2D", EBSMapKind::Stick));
	BS_FALSE("pas en double", HasLine(Lines, "move", "Gamepad_LeftStick_Up", EBSMapKind::Up));
	BS_TRUE("offres au stick droit", HasLine(Lines, "offer_prev", "Gamepad_RightStick_Left", EBSMapKind::Button));
	BS_TRUE("deux Maj", HasLine(Lines, "dash", "LeftShift", EBSMapKind::Button) && HasLine(Lines, "dash", "RightShift", EBSMapKind::Button));
	BS_TRUE("touche fixe", HasLine(Lines, "open_offer", "ThumbMouseButton", EBSMapKind::Button));
	// Avancer sur la croix : les autres sens du stick restent, un par un
	BSSettingsModel::Assign(B, "move_forward", "Gamepad_LeftThumbstick");
	Lines = BSSettingsModel::Resolve(B, FBSKeyLayout());
	BS_FALSE("plus de stick entier", HasLine(Lines, "move", "Gamepad_Left2D", EBSMapKind::Stick));
	BS_TRUE("sens séparés", HasLine(Lines, "move", "Gamepad_LeftThumbstick", EBSMapKind::Up) && HasLine(Lines, "move", "Gamepad_LeftStick_Left", EBSMapKind::Left));
	// Sticks échangés d'un bloc (gaucher) : chaque axe reste analogique
	B = BSSettingsModel::DefaultBindings();
	for (const char* Way : {"Up", "Down", "Left", "Right"})
	{
		const std::string To = std::string("Gamepad_RightStick_") + Way;
		const std::string Move = std::string(Way) == "Up" ? "move_forward" : std::string(Way) == "Down" ? "move_back" : std::string(Way) == "Left" ? "move_left" : "move_right";
		BSSettingsModel::Assign(B, Move, To);
	}
	Lines = BSSettingsModel::Resolve(B, FBSKeyLayout());
	BS_TRUE("sticks inversés", HasLine(Lines, "move", "Gamepad_Right2D", EBSMapKind::Stick) && HasLine(Lines, "look", "Gamepad_Left2D", EBSMapKind::Stick));
	BS_PASS;
}

BS_TEST(FBSCoreStickSide, "BestSlayer.Core.Touches.SensDeStickProgressif")
{
	std::string Stick;
	EBSMapKind Side = EBSMapKind::Button;
	BS_TRUE("sens de stick", BSSettingsModel::StickSideOf("Gamepad_RightStick_Left", Stick, Side));
	BS_TRUE("stick et sens", Stick == "Gamepad_Right2D" && Side == EBSMapKind::Left);
	BS_FALSE("bouton", BSSettingsModel::StickSideOf("Gamepad_LeftThumbstick", Stick, Side));
	float X = -0.4f;
	float Y = 0.3f;
	BSSettingsModel::StickSide(EBSMapKind::Left, EBSMapKind::Left, X, Y);
	BS_NEAR("à mi-course, à mi-vitesse", X, -0.4f, 1e-6);
	BS_NEAR("autre axe laissé", Y, 0.f, 1e-6);
	X = 0.f;
	Y = 0.7f;
	BSSettingsModel::StickSide(EBSMapKind::Down, EBSMapKind::Down, X, Y);
	BS_NEAR("le sens déplacé ne répond plus au stick", Y, 0.f, 1e-6);
	// Haut et bas échangés
	Y = 0.7f;
	BSSettingsModel::StickSide(EBSMapKind::Up, EBSMapKind::Down, X, Y);
	BS_NEAR("inversé, toujours progressif", Y, -0.7f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSCoreLockKeys, "BestSlayer.Core.Touches.Verrouillage")
{
	const FBSBindings Start = BSSettingsModel::DefaultBindings();
	BS_TRUE("touche A en AZERTY et R3", Start.Get("lock_target", EBSBindSlot::Keyboard) == "Q" && Start.Get("lock_target", EBSBindSlot::Gamepad) == "Gamepad_RightThumbstick");
	for (const FBSInputActionDef& A : BSSettingsModel::Actions())
	{
		for (const EBSBindSlot Slot : {EBSBindSlot::Keyboard, EBSBindSlot::Gamepad})
		{
			BS_TRUE("aucun conflit au départ", BSSettingsModel::FindConflict(Start, A.Id, Start.Get(A.Id, Slot)).empty());
		}
	}
	BS_TRUE("la molette sert aux cartes et aux cibles, jamais ensemble", BSSettingsModel::CanShare("target_prev", "offer_prev") && !BSSettingsModel::CanShare("target_prev", "attack"));
	// Sauvegarde d'avant le verrouillage : R3 aux envois PvP n'y était que le défaut
	FBSSaveValue Old = BSSettingsModel::WriteBindings(Start);
	Old.Edit("pvp_sends").Set("pad", "Gamepad_RightThumbstick");
	for (const char* Id : {"lock_target", "target_prev", "target_next"}) { Old.Edit(Id) = FBSSaveValue(); }
	FBSBindings Read = BSSettingsModel::ReadBindings(Old);
	BS_TRUE("ancienne sauvegarde : R3 à la cible, L3 aux envois", Read == Start);
	// Un joueur qui a mis Q ailleurs garde son choix
	Old.Edit("skill").Set("kb", "Q");
	Read = BSSettingsModel::ReadBindings(Old);
	BS_TRUE("touche choisie gardée", Read.Get("skill", EBSBindSlot::Keyboard) == "Q" && !(Read.Get("lock_target", EBSBindSlot::Keyboard) == "Q"));
	// Et un échange fait après coup se relit tel quel
	FBSBindings Swapped = Start;
	BSSettingsModel::Assign(Swapped, "pvp_sends", "Gamepad_RightThumbstick");
	BS_TRUE("échange relu", BSSettingsModel::ReadBindings(BSSettingsModel::WriteBindings(Swapped)) == Swapped);
	BS_PASS;
}

BS_TEST(FBSCoreClearAndWheel, "BestSlayer.Core.Touches.ViderEtMolette")
{
	FBSMemoryDisk Disk;
	FBSSettingsStore Store(Disk);
	Store.Load();
	Store.Rebind("look_up", "I");
	BS_TRUE("vidé", Store.Clear("look_up", EBSBindSlot::Keyboard));
	BS_FALSE("déjà vide", Store.Clear("look_up", EBSBindSlot::Keyboard));
	BS_FALSE("action inconnue", Store.Clear("voler", EBSBindSlot::Keyboard));
	BS_TRUE("manette gardée", Store.GetBindings().Get("look_up", EBSBindSlot::Gamepad) == "Gamepad_RightStick_Up");
	Store.Clear("jump", EBSBindSlot::Keyboard);
	FBSSettingsStore Again(Disk);
	Again.Load();
	BS_TRUE("vide au lancement suivant", Again.GetBindings().Get("jump", EBSBindSlot::Keyboard).empty());
	// Molette : impossible à maintenir
	FBSRebindSession Session(Store);
	Session.Begin("sheet", EBSBindSlot::Keyboard);
	Session.Press("MouseScrollUp", FBSKeyLayout());
	BS_TRUE("refusée, en attente d'une autre", Session.GetState() == FBSRebindSession::EState::Waiting && !Session.GetMessage().IsEmpty());
	BS_TRUE("fiche inchangée", Store.GetBindings().Get("sheet", EBSBindSlot::Keyboard) == "Tab");
	Session.Cancel();
	Store.Clear("target_prev", EBSBindSlot::Keyboard); // la molette change de cible au départ : ici, elle est libre
	Session.Begin("attack", EBSBindSlot::Keyboard);
	Session.Press("MouseScrollUp", FBSKeyLayout());
	BS_FALSE("ni pour interagir : forger se tient", BSSettingsModel::CanServe("interact", "MouseScrollUp") || BSSettingsModel::CanServe("interact", "MouseScrollDown"));
	BS_TRUE("acceptée pour un coup", Store.GetBindings().Get("attack", EBSBindSlot::Keyboard) == "MouseScrollUp");
	// L'échange ne la glisse pas non plus sous une action à tenir
	BS_EQ("annoncé", static_cast<int32>(BSSettingsModel::LeftWithout(Store.GetBindings(), "attack", "Tab").size()), 1);
	Store.Rebind("attack", "Tab");
	BS_TRUE("fiche sans touche plutôt que sur la molette", Store.GetBindings().Get("sheet", EBSBindSlot::Keyboard).empty());
	BS_PASS;
}

BS_TEST(FBSCoreSettingsStore, "BestSlayer.Core.Reglages.Fichier")
{
	FBSMemoryDisk Disk;
	FBSSettingsStore Store(Disk);
	BS_FALSE("premier lancement", Store.Load());
	int32 Heard = 0;
	EBSSettingsPart Last = EBSSettingsPart::None;
	Store.OnChanged = [&](EBSSettingsPart P) { ++Heard; Last = P; };
	BS_TRUE("clé", Store.Set("video/fov", 90));
	BS_TRUE("caméra seule", Last == EBSSettingsPart::Camera);
	BS_FALSE("clé inconnue", Store.Set("video/arc_en_ciel", 1));
	BS_FALSE("mauvais type", Store.Set("video/vsync", "non"));
	Store.Set("video/fov", 90);
	BS_EQ("un seul changement", Heard, 1);
	BS_EQ("une écriture", Store.GetWriteCount(), 1);
	// Curseur déplacé : entendu tout de suite, écrit une fois à la fermeture
	Store.BeginEdit();
	for (int32 I = 0; I < 30; ++I)
	{
		Store.Set("audio/music", I / 30.0);
	}
	BS_EQ("trente changements", Heard, 31);
	BS_EQ("pas encore écrit", Store.GetWriteCount(), 1);
	Store.EndEdit();
	BS_EQ("écrit une fois", Store.GetWriteCount(), 2);
	Store.BeginEdit();
	Store.EndEdit();
	BS_EQ("sans changement, sans écriture", Store.GetWriteCount(), 2);
	Store.Rebind("attack", "K");
	BS_TRUE("touches", Last == EBSSettingsPart::Bindings);

	// Clés d'une version plus récente gardées
	std::string& Text = Disk.Files["settings.json"];
	FBSSaveValue Root;
	BSSaveJson::Parse(Text, Root);
	Root.Edit("video").Set("hdr", true);
	Root.Set("version", 5);
	Text = BSSaveJson::Write(Root, true);
	FBSSettingsStore Next(Disk);
	BS_TRUE("relu", Next.Load());
	BS_NEAR("fov", Next.Get().Fov, 90.0, 0.0);
	BS_TRUE("touche", Next.GetBindings().Get("attack", KbSlot) == "K");
	Next.Set("video/vsync", false);
	BSSaveJson::Parse(Disk.Files["settings.json"], Root);
	BS_TRUE("inconnu gardé", Root["video"]["hdr"].AsBool() && Root["version"].AsInt() == 5);
	Next.Reset(EBSSettingsPart::Bindings);
	BS_TRUE("touches de départ", Next.GetBindings() == BSSettingsModel::DefaultBindings());
	BS_NEAR("image gardée", Next.Get().Fov, 90.0, 0.0);
	Next.Reset(EBSSettingsPart::All);
	BS_NEAR("tout au départ", Next.Get().Fov, 70.0, 0.0);
	BS_PASS;
}

BS_TEST(FBSCoreSettingsBroken, "BestSlayer.Core.Reglages.Pannes")
{
	FBSMemoryDisk Disk;
	Disk.Files["settings.json"] = "{ \"video\": Object(Node) }";
	FBSSettingsStore Store(Disk);
	Store.Load();
	BS_TRUE("abîmé", Store.WasDamaged() && Disk.Exists("settings.corrupt.json"));
	BS_NEAR("départ", Store.Get().Fov, 70.0, 0.0);
	int32 Failures = 0;
	Store.OnSaveFailed = [&Failures](const FString&) { ++Failures; };
	Disk.FailRemove = {"settings.json"};
	Store.Set("video/fov", 80);
	BS_EQ("échec annoncé", Failures, 1);
	BS_NEAR("réglage appliqué quand même", Store.Get().Fov, 80.0, 0.0);
	BS_FALSE("aucun .tmp laissé", Disk.Exists("settings.json.tmp"));
	BS_PASS;
}

BS_TEST(FBSCoreSettingsParts, "BestSlayer.Core.Reglages.ChampDeVisionSansFenetre")
{
	FBSMemoryDisk Disk;
	FBSSettingsStore Store(Disk);
	Store.Load();
	EBSSettingsPart Seen = EBSSettingsPart::None;
	Store.OnChanged = [&Seen](EBSSettingsPart Part) { Seen = Part; };
	Store.Set("video/fov", 90.0);
	BS_TRUE("caméra seule", Seen == EBSSettingsPart::Camera);
	Store.Set("video/vsync", false);
	BS_TRUE("image seule", Seen == EBSSettingsPart::Video);
	Store.Reset(EBSSettingsPart::Video);
	BS_TRUE("les deux", Seen == (EBSSettingsPart::Camera | EBSSettingsPart::Video) && Store.Get().Fov == 70.0);
	BS_PASS;
}

BS_TEST(FBSCoreSettingsHeld, "BestSlayer.Core.Reglages.FichierTenuJamaisEcrase")
{
	FBSMemoryDisk Disk;
	{
		FBSSettingsStore Store(Disk);
		Store.Load();
		Store.Set("audio/music", 0.2);
	}
	const std::string Before = Disk.Files["settings.json"];
	Disk.FailRead = {"settings.json"};
	FBSSettingsStore Store(Disk);
	int32 Told = 0;
	Store.OnSaveFailed = [&Told](const FString&) { ++Told; };
	BS_TRUE("présent mais tenu", Store.Load() && Store.IsLocked() && !Store.WasDamaged());
	Store.Set("audio/music", 0.9);
	BS_TRUE("dit au joueur", Told == 1);
	BS_TRUE("fichier intact", Disk.Files["settings.json"] == Before);
	// Libéré pendant la session : les changements s'ajoutent aux choix gardés
	int32 All = 0;
	Store.OnChanged = [&All](EBSSettingsPart Part) { All += Part == EBSSettingsPart::All ? 1 : 0; };
	Disk.FailRead.clear();
	Store.Set("audio/sfx", 0.3);
	FBSSettingsStore Next(Disk);
	Next.Load();
	BS_TRUE("repris", !Store.IsLocked() && All == 1 && Next.Get().Music == 0.9 && Next.Get().Sfx == 0.3);
	BS_PASS;
}

BS_TEST(FBSCoreSettingsHeldUntouched, "BestSlayer.Core.Reglages.FichierLibereGardeLesChoix")
{
	FBSMemoryDisk Disk;
	{
		FBSSettingsStore Store(Disk);
		Store.Load();
		Store.Set("audio/music", 0.2);
		Store.Rebind("jump", "J");
	}
	Disk.FailRead = {"settings.json"};
	FBSSettingsStore Store(Disk);
	Store.Load();
	Disk.FailRead.clear();
	Store.BeginEdit();
	BS_TRUE("relus à l'ouverture des options", Store.Get().Music == 0.2 && Store.GetBindings().Get("jump", EBSBindSlot::Keyboard) == "J");
	Store.EndEdit();
	BS_PASS;
}

BS_TEST(FBSCoreDashLoss, "BestSlayer.Core.Touches.SecondBoutonDuDash")
{
	const FBSBindings B = BSSettingsModel::DefaultBindings();
	const std::vector<std::string> Lost = BSSettingsModel::LeftWithout(B, "look_left", "LeftShift");
	BS_TRUE("le bouton B ne remplace pas une touche du clavier", Lost.size() == 1 && Lost[0] == "dash");
	BS_PASS;
}

BS_TEST(FBSCoreNotice, "BestSlayer.Core.Reglages.IndicateurDeSauvegarde")
{
	FBSSaveNotice N;
	N.Configure(FBSSaveValue::Object());
	BS_TRUE("muet au départ", N.GetIconAlpha() <= 0.f && N.GetMessage().IsEmpty());
	N.NoteSaved();
	N.Tick(0.5f);
	BS_NEAR("icône pleine", N.GetIconAlpha(), 1.f, 1e-4f);
	N.Tick(0.4f);
	BS_NEAR("icône qui s'efface", N.GetIconAlpha(), 0.4f, 1e-3f);
	N.Tick(0.2f);
	BS_NEAR("icône partie", N.GetIconAlpha(), 0.f, 1e-6f);
	N.Say(TEXT("un"));
	N.Say(TEXT("un"));
	N.Say(TEXT("deux"));
	N.Tick(4.9f);
	BS_TRUE("premier message", N.GetMessage() == FString(TEXT("un")) && N.GetMessageAlpha() < 1.f);
	N.Tick(0.2f);
	BS_TRUE("puis le second, sans doublon", N.GetMessage() == FString(TEXT("deux")) && N.GetMessageAlpha() >= 1.f);
	N.Tick(5.f);
	BS_TRUE("fini", N.GetMessage().IsEmpty() && N.GetMessageAlpha() <= 0.f);
	BS_PASS;
}

BS_TEST(FBSCoreRebind, "BestSlayer.Core.Touches.Capture")
{
	FBSMemoryDisk Disk;
	FBSSettingsStore Store(Disk);
	Store.Load();
	const FBSKeyLayout Fr = FBSKeyLayout::Azerty();
	FBSRebindSession S(Store);
	using EState = FBSRebindSession::EState;
	BS_FALSE("action inconnue", S.Begin("voler", KbSlot));
	BS_FALSE("rien en attente", S.Press("K", Fr));
	S.Begin("jump", KbSlot);
	BS_TRUE("mauvais emplacement avalé", S.Press("Gamepad_DPad_Up", Fr) && S.GetState() == EState::Waiting);
	BS_TRUE("réservée", S.Press("F11", Fr) && S.GetState() == EState::Waiting && !S.GetMessage().IsEmpty());
	S.Press("W", Fr);
	BS_TRUE("position gardée", S.GetState() == EState::Done && Store.GetBindings().Get("jump", KbSlot) == "Z");

	S.Begin("jump", KbSlot);
	S.Press("E", Fr);
	BS_TRUE("question posée", S.GetState() == EState::AskSwap && S.GetMessage().Contains(FString(TEXT("Ultime"))));
	BS_TRUE("rien changé avant la réponse", Store.GetBindings().Get("ultimate", KbSlot) == "E");
	S.Answer(false);
	BS_TRUE("refus", S.GetState() == EState::Cancelled && Store.GetBindings().Get("ultimate", KbSlot) == "E");
	S.Begin("jump", KbSlot);
	S.Press("E", Fr);
	S.Answer(true);
	BS_TRUE("échange", Store.GetBindings().Get("jump", KbSlot) == "E" && Store.GetBindings().Get("ultimate", KbSlot) == "Z");
	S.Begin("jump", PadSlot);
	S.Press("Escape", Fr);
	BS_TRUE("Échap annule", S.GetState() == EState::Cancelled);
	S.Begin("jump", PadSlot);
	for (int32 I = 0; I < 20; ++I)
	{
		S.Tick(0.5f);
	}
	BS_TRUE("sans réponse, s'arrête", S.GetState() == EState::Cancelled);
	S.Begin("jump", PadSlot);
	S.Press("Gamepad_Special_Right", Fr);
	BS_TRUE("Start annule à la manette", S.GetState() == EState::Cancelled);

	// La caméra n'a pas de touche au clavier : lui donner la fiche laisserait l'action sans rien, et l'écran le dit
	S.Begin("look_left", KbSlot);
	S.Press("Tab", Fr);
	BS_TRUE("perte annoncée", S.GetState() == EState::AskSwap && S.GetMessage().Contains(FString(TEXT("Plus aucune touche pour : Fiche"))));
	S.Answer(false);
	// Interagir, lui, prend une touche voisine : la forge reste achetable
	S.Begin("look_left", KbSlot);
	S.Press("F", Fr);
	BS_TRUE("question, sans perte", S.GetState() == EState::AskSwap && !S.GetMessage().Contains(FString(TEXT("Plus aucune touche"))));
	S.Answer(false);
	// Le signal d'équipe a sa ligne : sa touche ne part pas sans question, et se change
	S.Begin("jump", KbSlot);
	S.Press("MiddleMouseButton", Fr);
	BS_TRUE("signal annoncé", S.GetState() == EState::AskSwap && S.GetMessage().Contains(FString(TEXT("Signal"))));
	S.Answer(false);
	S.Begin("team_signal", KbSlot);
	S.Press("T", Fr);
	const std::vector<FBSMappedKey> Heard = BSSettingsModel::Resolve(Store.GetBindings(), Fr);
	BS_TRUE("signal remappé", S.GetState() == EState::Done && std::any_of(Heard.begin(), Heard.end(), [](const FBSMappedKey& Line) { return Line.Action == "team_signal" && Line.Key == "T"; }));
	BS_PASS;
}

BS_TEST(FBSCoreShopKeys, "BestSlayer.Core.Touches.Etal")
{
	const auto Shown = [](const FBSBindings& B, const FBSKeyLayout& Layout, int32 Slot)
	{
		return BSSettingsModel::BestKey(BSSettingsModel::FreeKeys(BSSettingsModel::ShopKeys(Slot), BSSettingsModel::Resolve(B, Layout)), EBSBindSlot::Keyboard);
	};
	for (const FBSKeyLayout& Layout : {FBSKeyLayout(), FBSKeyLayout::Azerty()})
	{
		FBSBindings B = BSSettingsModel::DefaultBindings();
		BS_TRUE("1 2 3", Shown(B, Layout, 0) == "One" && Shown(B, Layout, 1) == "Two" && Shown(B, Layout, 2) == "Three");
		// « 1 » choisie pour une action : Unreal l'annonce One en QWERTY, Ampersand en AZERTY ; les deux noms cèdent
		for (const char* Name : {"One", "Ampersand"})
		{
			B = BSSettingsModel::DefaultBindings();
			BSSettingsModel::Assign(B, "skill", Name);
			BS_TRUE("1 prise", Shown(B, Layout, 0) == "NumPadOne" && Shown(B, Layout, 1) == "Two");
		}
	}
	// L'ordre des touches du contexte ne compte pas : l'AZERTY venait la première et s'affichait « & É " »
	BS_TRUE("jamais &", BSSettingsModel::BestKey({"Ampersand", "NumPadOne", "One", "Left"}, EBSBindSlot::Keyboard) == "One");
	BS_TRUE("AZERTY seule", BSSettingsModel::BestKey({"Quote"}, EBSBindSlot::Keyboard) == "Three");
	BS_TRUE("manette", BSSettingsModel::BestKey(BSSettingsModel::ShopKeys(1), EBSBindSlot::Gamepad) == "Gamepad_DPad_Up");
	BS_TRUE("plus rien", BSSettingsModel::BestKey({}, EBSBindSlot::Keyboard).empty());
	BS_TRUE("hors étal", BSSettingsModel::ShopKeys(3).empty());
	BS_PASS;
}

BS_TEST(FBSCoreLastDevice, "BestSlayer.Core.Touches.DernierAppareil")
{
	FBSLastDevice Last;
	BS_FALSE("clavier au départ", Last.IsPad());
	for (const char* Key : {"Gamepad_LeftShoulder", "Gamepad_Special_Left", "Gamepad_DPad_Up", "Gamepad_RightThumbstick"})
	{
		Last.NoteKey(Key);
		BS_TRUE("bouton de manette", Last.IsPad());
		for (const char* Board : {"E", "F", "LeftShift", "Tab", "One", "ThumbMouseButton"})
		{
			Last.NoteKey(Key);
			Last.NoteKey(Board);
			BS_FALSE("touche de clavier ou de souris", Last.IsPad());
		}
	}
	Last.NoteAxis("Gamepad_LeftX", 0.15f);
	BS_FALSE("stick usé", Last.IsPad());
	Last.NoteAxis("Gamepad_LeftX", -0.8f);
	BS_TRUE("stick poussé", Last.IsPad());
	Last.NoteMouse(2.0, 1.0, 10.0);
	BS_TRUE("table bousculée", Last.IsPad());
	Last.NoteMouse(-9.0, 4.0, 11.0);
	BS_FALSE("souris", Last.IsPad());
	Last.NoteAxis("Gamepad_LeftX", 1.f);
	for (int32 I = 0; I < 200; ++I) { Last.NoteMouse(I % 2 == 0 ? 2.0 : -2.0, 0.0, 12.0 + I * 0.001); }
	BS_TRUE("vibration de la table : ses allers-retours s'annulent", Last.IsPad());
	for (int32 I = 0; I < 100; ++I) { Last.NoteMouse(0.1, 0.0, 13.0 + I * 0.001); }
	BS_FALSE("geste lent d'une souris à 1000 Hz", Last.IsPad());
	Last.NoteKey("Gamepad_FaceButton_Bottom");
	Last.NoteMouse(1.0, 0.0, 13.11);
	BS_TRUE("la manette reprise ne repart pas du geste d'avant", Last.IsPad());
	for (int32 I = 0; I < 20; ++I) { Last.NoteMouse(1.0, 0.0, 14.0 + I); }
	BS_TRUE("dérive d'un pixel par seconde", Last.IsPad());
	BS_PASS;
}

BS_TEST(FBSCoreSettingsHalfReplaced, "BestSlayer.Core.Reglages.RenommageRefuse")
{
	for (const int32 Cut : {-1, 0, 20})
	{
		FBSMemoryDisk Disk;
		{
			FBSSettingsStore Store(Disk);
			Store.Load();
			Store.Set("video/fov", FBSSaveValue(95.0));
			Disk.FailRename = {"settings.json"};
			Store.Set("audio/music", FBSSaveValue(0.1));
			BS_FALSE("fichier définitif parti", Disk.Exists("settings.json"));
			Disk.TruncateAt = Cut;
			for (int32 i = 0; i < 3; ++i)
			{
				Store.Set("audio/music", FBSSaveValue(0.2 + 0.1 * i));
			}
		}
		{
			FBSSettingsStore Stuck(Disk);
			Stuck.Load();
			BS_NEAR("relu même si le renommage échoue encore", Stuck.Get().Fov, 95.0, 1e-9);
		}
		Disk.FailRename.clear();
		Disk.TruncateAt = -1;
		FBSSettingsStore Next(Disk);
		Next.Load();
		BS_NEAR("champ de vision gardé", Next.Get().Fov, 95.0, 1e-9);
		Next.Set("audio/music", FBSSaveValue(0.5));
		BS_TRUE("tout est rangé", Disk.Exists("settings.json") && !Disk.Exists("settings.json.prev") && !Disk.Exists("settings.json.tmp"));
	}
	BS_PASS;
}
