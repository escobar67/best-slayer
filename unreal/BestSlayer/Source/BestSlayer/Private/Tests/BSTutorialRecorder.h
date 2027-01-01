#pragma once

// Surface d'essai des écrans du tutoriel et de l'Entraînement : mesure avec les vraies polices (cloud), note chaque dessin
// pour les aperçus (BS_MENU_DUMP, menu_previews.py) et relève les défauts. Même enregistreur que BSMenusTest.cpp.

#include "BSLangueProbe.h"
#include "BSTestPaint.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuPage.h"

#if defined(BS_CLOUD_TESTS)
#include "BSMenuFixture.h"
#include "BSTutorialFixture.h"
#include <cstdio>
#include <cstdlib>
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Misc/Paths.h"
#include "UI/Menus/BSMenuDataLoader.h"
#endif

namespace BSTutorialTestUtil
{
	/** Surface qui mesure avec les vraies largeurs de police (cloud) et note tout ce qui est dessiné. */
	class FRecorder : public IBSMenuCanvas
	{
	public:
		explicit FRecorder(float InWidth = 1920.f) : ScreenW(InWidth) {}
#if defined(BS_CLOUD_TESTS)
		virtual ~FRecorder() override { BSLangueProbe::Judge(Lines, ScreenW); }
#endif
		struct FLine
		{
			FString Text;
			float X = 0.f;
			float Y = 0.f;
			float W = 0.f;
			float Px = 0.f;
		};
		mutable int32 Calls = 0;
		TArray<FLine> Lines;
		TArray<FString> MissingImages;

		virtual float Width() const override { return ScreenW; }
		virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override
		{
#if defined(BS_CLOUD_TESTS)
			const auto& Table = BSMenuFixture::Advances(static_cast<int>(Style.Font));
			float Sum = 0.f;
			const char* P = *Text;
			while (*P != 0)
			{
				unsigned Ch = static_cast<unsigned char>(*P++);
				const int Extra = Ch >= 0xF0 ? 3 : (Ch >= 0xE0 ? 2 : (Ch >= 0xC0 ? 1 : 0));
				Ch = Extra == 3 ? (Ch & 7u) : (Extra == 2 ? (Ch & 15u) : (Extra == 1 ? (Ch & 31u) : Ch));
				for (int I = 0; I < Extra && *P != 0; ++I)
				{
					Ch = (Ch << 6) | (static_cast<unsigned char>(*P++) & 63u);
				}
				const auto It = Table.find(Ch);
				Sum += (It != Table.end() ? static_cast<float>(It->second) : 600.f) + Style.Tracking;
			}
			return Sum * Style.Px / 1000.f;
#else
			return BSTestPaint::TextWidth(Text, Style);
#endif
		}
		virtual FBSMenuPoint ImageSize(const FString& Path) const override
		{
#if defined(BS_CLOUD_TESTS)
			const auto It = BSMenuFixture::Images().find(*Path);
			return It != BSMenuFixture::Images().end() ? FBSMenuPoint{static_cast<float>(It->second.W), static_cast<float>(It->second.H)} : FBSMenuPoint{};
#else
			return FBSMenuPoint{384.f, 384.f};
#endif
		}
		bool HasText(const FString& Part) const
		{
			for (const FLine& L : Lines)
			{
				if (L.Text.Contains(Part))
				{
					return true;
				}
			}
			return false;
		}
#if defined(BS_CLOUD_TESTS)
		std::string Dump;
		void Save(const FString& Name) const
		{
			const char* Dir = std::getenv("BS_MENU_DUMP");
			const char* Tail = BSLangueProbe::DumpTail();
			if (Dir == nullptr || Tail == nullptr)
			{
				return;
			}
			if (FILE* F = std::fopen((std::string(Dir) + "/" + *Name + Tail + ".jsonl").c_str(), "w"))
			{
				std::fprintf(F, "{\"w\":%.1f}\n%s", static_cast<double>(ScreenW), Dump.c_str());
				std::fclose(F);
			}
		}
#else
		void Save(const FString&) const {}
#endif

	protected:
#if defined(BS_CLOUD_TESTS)
		static std::string N(float V) { char B[32]; std::snprintf(B, sizeof(B), "%.3f", static_cast<double>(V)); return B; }
		static std::string R4(const FBSMenuRect& R) { return "[" + N(R.X) + "," + N(R.Y) + "," + N(R.W) + "," + N(R.H) + "]"; }
		static std::string C4(const FBSMenuColor& C) { return "[" + N(C.R) + "," + N(C.G) + "," + N(C.B) + "," + N(C.A) + "]"; }
		static std::string Q(const FString& S)
		{
			std::string O = "\"";
			for (const char* P = *S; *P != 0; ++P)
			{
				if (*P == '"' || *P == '\\')
				{
					O += '\\';
				}
				O += *P;
			}
			return O + "\"";
		}
		void Put(const std::string& S) { Dump += "{" + S + "}\n"; ++Calls; }
#else
		void Put(const FString&) { ++Calls; }
#endif
		virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override { Shape("poly", Points, 0.f, C); }
		virtual void DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C) override { Shape("stroke", Points, T, C); }
#if defined(BS_CLOUD_TESTS)
		void Shape(const char* Kind, const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C)
		{
			std::string S;
			for (const FBSMenuPoint& P : Points) { S += (S.empty() ? "[" : ",[") + N(P.X) + "," + N(P.Y) + "]"; }
			Put(std::string("\"k\":\"") + Kind + "\",\"p\":[" + S + "],\"w\":" + N(T) + ",\"c\":" + C4(C));
		}
#else
		void Shape(const char*, const TArray<FBSMenuPoint>&, float, const FBSMenuColor&) { Put(FString()); }
#endif
		virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) override
		{
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"box\",\"r\":" + R4(R) + ",\"c\":" + C4(C));
#else
			Put(FString());
