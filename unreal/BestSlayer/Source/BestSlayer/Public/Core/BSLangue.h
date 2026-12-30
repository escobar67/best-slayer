#pragma once

#include "CoreMinimal.h"

#include <initializer_list>

#ifdef BS_CLOUD_TESTS
#include <map>
#include <string>
#endif

/**
 * Langue du jeu, SANS moteur : une table par langue, lue dans les .po (assets/i18n, puis Data/reglages/i18n par-dessus).
 *
 * Deux sortes de clés dans la même table :
 *  - clé à points (« pause.resume ») : FBSMenuTexts::Get ou BSLangue::Key ;
 *  - la phrase française elle-même : BS_TR("Prépare-toi") pour un texte écrit dans le code, BSLangue::Tr(Def.Name) pour un
 *    texte venu d'un JSON. En français, rien n'est cherché : la phrase est rendue telle quelle.
 *
 * Phrase à trous : BSLangue::Fill(BS_TR("Vague %s sur %s"), {A, B}). « %2$s » prend le 2e mot, « %S » l'écrit en capitales.
 * Texte qui voyage (réseau) ou qui attend : BSLangue::Pack(BS_N("Vague %s"), {A}), lu par BSLangue::Show chez celui qui
 * l'affiche. Chacun lit donc sa langue. Mode d'emploi : Data/reglages/i18n/README.md.
 */
enum class EBSLangue : uint8 { Fr, En, Essai };

namespace BSLangue
{
	struct FEntry
	{
		uint64 Hash = 0;
		FString Text;
	};

	struct FState
	{
		EBSLangue Now = EBSLangue::Fr;
		/** Monte à chaque changement : un texte gardé se relit quand elle bouge. */
		int32 Revision = 1;
		/** Vrai dès que le jeu a lu ses langues : les phrases qui voyagent partent avec leurs morceaux. */
		bool bPacks = false;
		/** Recherches faites depuis le lancement (tests : aucune pendant qu'un écran posé se redessine). */
		int32 Lookups = 0;
		bool bNoteMissing = false;
		TArray<FString> Missing;
		TArray<FEntry> English;
	};

	inline FState& State()
	{
		static FState Kept;
		return Kept;
	}

	inline bool IsFrench() { return State().Now == EBSLangue::Fr; }
	inline bool IsEnglish() { return State().Now == EBSLangue::En; }
	inline int32 Revision() { return State().Revision; }

	inline void Set(EBSLangue Wanted)
	{
		FState& S = State();
		if (S.Now == Wanted) { return; }
		S.Now = Wanted;
		++S.Revision;
	}

	/** Empreinte d'une phrase ; apostrophes droites et courbes, espaces simples et insécables se valent. */
	inline uint64 HashOf(const TCHAR* P)
	{
		uint64 H = 14695981039346656037ull;
		for (; *P != 0; ++P)
		{
			uint32 C = static_cast<uint32>(*P);
			if constexpr (sizeof(TCHAR) == 1)
			{
				C &= 0xFFu;
				if (C == 0xE2u && (static_cast<uint32>(P[1]) & 0xFFu) == 0x80u && (static_cast<uint32>(P[2]) & 0xFFu) == 0x99u) { C = 0x27u; P += 2; }
				else if (C == 0xC2u && (static_cast<uint32>(P[1]) & 0xFFu) == 0xA0u) { C = 0x20u; ++P; }
			}
			else if (C == 0x2019u) { C = 0x27u; }
			else if (C == 0x00A0u) { C = 0x20u; }
			H = (H ^ static_cast<uint64>(C)) * 1099511628211ull;
		}
		return H;
	}

	/** Texte entre le premier et le dernier guillemet de [Start, End), échappements compris. */
	inline FString Quoted(const FString& All, int32 Start, int32 End)
	{
		const TCHAR* P = *All;
		int32 A = Start;
		while (A < End && P[A] != '"') { ++A; }
		int32 B = End - 1;
		while (B > A && P[B] != '"') { --B; }
		FString Out;
		int32 Run = A + 1;
		for (int32 I = A + 1; I < B; ++I)
		{
			if (P[I] != '\\' || I + 1 >= B) { continue; }
			Out = Out + All.Mid(Run, I - Run);
			Out = Out + (P[I + 1] == 'n' ? FString(TEXT("\n")) : All.Mid(I + 1, 1));
			Run = I + 2;
			++I;
		}
		return Run < B ? Out + All.Mid(Run, B - Run) : Out;
	}

