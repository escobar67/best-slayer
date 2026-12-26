#pragma once

// Garde-fou des textes (cloud). Chaque surface d'essai remet ici ce qu'elle a dessiné (Judge, dans son destructeur).
// Après les tests en français, ceux qui ont dessiné sont rejoués en anglais, puis en langue d'essai :
//  - anglais : rien de coupé, rien hors de l'écran, rien en français, aucune phrase sans traduction ;
//  - langue d'essai (‹ › autour de tout texte traduit) : ce qui s'affiche sans ces marques est écrit en dur.
// BS_SAMPLE("…") : texte inventé pour un test (carte, pseudo) : pas jugé. BS_SAMPLE("…", "…") lui donne un anglais pour les aperçus.

#ifdef BS_CLOUD_TESTS

#include "BSMenuFixture.h"
#include "BSTestMacros.h"
#include "Core/BSLangue.h"
#include <cctype>
#include <cstdio>
#include <map>
#include <set>
#include <string>

namespace BSLangueProbe
{
	/** Une langue le temps d'un bloc, puis retour au français. */
	struct FTongue
	{
		explicit FTongue(EBSLangue Wanted)
		{
			if (BSLangue::State().English.Num() == 0) { BSLangue::LoadEnglish(FString(BSMenuFixture::PoEn())); }
			BSLangue::State().Missing.Reset();
			BSLangue::State().bNoteMissing = true;
			BSLangue::State().bPacks = true; // comme en jeu : les phrases gardées se relisent dans la nouvelle langue
			BSLangue::Set(Wanted);
		}
		~FTongue()
		{
			BSLangue::Set(EBSLangue::Fr);
			BSLangue::State().bNoteMissing = false;
			BSLangue::State().bPacks = false;
		}
		FTongue(const FTongue&) = delete;
		FTongue& operator=(const FTongue&) = delete;
	};

	/** Textes inventés par les tests, du plus long au plus court. */
	struct FLonger { bool operator()(const std::string& A, const std::string& B) const { return A.size() != B.size() ? A.size() > B.size() : A < B; } };
	inline std::set<std::string, FLonger>& Samples() { static std::set<std::string, FLonger> S; return S; }
	/** Espaces insécables et ordinaires confondues. */
	inline std::string Plain(std::string S)
	{
		for (size_t At = S.find("\u00A0"); At != std::string::npos; At = S.find("\u00A0")) { S.replace(At, 2, " "); }
		return S;
	}
	inline FString Sample(const char* French, const char* English = nullptr)
	{
		const char* Text = BSLangue::IsEnglish() && English != nullptr ? English : French;
		std::string Shown = Plain(Text);
		for (size_t At = Shown.find('\''); At != std::string::npos; At = Shown.find('\'')) { Shown.replace(At, 1, "’"); }
		Samples().insert(Plain(Text));
		Samples().insert(Shown);
		Samples().insert(*BSLangue::Upper(FString(Text)));
		return FString(Text);
	}

	/** Défauts trouvés, chacun une fois, avec le test où il est apparu. */
	inline std::map<std::string, std::string>& Defects() { static std::map<std::string, std::string> D; return D; }
	inline void Note(const char* Kind, const std::string& Text) { Defects().emplace(std::string(Kind) + " : " + Text, BSCloud::Current()); }

