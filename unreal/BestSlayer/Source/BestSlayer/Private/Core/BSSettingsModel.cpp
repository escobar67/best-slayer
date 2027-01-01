#include "Core/BSSettingsModel.h"
#include "Core/BSLangue.h"

#include <algorithm>
#include <cmath>

namespace BSSettingsModelDetail
{
	bool Holds(const std::vector<std::string>& List, const std::string& V)
	{
		return std::find(List.begin(), List.end(), V) != List.end();
	}


	const TCHAR* const Moving = BS_N("Déplacement");
	const TCHAR* const Fight = BS_N("Combat");
	const TCHAR* const Screen = BS_N("Interface");
	const TCHAR* const Camera = BS_N("Caméra");
	const TCHAR* const Offers = BS_N("Offres d'amélioration");

	/** Caméra au stick et changement de cible : suspendus pendant une offre. */
	const std::vector<std::string> OfferSuspended = {"look_left", "look_right", "look_up", "look_down", "target_prev", "target_next"};
	/** Pause et retour, plein écran, pause à la manette. */
	const std::vector<std::string> Reserved = {"Escape", "F11", "Gamepad_Special_Right"};

	struct FKeyName
	{
		const char* Key;
		const TCHAR* Label;
	};

	/** Touches connues hors lettres, chiffres et touches de fonction. */
	const FKeyName Names[] = {
		{"SpaceBar", BS_N("Espace")}, {"Tab", TEXT("Tab")}, {"Enter", BS_N("Entrée")}, {"BackSpace", BS_N("Retour arrière")},
		{"CapsLock", BS_N("Verr. Maj")}, {"LeftShift", BS_N("Maj")}, {"LeftControl", TEXT("Ctrl")}, {"LeftAlt", TEXT("Alt")},
		{"Escape", BS_N("Échap")}, {"Left", TEXT("←")}, {"Right", TEXT("→")}, {"Up", TEXT("↑")}, {"Down", TEXT("↓")},
		{"Insert", BS_N("Inser")}, {"Delete", BS_N("Suppr")}, {"Home", BS_N("Début")}, {"End", BS_N("Fin")},
		{"PageUp", BS_N("Page ↑")}, {"PageDown", BS_N("Page ↓")},
		{"NumPadZero", BS_N("Pavé 0")}, {"NumPadOne", BS_N("Pavé 1")}, {"NumPadTwo", BS_N("Pavé 2")}, {"NumPadThree", BS_N("Pavé 3")},
		{"NumPadFour", BS_N("Pavé 4")}, {"NumPadFive", BS_N("Pavé 5")}, {"NumPadSix", BS_N("Pavé 6")}, {"NumPadSeven", BS_N("Pavé 7")},
		{"NumPadEight", BS_N("Pavé 8")}, {"NumPadNine", BS_N("Pavé 9")}, {"Multiply", BS_N("Pavé *")}, {"Add", BS_N("Pavé +")},
		{"Subtract", BS_N("Pavé -")}, {"Decimal", BS_N("Pavé .")}, {"Divide", BS_N("Pavé /")},
		{"Zero", TEXT("0")}, {"One", TEXT("1")}, {"Two", TEXT("2")}, {"Three", TEXT("3")}, {"Four", TEXT("4")},
		{"Five", TEXT("5")}, {"Six", TEXT("6")}, {"Seven", TEXT("7")}, {"Eight", TEXT("8")}, {"Nine", TEXT("9")},
		{"Semicolon", TEXT(";")}, {"Equals", TEXT("=")}, {"Comma", TEXT(",")}, {"Hyphen", TEXT("-")}, {"Underscore", TEXT("_")},
		{"Period", TEXT(".")}, {"Slash", TEXT("/")}, {"Tilde", TEXT("~")}, {"LeftBracket", TEXT("[")}, {"Backslash", TEXT("\\")},
		{"RightBracket", TEXT("]")}, {"Apostrophe", TEXT("'")}, {"Quote", TEXT("\"")}, {"Ampersand", TEXT("&")}, {"Asterix", TEXT("*")},
		{"Caret", TEXT("^")}, {"Colon", TEXT(":")}, {"Dollar", TEXT("$")}, {"Exclamation", TEXT("!")}, {"LeftParantheses", TEXT("(")},
		{"RightParantheses", TEXT(")")}, {"A_AccentGrave", TEXT("À")}, {"E_AccentGrave", TEXT("È")}, {"E_AccentAigu", TEXT("É")},
		{"C_Cedille", TEXT("Ç")}, {"Section", TEXT("§")},
		{"LeftMouseButton", BS_N("Clic gauche")}, {"RightMouseButton", BS_N("Clic droit")}, {"MiddleMouseButton", BS_N("Clic molette")},
		{"ThumbMouseButton", BS_N("Souris 4")}, {"ThumbMouseButton2", BS_N("Souris 5")},
		{"MouseScrollUp", BS_N("Molette ↑")}, {"MouseScrollDown", BS_N("Molette ↓")},
		{"Gamepad_FaceButton_Bottom", TEXT("A")}, {"Gamepad_FaceButton_Right", TEXT("B")}, {"Gamepad_FaceButton_Left", TEXT("X")},
		{"Gamepad_FaceButton_Top", TEXT("Y")}, {"Gamepad_LeftShoulder", TEXT("LB")}, {"Gamepad_RightShoulder", TEXT("RB")},
		{"Gamepad_LeftTrigger", TEXT("LT")}, {"Gamepad_RightTrigger", TEXT("RT")}, {"Gamepad_LeftThumbstick", TEXT("L3")},
		{"Gamepad_RightThumbstick", TEXT("R3")}, {"Gamepad_Special_Left", BS_N("Vue")}, {"Gamepad_Special_Right", TEXT("Start")},
		{"Gamepad_DPad_Up", BS_N("Croix ↑")}, {"Gamepad_DPad_Down", BS_N("Croix ↓")}, {"Gamepad_DPad_Left", BS_N("Croix ←")},
		{"Gamepad_DPad_Right", BS_N("Croix →")},
		{"Gamepad_LeftStick_Up", BS_N("Stick G ↑")}, {"Gamepad_LeftStick_Down", BS_N("Stick G ↓")},
		{"Gamepad_LeftStick_Left", BS_N("Stick G ←")}, {"Gamepad_LeftStick_Right", BS_N("Stick G →")},
		{"Gamepad_RightStick_Up", BS_N("Stick D ↑")}, {"Gamepad_RightStick_Down", BS_N("Stick D ↓")},
		{"Gamepad_RightStick_Left", BS_N("Stick D ←")}, {"Gamepad_RightStick_Right", BS_N("Stick D →")},
	};