	/** Chaque entrée remplie d'un .po, dans l'ordre : Keep(msgid, msgstr). */
	template <typename TKeep>
	void ReadPo(const FString& PoText, TKeep&& Keep)
	{
		const TCHAR* P = *PoText;
		const int32 N = PoText.Len();
		const auto LineStarts = [P](int32 At, int32 End, const TCHAR* Word)
		{
			for (; *Word != 0; ++Word, ++At)
			{
				if (At >= End || P[At] != *Word) { return false; }
			}
			return true;
		};
		FString Id;
		FString Value;
		int32 Mode = 0; // 1 : msgid en cours, 2 : msgstr en cours
		int32 Start = 0;
		for (int32 I = 0; I <= N; ++I)
		{
			if (I < N && P[I] != '\n') { continue; }
			if (LineStarts(Start, I, TEXT("msgid ")))
			{
				if (Mode == 2 && !Value.IsEmpty() && !Id.IsEmpty()) { Keep(Id, Value); }
				Id = Quoted(PoText, Start, I);
				Value = FString();
				Mode = 1;
			}
			else if (LineStarts(Start, I, TEXT("msgstr ")))
			{
				Value = Quoted(PoText, Start, I);
				Mode = 2;
			}
			else if (LineStarts(Start, I, TEXT("\"")))
			{
				if (Mode == 1) { Id = Id + Quoted(PoText, Start, I); }
				else if (Mode == 2) { Value = Value + Quoted(PoText, Start, I); }
			}
			Start = I + 1;
		}
		if (Mode == 2 && !Value.IsEmpty() && !Id.IsEmpty()) { Keep(Id, Value); }
	}

	/** Lit une table anglaise ; une phrase déjà connue est remplacée. Les fichiers se posent donc l'un sur l'autre. */
	inline int32 LoadEnglish(const FString& PoText)
	{
		TArray<FEntry> All = State().English;
		ReadPo(PoText, [&All](const FString& Id, const FString& Value) { All.Add(FEntry{HashOf(*Id), Value.Replace(TEXT("'"), TEXT("’"))}); });
		TArray<int32> Order;
		for (int32 I = 0; I < All.Num(); ++I) { Order.Add(I); }
		Order.Sort([&All](int32 A, int32 B) { return All[A].Hash != All[B].Hash ? All[A].Hash < All[B].Hash : A < B; });
		TArray<FEntry>& Out = State().English;
		Out.Reset();
		for (const int32 I : Order)
		{
			if (Out.Num() > 0 && Out.Last().Hash == All[I].Hash) { Out.Last() = All[I]; }
			else { Out.Add(All[I]); }
		}
		++State().Revision;
		return Out.Num();
	}

	/**
	 * Vrai si l'espace en At ne doit pas couper une ligne : avant « ; : ! ? % » », après « « », entre un nombre et son unité.
	 * Les phrases gardent ainsi une espace ordinaire, et aucune ligne ne commence par un signe.
	 */
	inline bool IsGlue(const FString& Text, int32 At)
	{
		const TCHAR* P = *Text;
		const int32 N = Text.Len();
		if (At <= 0 || At + 1 >= N) { return false; }
		const auto Is = [P](int32 I, int32 Code) // guillemets : un caractère sur le PC, deux octets au cloud
		{
			const int32 C = static_cast<int32>(P[I]) & (sizeof(TCHAR) == 1 ? 0xFF : 0xFFFF);
			return C == Code && (sizeof(TCHAR) > 1 || (I > 0 && (static_cast<int32>(P[I - 1]) & 0xFF) == 0xC2));
		};
		const TCHAR Next = P[At + 1];
		if (Next == ';' || Next == ':' || Next == '!' || Next == '?' || Next == '%') { return true; }
		if (Is(At - 1, 0xAB) || Is(At + 1, 0xBB) || (sizeof(TCHAR) == 1 && At + 2 < N && Is(At + 2, 0xBB))) { return true; }
		if (P[At - 1] < '0' || P[At - 1] > '9') { return false; }
		const int32 After = At + ((Next == 's' || Next == 'm') ? 2 : (Next == 'P' && P[At + 2] == 'V') || (Next == 'X' && P[At + 2] == 'P') || (Next == 'H' && P[At + 2] == 'P') ? 3 : 0);
		return After > At && (After >= N || P[After] == ' ' || P[After] == '.' || P[After] == ',' || P[After] == ')' || P[After] == ':');
	}