	/** Le texte sans ce qui n'est pas à traduire : données des tests, noms propres. */
	inline std::string Judged(const FString& Text)
	{
		std::string S = Plain(*Text);
		const auto Drop = [&S](const std::string& Part)
		{
			for (size_t At = S.find(Part); At != std::string::npos; At = S.find(Part)) { S.erase(At, Part.size()); }
		};
		// Un texte d'essai entier, ou l'une de ses lignes
		const auto DropSamples = [&S, &Drop]()
		{
			for (const std::string& Known : Samples())
			{
				if (S.size() > 1 && Known.find(S) != std::string::npos) { S.clear(); return; }
				Drop(Known);
			}
		};
		DropSamples();
		// Codes de salon (« NASB-MAZE », « QE42-DX ») : les mêmes signes dans toutes les langues
		{
			const auto Sign = [&S](size_t I) { return I < S.size() && ((S[I] >= 'A' && S[I] <= 'Z') || (S[I] >= '0' && S[I] <= '9')); };
			for (size_t Dash = S.find('-'); Dash != std::string::npos; Dash = S.find('-', Dash + 1))
			{
				size_t To = Dash + 1;
				while (Sign(To)) { ++To; }
				if (Dash < 4 || !Sign(Dash - 1) || !Sign(Dash - 2) || !Sign(Dash - 3) || !Sign(Dash - 4) || (Dash > 4 && Sign(Dash - 5)) || To - Dash > 5) { continue; }
				S.erase(Dash - 4, To - Dash + 4);
				Dash -= 4;
				if (Dash >= S.size()) { break; }
			}
		}
		for (const char* Name : {"{vague}", "{boss}", "{tueur}", "{Tueur}", "Sévère", "SÉVÈRE", "Brèche", "BRÈCHE", "Français", "FRANÇAIS", "Demain-9", "DEMAIN-9"}) { Drop(Name); }
		// Numéro ajouté à un texte d'essai (« Lame de renfort 12 »)
		while (!S.empty() && (std::isdigit(static_cast<unsigned char>(S.back())) || S.back() == ' ')) { S.pop_back(); }
		while (!S.empty() && std::isdigit(static_cast<unsigned char>(S.front()))) { S.erase(0, 1); }
		DropSamples();
		for (const char* Key : {"LB", "RB", "LT", "RT", "ZL", "ZR", "ZQSD", "PHASE II", "K7QF-92MD", "Tab", "Start", "Ctrl", "Alt", "RTX 3070", "RTX", "Unreal® Engine"}) { if (S == Key) { return std::string(); } }
		return S;
	}
	/** Se lit en français : un accent, ou un petit mot qui n'existe pas en anglais. */
	inline bool LooksFrench(const std::string& S)
	{
		for (const char* Mark : {"à", "â", "é", "è", "ê", "î", "ô", "û", "ù", "ç", "œ", "À", "É", "È", "Ê", "Î", "Ô", "Û", "Ç", "Œ", "«", "»"})
		{
			if (S.find(Mark) != std::string::npos) { return true; }
		}
		std::string Word;
		for (size_t I = 0; I <= S.size(); ++I)
		{
			const char C = I < S.size() ? S[I] : ' ';
			if (std::isalpha(static_cast<unsigned char>(C)) != 0) { Word += static_cast<char>(std::tolower(static_cast<unsigned char>(C))); continue; }
			for (const char* French : {"le", "la", "les", "des", "une", "du", "est", "pas", "tes", "ton", "ta", "avec", "dans", "sur", "vague", "niveau", "partie", "de", "et", "vagues", "touche", "manette", "joueur"})
			{
				if (Word == French) { return true; }
			}
			Word.clear();
		}
		return false;
	}

	/** « 12 % », « 0,85 », « 1 250 » ou des guillemets français dans un texte anglais. */
	inline bool FrenchFigure(const std::string& S)
	{
		const auto Digit = [&S](size_t I) { return I < S.size() && S[I] >= '0' && S[I] <= '9'; };
		for (size_t I = 0; I < S.size(); ++I)
		{
			if (S.compare(I, 2, "«") == 0) { return true; }
			if (I == 0 || !Digit(I - 1)) { continue; }
			if (S.compare(I, 2, " %") == 0) { return true; }
			if (S[I] == ',' && Digit(I + 1) && !(Digit(I + 2) && Digit(I + 3) && !Digit(I + 4))) { return true; }
		}
		return false;
	}