	bool IsLetter(const std::string& Key) { return Key.size() == 1 && Key[0] >= 'A' && Key[0] <= 'Z'; }

	/** « F1 » à « F12 ». */
	bool IsFunction(const std::string& Key)
	{
		if (Key.size() < 2 || Key.size() > 3 || Key[0] != 'F' || Key[1] < '1' || Key[1] > '9')
		{
			return false;
		}
		return Key.size() == 2 || (Key[1] == '1' && Key[2] >= '0' && Key[2] <= '2');
	}

	const FKeyName* NameOf(const std::string& Key)
	{
		for (const FKeyName& N : Names)
		{
			if (Key == N.Key)
			{
				return &N;
			}
		}
		return nullptr;
	}

	// --- Visiteurs --------------------------------------------------------------------------------------------------------

	/** Valeur lue vers un réglage, avec ses bornes ; rend faux si le type ne convient pas. */
	struct FTake
	{
		static bool Flag(const FBSSaveValue& In, bool& V)
		{
			if (!In.IsBool()) { return false; }
			V = In.AsBool();
			return true;
		}
		static bool Number(const FBSSaveValue& In, double& V, double Lo, double Hi)
		{
			if (!In.IsNumber() || (In.GetType() == FBSSaveValue::EType::Float && std::isnan(In.AsDouble(std::nan(""))))) { return false; }
			V = std::clamp(In.AsDouble(), Lo, Hi);
			return true;
		}
		static bool Whole(const FBSSaveValue& In, int32& V, int32 Lo, int32 Hi)
		{
			double N = 0.0;
			if (!Number(In, N, Lo, Hi)) { return false; }
			V = static_cast<int32>(std::lround(N));
			return true;
		}
		static bool Choice(const FBSSaveValue& In, int32& V, std::initializer_list<const char*> Options)
		{
			int32 I = 0;
			for (const char* Option : Options)
			{
				if (In.IsText() && In.AsText() == Option)
				{
					V = I;
					return true;
				}
				++I;
			}
			return false;
		}
	};

	struct FReadVisitor
	{
		const FBSSaveValue& Root;
		void Flag(const char* Section, const char* Name, bool& V) const { FTake::Flag(Root[Section][Name], V); }
		void Number(const char* Section, const char* Name, double& V, double Lo, double Hi) const { FTake::Number(Root[Section][Name], V, Lo, Hi); }
		void Whole(const char* Section, const char* Name, int32& V, int32 Lo, int32 Hi) const { FTake::Whole(Root[Section][Name], V, Lo, Hi); }
		void Choice(const char* Section, const char* Name, int32& V, std::initializer_list<const char*> O) const { FTake::Choice(Root[Section][Name], V, O); }
	};