	/** Mots d'une phrase, un signe ou une unité restant avec le mot d'avant. */
	inline TArray<FString> Chunks(const FString& Text)
	{
		TArray<FString> Out;
		const TCHAR* P = *Text;
		const int32 N = Text.Len();
		int32 Start = 0;
		for (int32 I = 0; I <= N; ++I)
		{
			if (I < N && ((P[I] != ' ' && P[I] != '\n' && P[I] != '\t' && P[I] != '\r') || (P[I] == ' ' && IsGlue(Text, I)))) { continue; }
			if (I > Start) { Out.Add(Text.Mid(Start, I - Start)); }
			Start = I + 1;
		}
		return Out;
	}

	/** Traduction anglaise d'une phrase ou d'une clé ; nullptr si elle manque. */
	inline const FString* Find(const TCHAR* Id)
	{
		FState& S = State();
		++S.Lookups;
		const uint64 Hash = HashOf(Id);
		int32 Lo = 0;
		int32 Hi = S.English.Num() - 1;
		while (Lo <= Hi)
		{
			const int32 Mid = (Lo + Hi) / 2;
			const uint64 At = S.English[Mid].Hash;
			if (At == Hash) { return &S.English[Mid].Text; }
			if (At < Hash) { Lo = Mid + 1; }
			else { Hi = Mid - 1; }
		}
		return nullptr;
	}