#endif
		}
		virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) override
		{
#if defined(BS_CLOUD_TESTS)
			std::string S;
			for (const FBSMenuStop& St : Stops)
			{
				S += (S.empty() ? "" : ",") + ("[" + N(St.At) + "," + C4(St.Color) + "]");
			}
			Put("\"k\":\"grad\",\"r\":" + R4(R) + ",\"x\":" + (bAlongX ? "true" : "false") + ",\"s\":[" + S + "]");
#else
			Put(FString());
#endif
		}
		virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override
		{
			if (ImageSize(Path).X <= 0.f)
			{
				MissingImages.Add(Path);
			}
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"img\",\"p\":" + Q(Path) + ",\"r\":" + R4(R) + ",\"uv\":" + R4(Uv) + ",\"c\":" + C4(Tint));
#else
			Put(FString());
#endif
		}
		virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale) override
		{
			FLine L;
			L.Text = Text;
			L.W = TextWidth(Text, Style);
			L.X = Style.Align == EBSMenuAlign::Center ? X - L.W * 0.5f : (Style.Align == EBSMenuAlign::Right ? X - L.W : X);
			L.Y = BaselineY;
			L.Px = Style.Px;
			Lines.Add(L);
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"text\",\"x\":" + N(X) + ",\"y\":" + N(BaselineY) + ",\"t\":" + Q(Text) + ",\"f\":" + std::to_string(static_cast<int>(Style.Font)) + ",\"px\":" + N(Style.Px)
				+ ",\"c\":" + C4(Style.Color) + ",\"a\":" + std::to_string(static_cast<int>(Style.Align)) + ",\"tr\":" + N(Style.Tracking) + ",\"sh\":" + N(Style.Shadow) + ",\"sc\":" + N(Scale));
#else
			Put(FString());
#endif
		}
		virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) override
		{
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"glow\",\"r\":" + R4(R) + ",\"d\":" + N(Spread) + ",\"c\":" + C4(C));
#else
			Put(FString());
#endif
		}

	private:
		float ScreenW;
	};

	inline FBSMenuFiles LoadFiles()
	{
		FBSMenuFiles F;
#if defined(BS_CLOUD_TESTS)
		F.Po = FString(BSMenuFixture::Po());
		auto Fill = [](FBSFlatJson& Out, const std::string& Name)
		{
			const auto It = BSMenuFixture::Files().find(Name);
			if (It == BSMenuFixture::Files().end())
			{
				return;
			}
			for (const BSMenuFixture::FEntry& E : It->second)
			{
				if (E.Text != nullptr)
				{
					Out.AddText(FString(E.Key), FString(E.Text));
				}
				else
				{
					Out.AddNumber(FString(E.Key), E.Number);
				}
			}
		};
		Fill(F.Hud, "hud.json");
		Fill(F.Maps, "arena_maps.json");
		Fill(F.MapArt, "map_art.json");
		Fill(F.Waves, "arena_waves.json");
		Fill(F.Meta, "meta.json");
		Fill(F.Credits, "credits.json");
		for (const FString& Id : BSMenuCatalog::HeroIds())
		{
			FBSFlatJson J;
			Fill(J, "heroes/" + std::string(*Id) + ".json");
			F.Heroes.Add(J);
		}
#else
		TArray<FString> LoadErrors;
		BSMenuDataLoader::LoadFiles(F, LoadErrors);
#endif
		return F;
	}

	inline FString Flaws(const FRecorder& R)
	{
		for (const FRecorder::FLine& L : R.Lines)
		{
			if (L.Px < 17.99f)
			{
				return FString(TEXT("trop petit : ")) + L.Text;
			}
			if (L.X < 0.f || L.X + L.W > R.Width() + 0.5f)
			{
				return FString(TEXT("hors écran : ")) + L.Text;
			}
#if defined(BS_CLOUD_TESTS)
			if (L.Text.EndsWith(TEXT("…")))
			{
				return FString(TEXT("coupé : ")) + L.Text;
			}
#endif
			// Une clé brute (« pause.resume ») à l'écran : texte manquant dans fr.po
			if (L.Text.Contains(TEXT(".")) && !L.Text.Contains(TEXT(" ")) && !L.Text.EndsWith(TEXT(".")) && L.Text.Len() > 8)
			{
				return FString(TEXT("clé sans texte : ")) + L.Text;
			}
		}
		return R.MissingImages.Num() > 0 ? FString(TEXT("image absente : ")) + R.MissingImages[0] : FString();
	}

	inline FString PaintFlaws(const FBSMenuScreen& S, const FString& Name, float Width = 1920.f)
	{
		FRecorder R(Width);
		S.Paint(R);
		R.Save(Name);
		const FString Flaw = Flaws(R);
#if defined(BS_CLOUD_TESTS)
		if (!Flaw.IsEmpty())
		{
			std::printf("  %s : %s\n", *Name, *Flaw);
		}
#endif
		return Flaw;
	}
}