	const char* OptionAt(std::initializer_list<const char*> Options, int32 I)
	{
		return *(Options.begin() + std::clamp<int32>(I, 0, static_cast<int32>(Options.size()) - 1));
	}

	struct FWriteVisitor
	{
		FBSSaveValue& Root;
		void Flag(const char* Section, const char* Name, const bool& V) const { Root.Edit(Section).Set(Name, V); }
		void Number(const char* Section, const char* Name, const double& V, double Lo, double Hi) const { Root.Edit(Section).Set(Name, std::isfinite(V) ? std::clamp(V, Lo, Hi) : Lo); }
		void Whole(const char* Section, const char* Name, const int32& V, int32 Lo, int32 Hi) const { Root.Edit(Section).Set(Name, std::clamp(V, Lo, Hi)); }
		void Choice(const char* Section, const char* Name, const int32& V, std::initializer_list<const char*> O) const { Root.Edit(Section).Set(Name, OptionAt(O, V)); }
	};

	struct FSetVisitor
	{
		const std::string& Key;
		const FBSSaveValue& Value;
		bool bDone = false;
		bool Mine(const char* Section, const char* Name) const { return Key == std::string(Section) + "/" + Name; }
		void Flag(const char* Section, const char* Name, bool& V) { if (Mine(Section, Name)) { bDone = FTake::Flag(Value, V); } }
		void Number(const char* Section, const char* Name, double& V, double Lo, double Hi) { if (Mine(Section, Name)) { bDone = FTake::Number(Value, V, Lo, Hi); } }
		void Whole(const char* Section, const char* Name, int32& V, int32 Lo, int32 Hi) { if (Mine(Section, Name)) { bDone = FTake::Whole(Value, V, Lo, Hi); } }
		void Choice(const char* Section, const char* Name, int32& V, std::initializer_list<const char*> O) { if (Mine(Section, Name)) { bDone = FTake::Choice(Value, V, O); } }
	};

	/** Action → axe (« move », « look ») et sens ; faux pour un simple bouton. */
	bool AxisOf(const std::string& Action, std::string& OutAxis, EBSMapKind& OutKind)
	{
		struct FAxis { const char* Action; const char* Axis; EBSMapKind Kind; };
		static const FAxis All[] = {
			{"move_forward", "move", EBSMapKind::Up}, {"move_back", "move", EBSMapKind::Down},
			{"move_left", "move", EBSMapKind::Left}, {"move_right", "move", EBSMapKind::Right},
			{"look_up", "look", EBSMapKind::Up}, {"look_down", "look", EBSMapKind::Down},
			{"look_left", "look", EBSMapKind::Left}, {"look_right", "look", EBSMapKind::Right}};
		for (const FAxis& A : All)
		{
			if (Action == A.Action)
			{
				OutAxis = A.Axis;
				OutKind = A.Kind;
				return true;
			}
		}
		return false;
	}

	/** Les quatre sens sont sur le même stick, dans l'ordre : « Gamepad_Left2D » ou « Gamepad_Right2D », sinon vide. */
	std::string WholeStick(const FBSBindings& B, const char* const (&Four)[4])
	{
		for (const char* Side : {"Left", "Right"})
		{
			const std::string Base = std::string("Gamepad_") + Side + "Stick_";
			if (B.Get(Four[0], EBSBindSlot::Gamepad) == Base + "Up" && B.Get(Four[1], EBSBindSlot::Gamepad) == Base + "Down"
				&& B.Get(Four[2], EBSBindSlot::Gamepad) == Base + "Left" && B.Get(Four[3], EBSBindSlot::Gamepad) == Base + "Right")
			{
				return std::string("Gamepad_") + Side + "2D";
			}
		}
		return std::string();
	}
}

// --- Disposition du clavier ----------------------------------------------------------------------------------------------

FBSKeyLayout::FBSKeyLayout()
{
	for (int32 I = 0; I < 26; ++I)
	{
		Letters[I] = static_cast<char>('A' + I);
	}
}

void FBSKeyLayout::Validate()
{
	bool Seen[26] = {};
	for (const char L : Letters)
	{
		if (L < 'A' || L > 'Z' || Seen[L - 'A'])
		{
			*this = FBSKeyLayout();
			return;
		}
		Seen[L - 'A'] = true;
	}
}

bool FBSKeyLayout::operator==(const FBSKeyLayout& O) const { return std::equal(Letters, Letters + 26, O.Letters); }

std::string FBSKeyLayout::ToShown(const std::string& Key) const
{
	return BSSettingsModelDetail::IsLetter(Key) ? std::string(1, Letters[Key[0] - 'A']) : Key;
}