	/** Vrai si le texte porte au moins deux lettres de suite : « 12 », « B », « → » se lisent dans toutes les langues. */
	inline bool HasWords(const TCHAR* P)
	{
		int32 Run = 0;
		for (; *P != 0; ++P)
		{
			const uint32 C = static_cast<uint32>(*P);
			Run = (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') ? Run + 1 : 0;
			if (Run >= 2) { return true; }
		}
		return false;
	}

	inline void NoteMissing(const FString& French)
	{
		FState& S = State();
		if (!S.bNoteMissing || !HasWords(*French) || S.Missing.Contains(French)) { return; }
		for (const FEntry& Known : S.English) { if (Known.Text == French) { return; } } // déjà en anglais, relu une deuxième fois
		S.Missing.Add(French);
	}

	/** Le texte français dans la langue du joueur ; lui-même s'il n'est pas traduit. Ne copie rien. */
	inline const FString& Tr(const FString& French)
	{
		if (IsFrench() || French.IsEmpty()) { return French; }
#ifdef BS_CLOUD_TESTS
		if (State().Now == EBSLangue::Essai)
		{
			// Langue d'essai : chaque mot passé par la table porte sa marque, même après un retour à la ligne ; un texte en dur se trahit donc à l'écran
			static std::map<std::string, FString> Marked;
			if (!HasWords(*French) || French.StartsWith(TEXT("‹"))) { return French; }
			FString& Kept = Marked[*French];
			if (Kept.IsEmpty()) { Kept = FString(TEXT("‹")) + French.Replace(TEXT(" "), TEXT(" ‹")) + FString(TEXT("›")); }
			return Kept;
		}
#endif
		if (const FString* Found = Find(*French)) { return *Found; }
		NoteMissing(French);
		return French;
	}
	/** Nom propre, licence, auteur : traduit si la table le connaît, sinon laissé tel quel, sans le noter comme un oubli. */
	inline FString TrName(const FString& Name)
	{
		const bool bNoted = State().bNoteMissing;
		State().bNoteMissing = false;
		const FString Out = Tr(Name);
		State().bNoteMissing = bNoted;
		return Out;
	}
	inline FString Tr(FString&& French) { return FString(Tr(static_cast<const FString&>(French))); }

	/** Texte d'une clé à points hors des menus, ou Default. En français, seul Default compte. */
	inline FString Key(const TCHAR* Id, const FString& Default)
	{
		const FString* Found = IsFrench() ? nullptr : Find(Id);
		return Found != nullptr ? *Found : Tr(Default);
	}

	/** Capitales, accents compris (« Le Contremaître » → « LE CONTREMAÎTRE »), apostrophe courbe. */
	inline FString Upper(const FString& Text)
	{
#ifdef BS_CLOUD_TESTS
		// Cloud : octets UTF-8 ; les lettres accentuées latines (C3 A0..BE) passent en capitales (C3 80..9E)
		FString Out;
		bool bAccent = false;
		for (const TCHAR* P = *Text; *P != 0; ++P)
		{
			const unsigned char C = static_cast<unsigned char>(*P);
			TCHAR Up[2] = {*P, 0};
			if (bAccent && C >= 0xA0 && C <= 0xBE && C != 0xB7) { Up[0] = static_cast<TCHAR>(C - 0x20); }
			else if (C >= 'a' && C <= 'z') { Up[0] = static_cast<TCHAR>(C - 32); }
			bAccent = C == 0xC3;
			Out = Out + (C == 0x27 ? FString(TEXT("’")) : FString(Up));
		}
		return Out;
#else
		// FString::ToUpper ne change que les lettres sans accent sur certaines plateformes : les accents français à la main
		FString Out = Text.ToUpper();
		for (int32 I = 0; I < Out.Len(); ++I)
		{
			const int32 C = static_cast<int32>(Out[I]);
			if (C == 0x27) { Out[I] = static_cast<TCHAR>(0x2019); } // apostrophe typographique, comme les noms écrits à la main
			else if (C >= 0x00E0 && C <= 0x00FE && C != 0x00F7) { Out[I] = static_cast<TCHAR>(C - 0x20); }
			else if (C == 0x0153) { Out[I] = static_cast<TCHAR>(0x0152); }
		}
		return Out;
#endif
	}

	/**
	 * Remplit les trous d'une phrase déjà traduite : « %s », « %d », « %.1f » dans l'ordre, « %2$s » par son rang, « %S » en
	 * capitales, « %% » pour un pour-cent.
	 */
	inline FString Fill(const FString& Template, const TArray<FString>& Args)
	{
		const TCHAR* P = *Template;
		const int32 N = Template.Len();
		FString Out;
		int32 Run = 0;
		int32 Next = 0;
		for (int32 I = 0; I < N; ++I)
		{
			if (P[I] != '%' || I + 1 >= N) { continue; }
			if (P[I + 1] == '%')
			{
				Out = Out + Template.Mid(Run, I + 1 - Run);
				Run = I + 2;
				++I;
				continue;
			}
			int32 J = I + 1;
			int32 Rank = 0;
			while (J < N && (P[J] == '.' || (P[J] >= '0' && P[J] <= '9')))
			{
				Rank = P[J] == '.' ? 0 : Rank * 10 + static_cast<int32>(P[J] - '0');
				++J;
			}
			int32 At = Next;
			if (J < N && P[J] == '$') { At = Rank - 1; ++J; }
			if (J < N && (P[J] == 'd' || P[J] == 's' || P[J] == 'f' || P[J] == 'S'))
			{
				Out = Out + Template.Mid(Run, I - Run);
				if (Args.IsValidIndex(At)) { Out = Out + (P[J] == 'S' ? Upper(Args[At]) : Args[At]); }
				Next = At + 1;
				Run = J + 1;
				I = J;
			}
		}
		return Run < N ? Out + Template.Mid(Run, N - Run) : Out;
	}

	/** Singulier ou pluriel : le français compte 0 au singulier, l'anglais au pluriel. */
	inline bool IsOne(int32 Count) { return IsFrench() ? Count < 2 : Count == 1; }
	inline const FString& Plural(int32 Count, const FString& One, const FString& Many) { return IsOne(Count) ? One : Many; }
	/** « 3 cartes » : la bonne forme, remplie de son nombre. */
	inline FString Counted(int32 Count, const FString& One, const FString& Many) { return Fill(Plural(Count, One, Many), {FString::FromInt(Count)}); }

	/** Unité pour-cent collée au nombre en anglais, à une espace en français. */
	inline const TCHAR* PercentSign() { return IsFrench() ? TEXT(" %") : TEXT("%"); }
	/** « 42 % » en français (espace insécable), « 42% » en anglais. */
	inline FString Percent(const FString& Digits) { return Digits + FString(IsFrench() ? TEXT("\u00A0%") : TEXT("%")); }
	inline FString Percent(int32 Value) { return Percent(FString::FromInt(Value)); }
	inline const TCHAR* Comma() { return IsFrench() ? TEXT(",") : TEXT("."); }
	inline const TCHAR* Thousands() { return IsFrench() ? TEXT("\u00A0") : TEXT(","); }

	/** Séparateur des morceaux d'une phrase qui voyage, marque d'un morceau à ne pas traduire (nom d'un joueur), phrase dans une phrase. */
	inline const TCHAR* Break() { return TEXT("\x1f"); }
	inline const TCHAR* Raw() { return TEXT("\x1e"); }
	inline const TCHAR* Open() { return TEXT("\x1c"); }
	inline const TCHAR* Shut() { return TEXT("\x1d"); }
	/** Un nom de joueur dans Pack : « Coffre » reste « Coffre ». */
	inline FString Verbatim(const FString& Name) { return State().bPacks ? FString(Raw()) + Name : Name; }

	/** Langue du PC : celle des menus de Windows (« en-US »), sinon son format régional (« fr-FR » sur un Windows anglais en France). */
	inline const FString& OfPc(const FString& Menus, const FString& Format) { return Menus.IsEmpty() ? Format : Menus; }

	/** Un entier d'un HUD (« 1 250 », « 1,250 ») dans la langue du joueur : les derniers sont gardés, ni recherche ni remplissage à l'image suivante. */
	inline const FString& Whole(int32 Value)
	{
		struct FKept
		{
			FString Text;
			int32 Value = 0;
			int32 Seen = 0;
		};
		static FKept Last[16];
		static int32 Next = 0;
		for (const FKept& One : Last)
		{
			if (One.Seen == Revision() && One.Value == Value) { return One.Text; }
		}
		FKept& Mine = Last[Next];
		Next = (Next + 1) % 16;
		const FString Digits = FString::FromInt(Value < 0 ? -Value : Value);
		Mine.Text = Value < 0 ? FString(TEXT("−")) : FString();
		for (int32 I = 0; I < Digits.Len(); ++I)
		{
			if (I > 0 && (Digits.Len() - I) % 3 == 0) { Mine.Text = Mine.Text + FString(Thousands()); }
			Mine.Text = Mine.Text + Digits.Mid(I, 1);
		}
		Mine.Value = Value;
		Mine.Seen = Revision();
		return Mine.Text;
	}

	/** Un nombre écrit à la française (« 1 250 », « 0,85 ») dans la langue du joueur ; tout autre texte reste tel quel. */
	inline FString Figure(const FString& Text)
	{
		if (IsFrench()) { return Text; }
		bool bDigit = false;
		FString Rest;
		for (const TCHAR* P = *Text; *P != 0; ++P)
		{
			const TCHAR C[2] = {*P, 0};
			bDigit = bDigit || (*P >= '0' && *P <= '9');
			if ((*P >= 'a' && *P <= 'z') || (*P >= 'A' && *P <= 'Z')) { return Text; }
			Rest = Rest + (*P == ',' ? FString(TEXT(".")) : FString(C));
		}
		return bDigit ? Rest.Replace(TEXT("\u00A0"), TEXT(",")) : Text;
	}

	/** Lit un texte français, simple ou de Pack, dans la langue du joueur. */
	inline FString Show(const FString& Text)
	{
		const TCHAR* P = *Text;
		const TCHAR Cut = Break()[0];
		const TCHAR In = Open()[0];
		const TCHAR Out = Shut()[0];
		const int32 N = Text.Len();
		int32 First = 0;
		while (First < N && P[First] != Cut) { ++First; }
		if (N > 0 && P[0] == Raw()[0]) { return Text.Mid(1, N - 1); }
		if (First == N) { return FString(Tr(Text)); }
		TArray<FString> Args;
		for (int32 I = First; I < N;)
		{
			int32 J = I + 1;
			int32 Depth = 0;
			for (; J < N && (Depth > 0 || P[J] != Cut); ++J) { Depth += P[J] == In ? 1 : (P[J] == Out ? -1 : 0); }
			const bool bInner = J - I > 2 && P[I + 1] == In && P[J - 1] == Out;
			// Un texte reçu du réseau et mal fermé se lit tel quel : l'appel suivant porte toujours sur un texte plus court
			Args.Add(Figure(Show(bInner ? Text.Mid(I + 2, J - I - 3) : Text.Mid(I + 1, J - I - 1))));
			I = J;
		}
		return Fill(Tr(Text.Mid(0, First)), Args);
	}

	/** Une ligne de bonus composée par le catalogue (« +12 % vitesse d'attaque », « ×1,5 dégâts ») : le nombre, puis son libellé. */
	inline FString ShowBonus(const FString& Line)
	{
		const TCHAR* P = *Line;
		const int32 N = Line.Len();
		int32 At = 0;
		// Tout ce qui précède la première lettre : signe, nombre, pour-cent, espaces
		while (At < N && !((P[At] >= 'a' && P[At] <= 'z') || (P[At] >= 'A' && P[At] <= 'Z'))) { ++At; }
		while (At > 0 && P[At - 1] != ' ') { --At; }
		if (At == 0 || Find(*Line) != nullptr) { return Show(Line); }
		FString Head = Line.Mid(0, At - 1);
		if (IsEnglish()) { Head = Head.Replace(TEXT(" %"), TEXT("%")).Replace(TEXT(","), TEXT(".")); }
		return Head + FString(TEXT(" ")) + Show(Line.Mid(At, N - At));
	}

	/** Description d'objet : entière si elle est dans la table, sinon ligne à ligne. */
	inline FString ShowLines(const FString& Text)
	{
		if (IsFrench() || Find(*Text) != nullptr) { return Show(Text); }
		FString Out;
		const TCHAR* P = *Text;
		const int32 N = Text.Len();
		int32 From = 0;
		for (int32 I = 0; I <= N; ++I)
		{
			if (I < N && P[I] != '\n') { continue; }
			Out = Out + ShowBonus(Text.Mid(From, I - From)) + (I < N ? FString(TEXT("\n")) : FString());
			From = I + 1;
		}
		return Out;
	}

	/** Égalité à la lettre près : « == » d'Unreal confond « FAILLE » et « Faille ». */
	inline bool SameText(const TCHAR* A, const TCHAR* B)
	{
		while (*A != 0 && *A == *B) { ++A; ++B; }
		return *A == *B;
	}

	/** Les derniers rendus d'une fonction, gardés tant que la langue ne change pas : ni recherche ni remplissage à l'image suivante. */
	template <typename TRender>
	inline const FString& RenderKept(const FString& Text, TRender Render)
	{
		struct FKept
		{
			FString From;
			FString To;
			int32 Seen = 0;
		};
		constexpr int32 Room = 32;
		static FKept Last[Room];
		static int32 Next = 0;
		for (const FKept& One : Last)
		{
			if (One.Seen == Revision() && One.From.Len() == Text.Len() && SameText(*One.From, *Text)) { return One.To; }
		}
		FKept& Mine = Last[Next];
		Next = (Next + 1) % Room;
		Mine.To = Render(Text);
		Mine.From = Text;
		Mine.Seen = Revision();
		return Mine.To;
	}
	/** Show pour un texte redessiné à chaque image. */
	inline const FString& ShowKept(const FString& Text) { return RenderKept(Text, [](const FString& In) { return Show(In); }); }
	/** ShowLines pour une description redessinée à chaque image. */
	inline const FString& ShowLinesKept(const FString& Text) { return RenderKept(Text, [](const FString& In) { return ShowLines(In); }); }

	/**
	 * Phrase française qui voyage avec ses morceaux ; Show la rend. Sans langues lues (tests comparés au jeu Godot), la
	 * phrase est déjà remplie, en français.
	 */
	inline FString Pack(const TCHAR* French, const TArray<FString>& Args)
	{
		if (!State().bPacks) { return Fill(FString(French), Args); }
		FString Out(French);
		for (const FString& One : Args)
		{
			const bool bPhrase = One.Contains(Break()) && !One.StartsWith(Raw());
			Out = Out + FString(Break()) + (bPhrase ? FString(Open()) + One + FString(Shut()) : One);
		}
		return Out;
	}

	/** Morceau d'une phrase à trous : un texte ou un nombre entier. */
	struct FWord
	{
		FString Text;
		FWord(const FString& In) : Text(In) {}
		FWord(const TCHAR* In) : Text(In) {}
		FWord(int32 In) : Text(FString::FromInt(In)) {}
	};
	inline TArray<FString> Words(std::initializer_list<FWord> Args)
	{
		TArray<FString> Out;
		for (const FWord& One : Args) { Out.Add(One.Text); }
		return Out;
	}

	/** Phrase écrite dans le code, gardée dans la langue du moment : ni recherche ni copie tant que la langue ne change pas. */
	class FPhrase
	{
	public:
		/** « mot|phrase » : même phrase française, traductions différentes ; le mot d'avant la barre ne s'affiche jamais. */
		explicit FPhrase(const TCHAR* InFrench) : French(InFrench)
		{
			int32 Bar = 0;
			while (InFrench[Bar] != 0 && InFrench[Bar] != '|') { ++Bar; }
			if (InFrench[Bar] == '|')
			{
				Id = French;
				French = Id.Mid(Bar + 1, Id.Len() - Bar - 1);
			}
		}
		const FString& Get() const
		{
			if (Seen != Revision())
			{
				const FString* Own = Id.IsEmpty() || !IsEnglish() ? nullptr : Find(*Id);
				if (Own == nullptr && IsEnglish() && !Id.IsEmpty()) { NoteMissing(Id); }
				Shown = Own != nullptr ? *Own : Tr(French);
				Seen = Revision();
			}
			return Shown;
		}

	private:
		FString French;
		/** Clé entière quand la phrase a un mot de contexte. */
		FString Id;
		mutable FString Shown;
		mutable int32 Seen = 0;
	};
}

/** Phrase à nombres redessinée à chaque image : refaite seulement quand un nombre ou la langue change. */
namespace BSLangue
{
	class FLive
	{
	public:
		const FString& Get(const FString& Phrase, int32 InA, int32 InB = 0)
		{
			if (Seen != Revision() || A != InA || B != InB || From != &Phrase)
			{
				Shown = Fill(Phrase, {FString::FromInt(InA), FString::FromInt(InB)});
				Seen = Revision();
				A = InA;
				B = InB;
				From = &Phrase;
			}
			return Shown;
		}