	/** Tests dont un écran se pose déjà hors cadre en français (glissement, liste qui défile) : la place n'y dit rien. */
	inline std::set<std::string>& Sliding() { static std::set<std::string> S; return S; }
	inline bool& Drew() { static bool B = false; return B; }
	/** Une ligne dessinée ; de X à Right sur un écran large de Width. */
	inline void Drawn(const FString& Text, float X, float Right, float Width)
	{
		Drew() = true;
		const EBSLangue Now = BSLangue::State().Now;
		const bool bOut = X < -0.5f || Right > Width + 0.5f;
		if (Now == EBSLangue::Fr && bOut) { Sliding().insert(BSCloud::Current()); }
		if (Now == EBSLangue::Fr || Text.IsEmpty()) { return; }
		const std::string S = Judged(Text);
		if (Now == EBSLangue::En && FrenchFigure(S)) { Note("chiffre à la française", *Text); }
		if (S.find_first_not_of("IVX /") == std::string::npos) { return; } // chiffres romains d'une phase
		if (!BSLangue::HasWords(S.c_str())) { return; }
		if (Now == EBSLangue::Essai)
		{
			if (S.find("‹") == std::string::npos && S.find("›") == std::string::npos) { Note("écrit en dur", S); }
			return;
		}
		if (LooksFrench(S)) { Note("en français", *Text); }
		if (bOut && Sliding().count(BSCloud::Current()) == 0) { Note("hors écran", *Text); }
		if (Text.EndsWith(TEXT("…")))
		{
			// « … » écrit par la traduction elle-même : une attente, pas une coupure
			for (const BSLangue::FEntry& Known : BSLangue::State().English)
			{
				const std::string Wait = *Known.Text;
				if (Known.Text.EndsWith(TEXT("…")) && S.size() + 4 >= Wait.size() && S.compare(0, 8, Wait, 0, 8) == 0) { return; }
			}
			Note("coupé", *Text);
		}
	}
	/** Ajout au nom d'un aperçu ; nul : pas d'aperçu dans cette langue. */
	inline const char* DumpTail() { return BSLangue::IsFrench() ? "" : (BSLangue::IsEnglish() ? "_en" : nullptr); }

	/** Juge les lignes d'une surface d'essai ; à appeler quand elle disparaît. */
	template <typename TLines>
	void Judge(const TLines& Lines, float Width)
	{
		for (const auto& L : Lines) { Drawn(L.Text, L.X, L.X + L.W, Width); }
	}

	/** Rejoue les tests qui ont dessiné ; rend le nombre de défauts. */
	inline int Replay(const std::vector<BSCloud::FCase*>& Cases)
	{
		BSCloud::Muted() = true;
		for (const EBSLangue Lang : {EBSLangue::En, EBSLangue::Essai})
		{
			const FTongue Tongue(Lang);
			for (BSCloud::FCase* C : Cases)
			{
				BSCloud::Current() = C->Name;
				C->Body();
				for (const FString& M : BSLangue::State().Missing) { if (Lang == EBSLangue::En && !Judged(M).empty()) { Note("sans anglais", *M); } }
				BSLangue::State().Missing.Reset();
			}
		}
		BSCloud::Muted() = false;
		for (const auto& [What, Where] : Defects()) { std::printf("  LANGUE [%s] %s\n", Where.c_str(), What.c_str()); }
		std::printf("%s   Langues : %zu écrans d'essai rejoués en anglais, %zu défaut(s)\n", Defects().empty() ? "ok   " : "ÉCHEC", Cases.size(), Defects().size());
		return static_cast<int>(Defects().size());
	}
	inline const bool bReplays = (BSCloud::ReplayHook() = &Replay, BSCloud::DrewHook() = &Drew, true);
}

#define BS_SAMPLE(...) BSLangueProbe::Sample(__VA_ARGS__)

#else

#define BS_SAMPLE(French, ...) FString(TEXT(French))

#endif