std::string FBSKeyLayout::ToPhysical(const std::string& Key) const
{
	for (int32 I = 0; BSSettingsModelDetail::IsLetter(Key) && I < 26; ++I)
	{
		if (Letters[I] == Key[0])
		{
			return std::string(1, static_cast<char>('A' + I));
		}
	}
	return Key;
}

FBSKeyLayout FBSKeyLayout::Azerty()
{
	FBSKeyLayout Out;
	Out.Set('Q', 'A');
	Out.Set('A', 'Q');
	Out.Set('W', 'Z');
	Out.Set('Z', 'W');
	return Out;
}

std::string FBSBindings::Get(const std::string& Action, EBSBindSlot Slot) const
{
	const auto It = Keys.find(Action);
	return It == Keys.end() ? std::string() : It->second.Of(Slot);
}

// --- Réglages --------------------------------------------------------------------------------------------------------------

FBSGameSettings BSSettingsModel::Read(const FBSSaveValue& Root)
{
	FBSGameSettings S;
	Visit(S, BSSettingsModelDetail::FReadVisitor{Root});
	return S;
}

void BSSettingsModel::Write(const FBSGameSettings& S, FBSSaveValue& Root)
{
	Visit(S, BSSettingsModelDetail::FWriteVisitor{Root});
}

bool BSSettingsModel::Set(FBSGameSettings& S, const std::string& Key, const FBSSaveValue& Value)
{
	BSSettingsModelDetail::FSetVisitor V{Key, Value};
	Visit(S, V);
	return V.bDone;
}

FBSSaveValue BSSettingsModel::Get(const FBSGameSettings& S, const std::string& Key)
{
	FBSSaveValue Root = FBSSaveValue::Object();
	Write(S, Root);
	const size_t Slash = Key.find('/');
	return Slash == std::string::npos ? FBSSaveValue() : Root[Key.substr(0, Slash)][Key.substr(Slash + 1)];
}

FBSLookScale BSSettingsModel::LookOf(const FBSGameSettings& S)
{
	const double X = S.bInvertX ? -1.0 : 1.0;
	const double Y = S.VerticalLook * (S.bInvertY ? -1.0 : 1.0);
	FBSLookScale Out;
	Out.MouseX = static_cast<float>(S.MouseSensitivity * X);
	Out.MouseY = static_cast<float>(S.MouseSensitivity * Y);
	Out.PadX = static_cast<float>(S.PadSensitivity * X);
	Out.PadY = static_cast<float>(S.PadSensitivity * Y);
	return Out;
}

double BSSettingsModel::EffectiveRenderScale(int32 WindowHeight, double Wanted, bool bNative, int32 MaxLines)
{
	if (bNative)
	{
		return 1.0;
	}
	if (WindowHeight <= MaxLines)
	{
		return Wanted;
	}
	return std::clamp(Wanted * MaxLines / WindowHeight, 0.25, 1.0);
}

std::string BSSettingsModel::LanguageOf(int32 Setting, const std::string& SystemLocale)
{
	if (Setting == 1 || Setting == 2)
	{
		return Setting == 1 ? "fr" : "en";
	}
	const bool bFrench = SystemLocale.size() >= 2 && (SystemLocale[0] == 'f' || SystemLocale[0] == 'F') && (SystemLocale[1] == 'r' || SystemLocale[1] == 'R')
		&& (SystemLocale.size() == 2 || SystemLocale[2] == '_' || SystemLocale[2] == '-');
	return bFrench ? "fr" : "en";
}

// --- Actions ---------------------------------------------------------------------------------------------------------------