	private:
		FString Shown;
		const FString* From = nullptr;
		int32 Seen = 0;
		int32 A = 0;
		int32 B = 0;
	};
}

/** Phrase française écrite dans le code, rendue dans la langue du joueur (const FString&). */
#define BS_TR(Phrase) ([]() -> const FString& { static const BSLangue::FPhrase PhraseOnce(TEXT(Phrase)); return PhraseOnce.Get(); }())
/** Phrase à trous : BS_SAY("Vague %d sur %d", A, B). Les morceaux sont des FString (déjà traduits) ou des entiers. */
#define BS_SAY(Phrase, ...) BSLangue::Fill(BS_TR(Phrase), BSLangue::Words({__VA_ARGS__}))
/** Comme BS_SAY, pour un ou deux entiers dans un HUD : BS_LIVE("Série %d", N) ne refait la phrase que si N change. */
#define BS_LIVE(Phrase, ...) ([](auto... In) -> const FString& { static BSLangue::FLive LiveOnce; return LiveOnce.Get(BS_TR(Phrase), In...); }(__VA_ARGS__))
/** Nombre accordé : BS_COUNT(N, "%d carte", "%d cartes"). */
#define BS_COUNT(Count, One, Many) BSLangue::Counted(Count, BS_TR(One), BS_TR(Many))
/** Phrase qui voyage (réseau) ou qui attend, en français avec ses morceaux ; BSLangue::Show la rend chez celui qui la lit. */
#define BS_PACK(Phrase, ...) BSLangue::Pack(TEXT(Phrase), BSLangue::Words({__VA_ARGS__}))
/** Phrase à traduire plus tard (tableau, message réseau, Pack) : reste en français ici, lue par BSLangue::Tr ou Show. */
#define BS_N(Phrase) TEXT(Phrase)