const std::vector<FBSInputActionDef>& BSSettingsModel::Actions()
{
	using namespace BSSettingsModelDetail;
	// Dernier champ à false : pas encore porté (choix d'une carte sans quitter le combat)
	static const std::vector<FBSInputActionDef> All = {
		{"move_forward", BS_N("Avancer"), Moving, "W", "Gamepad_LeftStick_Up", {}, false},
		{"move_back", BS_N("Reculer"), Moving, "S", "Gamepad_LeftStick_Down", {}, false},
		{"move_left", BS_N("Gauche"), Moving, "A", "Gamepad_LeftStick_Left", {}, false},
		{"move_right", BS_N("Droite"), Moving, "D", "Gamepad_LeftStick_Right", {}, false},
		{"jump", BS_N("Saut"), Moving, "SpaceBar", "Gamepad_FaceButton_Bottom", {}, false},
		// B en plus de RB : le portage Unreal du dash répondait déjà aux deux
		{"dash", BS_N("Dash"), Moving, "LeftShift", "Gamepad_RightShoulder", {"Gamepad_FaceButton_Right"}, false},
		{"attack", BS_N("Attaque (combo)"), Fight, "LeftMouseButton", "Gamepad_RightTrigger", {}, false},
		{"skill", BS_N("Compétence"), Fight, "RightMouseButton", "Gamepad_LeftTrigger", {}, false},
		{"ultimate", BS_N("Ultime"), Fight, "E", "Gamepad_FaceButton_Top", {}, false},
		{"lock_target", BS_N("Verrouiller une cible"), Fight, "Q", "Gamepad_RightThumbstick", {}, false},
		// À la manette, un coup de stick droit change de cible : pas de touche à prendre
		{"target_prev", BS_N("Cible à gauche"), Fight, "MouseScrollUp", "", {}, false},
		{"target_next", BS_N("Cible à droite"), Fight, "MouseScrollDown", "", {}, false},
		{"sheet", BS_N("Fiche du héros (tenir)"), Screen, "Tab", "Gamepad_Special_Left", {}, false},
		{"interact", BS_N("Interagir"), Screen, "F", "Gamepad_FaceButton_Left", {}, false},
		{"team_signal", BS_N("Signal à l'équipe (coop)"), Screen, "MiddleMouseButton", "Gamepad_DPad_Down", {"G"}, false},
		{"pvp_sends", BS_N("Envois de monstres (PvP)"), Screen, "B", "Gamepad_LeftThumbstick", {}, false},
		{"look_left", BS_N("Caméra gauche"), Camera, "", "Gamepad_RightStick_Left", {}, false},
		{"look_right", BS_N("Caméra droite"), Camera, "", "Gamepad_RightStick_Right", {}, false},
		{"look_up", BS_N("Caméra haut"), Camera, "", "Gamepad_RightStick_Up", {}, false},
		{"look_down", BS_N("Caméra bas"), Camera, "", "Gamepad_RightStick_Down", {}, false},
		{"open_offer", BS_N("Ouvrir les cartes en réserve"), Offers, "C", "Gamepad_LeftShoulder", {"ThumbMouseButton"}, false},
		{"offer_prev", BS_N("Carte précédente"), Offers, "MouseScrollUp", "Gamepad_RightStick_Left", {"Left", "Gamepad_DPad_Left"}, true, false},
		{"offer_next", BS_N("Carte suivante"), Offers, "MouseScrollDown", "Gamepad_RightStick_Right", {"Right", "Gamepad_DPad_Right"}, true, false},
		{"offer_reroll", BS_N("Relancer (maintenir)"), Offers, "R", "Gamepad_DPad_Up", {}, true, false},
	};
	return All;
}

const FBSInputActionDef* BSSettingsModel::FindAction(const std::string& Id)
{
	for (const FBSInputActionDef& A : Actions())
	{
		if (Id == A.Id)
		{
			return &A;
		}
	}
	return nullptr;
}

FBSBindings BSSettingsModel::DefaultBindings()
{
	FBSBindings Out;
	for (const FBSInputActionDef& A : Actions())
	{
		Out.Keys[A.Id] = FBSBindings::FPair{A.Keyboard, A.Gamepad};
	}
	return Out;
}

EBSBindSlot BSSettingsModel::SlotOf(const std::string& Key)
{
	return Key.compare(0, 8, "Gamepad_") == 0 ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard;
}

std::string BSSettingsModel::Canonical(const std::string& Key)
{
	return Key == "RightShift" || Key == "RightControl" || Key == "RightAlt" ? "Left" + Key.substr(5) : Key;
}

bool BSSettingsModel::IsBindable(const std::string& Key)
{
	using namespace BSSettingsModelDetail;
	return !Holds(Reserved, Key) && (IsLetter(Key) || IsFunction(Key) || NameOf(Key) != nullptr);
}

bool BSSettingsModel::CanServe(const std::string& Action, const std::string& Key)
{
	if (Key != "MouseScrollUp" && Key != "MouseScrollDown")
	{
		return true;
	}
	std::string Axis;
	EBSMapKind Kind = EBSMapKind::Button;
	return Action != "sheet" && Action != "offer_reroll" && Action != "interact" && !BSSettingsModelDetail::AxisOf(Action, Axis, Kind);
}

bool BSSettingsModel::StickSideOf(const std::string& Key, std::string& Stick, EBSMapKind& Side)
{
	static const std::pair<const char*, EBSMapKind> Ways[] = {
		{"Up", EBSMapKind::Up}, {"Down", EBSMapKind::Down}, {"Left", EBSMapKind::Left}, {"Right", EBSMapKind::Right}};
	for (const char* Hand : {"Left", "Right"})
	{
		for (const std::pair<const char*, EBSMapKind>& Way : Ways)
		{
			if (Key == std::string("Gamepad_") + Hand + "Stick_" + Way.first)
			{
				Stick = std::string("Gamepad_") + Hand + "2D";
				Side = Way.second;
				return true;
			}
		}
	}
	return false;
}

void BSSettingsModel::StickSide(EBSMapKind From, EBSMapKind To, float& X, float& Y)
{
	const float Pushed = std::max(0.f, From == EBSMapKind::Right ? X : From == EBSMapKind::Left ? -X : From == EBSMapKind::Up ? Y : -Y);
	X = To == EBSMapKind::Right ? Pushed : To == EBSMapKind::Left ? -Pushed : 0.f;
	Y = To == EBSMapKind::Up ? Pushed : To == EBSMapKind::Down ? -Pushed : 0.f;
}

FString BSSettingsModel::LabelOf(const std::string& Key, const FBSKeyLayout& Layout)
{
	if (Key.empty())
	{
		return TEXT("—");
	}
	const BSSettingsModelDetail::FKeyName* const Name = BSSettingsModelDetail::NameOf(Canonical(Key));
	return Name != nullptr ? FString(Name->Label) : BSSaveJson::FromUtf8(Layout.ToShown(Key));
}

bool BSSettingsModel::CanShare(const std::string& A, const std::string& B)
{
	using namespace BSSettingsModelDetail;
	const FBSInputActionDef* const First = FindAction(A);
	const FBSInputActionDef* const Second = FindAction(B);
	return First != nullptr && Second != nullptr
		&& ((First->bOffer && Holds(OfferSuspended, B)) || (Second->bOffer && Holds(OfferSuspended, A)));
}

std::string BSSettingsModel::FindConflict(const FBSBindings& B, const std::string& Action, const std::string& Key)
{
	if (!Key.empty())
	{
		for (const FBSInputActionDef& Other : Actions())
		{
			if (Action != Other.Id && !CanShare(Action, Other.Id) && B.Get(Other.Id, SlotOf(Key)) == Key)
			{
				return Other.Id;
			}
		}
	}
	return std::string();
}

namespace BSSettingsModelDetail
{
	/** Interagir ouvre la forge et achète : il garde toujours une touche. Celle de départ si elle est libre, sinon une voisine. */
	std::string SpareFor(const FBSBindings& B, const std::string& Action)
	{
		const FBSInputActionDef* const Def = Action == "interact" ? BSSettingsModel::FindAction(Action) : nullptr;
		if (Def != nullptr)
		{
			for (const char* Key : {Def->Keyboard, "H", "T", "V", "N", "Y", "U", "G"})
			{
				if (BSSettingsModel::FindConflict(B, Action, Key).empty()) { return Key; }
			}
		}
		return std::string();
	}
}

std::vector<std::string> BSSettingsModel::Assign(FBSBindings& B, const std::string& Action, const std::string& Key)
{
	std::vector<std::string> Swapped;
	const std::string Wanted = Canonical(Key);
	if (FindAction(Action) == nullptr || !IsBindable(Wanted) || !CanServe(Action, Wanted))
	{
		return Swapped;
	}
	const EBSBindSlot Slot = SlotOf(Wanted);
	const std::string Previous = B.Get(Action, Slot);
	if (Previous == Wanted)
	{
		return Swapped;
	}
	B.Keys[Action].Of(Slot) = Wanted;
	// Le stick droit peut servir à la caméra ET aux offres : chaque action qui perd la touche reçoit l'ancienne
	for (std::string Other = FindConflict(B, Action, Wanted); !Other.empty(); Other = FindConflict(B, Action, Wanted))
	{
		B.Keys[Other].Of(Slot).clear();
		if (!Previous.empty() && CanServe(Other, Previous) && FindConflict(B, Other, Previous).empty())
		{
			B.Keys[Other].Of(Slot) = Previous;
		}
		else if (Slot == EBSBindSlot::Keyboard)
		{
			B.Keys[Other].Of(Slot) = BSSettingsModelDetail::SpareFor(B, Other);
		}
		Swapped.push_back(Other);
	}
	return Swapped;
}

std::vector<std::string> BSSettingsModel::LeftWithout(const FBSBindings& B, const std::string& Action, const std::string& Key)
{
	FBSBindings After = B;
	std::vector<std::string> Out;
	const EBSBindSlot Slot = SlotOf(Key);
	for (const std::string& Other : Assign(After, Action, Key))
	{
		const std::vector<std::string> Extras = EffectiveExtras(After, Other);
		const bool bExtra = std::any_of(Extras.begin(), Extras.end(), [Slot](const std::string& Extra) { return SlotOf(Extra) == Slot; });
		if (After.Get(Other, Slot).empty() && !bExtra && FindAction(Other)->bWired)
		{
			Out.push_back(Other);
		}
	}
	return Out;
}

std::vector<std::string> BSSettingsModel::EffectiveExtras(const FBSBindings& B, const std::string& Action)
{
	std::vector<std::string> Out;
	if (const FBSInputActionDef* const Def = FindAction(Action))
	{
		for (const std::string& Key : Def->Extras)
		{
			if (FindConflict(B, Action, Key).empty())
			{
				Out.push_back(Key);
			}
		}
	}
	return Out;
}

std::vector<std::string> BSSettingsModel::MissingKeyboard(const FBSBindings& B)
{
	std::vector<std::string> Out;
	for (const FBSInputActionDef& A : Actions())
	{
		if (A.Keyboard[0] != '\0' && B.Get(A.Id, EBSBindSlot::Keyboard).empty())
		{
			Out.push_back(A.Id);
		}
	}
	return Out;
}

FBSBindings BSSettingsModel::ReadBindings(const FBSSaveValue& Saved)
{
	const FBSBindings Start = DefaultBindings();
	FBSBindings Out = Start;
	for (const EBSBindSlot Slot : {EBSBindSlot::Keyboard, EBSBindSlot::Gamepad})
	{
		const char* const Name = Slot == EBSBindSlot::Gamepad ? "pad" : "kb";
		std::vector<std::string> Chosen;
		for (const FBSInputActionDef& A : Actions())
		{
			const FBSSaveValue& V = Saved[A.Id][Name];
			const std::string Key = Canonical(V.AsText());
			// Sauvegarde d'avant le verrouillage : R3 y était le défaut des envois, pas un choix ; il revient à la cible, partout
			if (std::string("pvp_sends") == A.Id && Key == "Gamepad_RightThumbstick" && !Saved["lock_target"][Name].IsText()) { continue; }
			// Un texte vide est un choix (touche cédée à une autre action) ; une touche absente reprend son défaut
			if (V.IsText() && (Key.empty() || (IsBindable(Key) && CanServe(A.Id, Key) && SlotOf(Key) == Slot)))
			{
				Out.Keys[A.Id].Of(Slot) = Key;
				Chosen.push_back(A.Id);
			}
		}
		for (const FBSInputActionDef& A : Actions())
		{
			// Touche acceptée autrefois, refusée depuis (la molette pour interagir) : l'échange qu'elle avait causé est défait
			const std::string Old = Canonical(Saved[A.Id][Name].AsText());
			const std::string Holder = Old.empty() || !IsBindable(Old) || CanServe(A.Id, Old) ? std::string() : FindConflict(Out, A.Id, Start.Get(A.Id, Slot));
			if (!Holder.empty() && Start.Get(Holder, Slot) == Old && FindConflict(Out, Holder, Old).empty())
			{
				Out.Keys[Holder].Of(Slot) = Old;
			}
		}
		const auto IsChosen = [&Chosen](const std::string& Id) { return std::find(Chosen.begin(), Chosen.end(), Id) != Chosen.end(); };
		for (const FBSInputActionDef& A : Actions())
		{
			const std::string Wanted = Out.Get(A.Id, Slot);
			const std::string Holder = IsChosen(A.Id) ? std::string() : FindConflict(Out, A.Id, Wanted);
			if (Holder.empty())
			{
				continue;
			}
			// Action ajoutée depuis, dont la touche de départ est déjà prise : celle que le joueur a libérée, sinon aucune
			const std::string Freed = Start.Get(Holder, Slot);
			Out.Keys[A.Id].Of(Slot) = !Freed.empty() && CanServe(A.Id, Freed) && FindConflict(Out, A.Id, Freed).empty() ? Freed
				: Slot == EBSBindSlot::Keyboard ? BSSettingsModelDetail::SpareFor(Out, A.Id) : std::string();
		}
		for (const FBSInputActionDef& A : Actions())
		{
			if (!FindConflict(Out, A.Id, Out.Get(A.Id, Slot)).empty())
			{
				// Fichier modifié à la main : deux choix sur la même touche. Tout l'emplacement repart des touches de départ.
				for (const FBSInputActionDef& Each : Actions())
				{
					Out.Keys[Each.Id].Of(Slot) = Start.Get(Each.Id, Slot);
				}
				break;
			}
		}
	}
	return Out;
}

FBSSaveValue BSSettingsModel::WriteBindings(const FBSBindings& B)
{
	FBSSaveValue Out = FBSSaveValue::Object();
	for (const FBSInputActionDef& A : Actions())
	{
		FBSSaveValue& Line = Out.Edit(A.Id);
		Line.Set("kb", B.Get(A.Id, EBSBindSlot::Keyboard));
		Line.Set("pad", B.Get(A.Id, EBSBindSlot::Gamepad));
	}
	return Out;
}

std::vector<FBSMappedKey> BSSettingsModel::Resolve(const FBSBindings& B, const FBSKeyLayout& Layout)
{
	using namespace BSSettingsModelDetail;
	static const char* const Move[4] = {"move_forward", "move_back", "move_left", "move_right"};
	static const char* const Look[4] = {"look_up", "look_down", "look_left", "look_right"};
	std::vector<FBSMappedKey> Out;
	const std::string MoveStick = WholeStick(B, Move);
	const std::string LookStick = WholeStick(B, Look);
	if (!MoveStick.empty()) { Out.push_back(FBSMappedKey{"move", MoveStick, EBSMapKind::Stick}); }
	if (!LookStick.empty()) { Out.push_back(FBSMappedKey{"look", LookStick, EBSMapKind::Stick}); }
	for (const FBSInputActionDef& A : Actions())
	{
		FBSMappedKey Line;
		Line.Action = A.Id;
		std::string Axis;
		if (AxisOf(A.Id, Axis, Line.Kind))
		{
			Line.Action = Axis;
		}
		const bool bWhole = (Axis == "move" && !MoveStick.empty()) || (Axis == "look" && !LookStick.empty());
		std::vector<std::string> Keys = EffectiveExtras(B, A.Id);
		Keys.push_back(B.Get(A.Id, EBSBindSlot::Keyboard));
		if (!bWhole)
		{
			Keys.push_back(B.Get(A.Id, EBSBindSlot::Gamepad));
		}
		for (const std::string& Key : Keys)
		{
			if (Key.empty())
			{
				continue;
			}
			Line.Key = Layout.ToShown(Key);
			Out.push_back(Line);
			if (Key == "LeftShift" || Key == "LeftControl" || Key == "LeftAlt")
			{
				Line.Key = "Right" + Key.substr(4);
				Out.push_back(Line);
			}
		}
	}
	return Out;
}

std::vector<std::string> BSSettingsModel::ShopKeys(int32 Slot)
{
	// Rangée des chiffres en AZERTY : sans Maj, ses touches sont & é "
	static const std::vector<std::string> All[3] = {
		{"One", "Ampersand", "NumPadOne", "Left", "Gamepad_DPad_Left"},
		{"Two", "E_AccentAigu", "NumPadTwo", "Up", "Gamepad_DPad_Up"},
		{"Three", "Quote", "NumPadThree", "Right", "Gamepad_DPad_Right"}};
	return Slot >= 0 && Slot < 3 ? All[Slot] : std::vector<std::string>();
}

std::vector<std::string> BSSettingsModel::PauseKeys() { return {"Escape", "P", "Gamepad_Special_Right"}; }

std::string BSSettingsModel::TwinOf(const std::string& Key)
{
	static const char* const Pairs[3][2] = {{"One", "Ampersand"}, {"Two", "E_AccentAigu"}, {"Three", "Quote"}};
	for (const char* const (&Pair)[2] : Pairs)
	{
		if (Key == Pair[0]) { return Pair[1]; }
		if (Key == Pair[1]) { return Pair[0]; }
	}
	return std::string();
}

std::vector<std::string> BSSettingsModel::FreeKeys(const std::vector<std::string>& Fixed, const std::vector<FBSMappedKey>& Mapped)
{
	std::vector<std::string> Out;
	for (const std::string& Key : Fixed)
	{
		const std::string Twin = TwinOf(Key);
		const bool bTaken = std::any_of(Mapped.begin(), Mapped.end(), [&Key, &Twin](const FBSMappedKey& Line)
		{
			const FBSInputActionDef* const Def = FindAction(Line.Action);
			// Les touches d'une offre ne servent qu'écran des cartes ouvert : l'étal est alors fermé
			return (Line.Key == Key || Line.Key == Twin) && (Def == nullptr || (Def->bWired && !Def->bOffer));
		});
		if (!bTaken)
		{
			Out.push_back(Key);
		}
	}
	return Out;
}

std::string BSSettingsModel::BestKey(const std::vector<std::string>& Shown, EBSBindSlot Slot)
{
	std::string First;
	for (const std::string& Key : Shown)
	{
		if (SlotOf(Key) != Slot)
		{
			continue;
		}
		for (const char* Digit : {"One", "Two", "Three"})
		{
			if (Key == Digit || TwinOf(Key) == Digit)
			{
				return Digit;
			}
		}
		if (First.empty())
		{
			First = Key;
		}
	}
	return First;
}
