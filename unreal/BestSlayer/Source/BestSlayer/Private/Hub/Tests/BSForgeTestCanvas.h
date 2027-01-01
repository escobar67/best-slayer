#pragma once

// Surface de test des écrans de Hub/ : mesure avec les vraies largeurs de police et note ce qui est dessiné (même format
// que BSMenusTest.cpp, lu par unreal/tools/menu_previews.py). Copie à part : les tests des menus évoluent dans un autre fil.

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "../../Tests/BSTestPaint.h"

#if defined(BS_CLOUD_TESTS)
#include "BSForgeFixture.h"
#include "BSLangueProbe.h"
#include "BSMenuFixture.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#endif

namespace BSForgeTestUtil
{
	/** Surface qui mesure avec les vraies largeurs de police (cloud) et note tout ce qui est dessiné. */
	class FForgeRecorder : public IBSMenuCanvas
	{
	public:
		explicit FForgeRecorder(float InWidth = 1920.f) : ScreenW(InWidth) {}
#if defined(BS_CLOUD_TESTS)
		virtual ~FForgeRecorder() override { BSLangueProbe::Judge(Lines, ScreenW); }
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
			for (const BSForgeFixture::FSheet& Sheet : BSForgeFixture::Sheets)
			{
				if (Path == Sheet.Path) { return FBSMenuPoint{static_cast<float>(Sheet.W), static_cast<float>(Sheet.H)}; }
			}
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
		void Save(const char* Name) const
		{
			const char* Dir = std::getenv("BS_MENU_DUMP");
			const char* Tail = BSLangueProbe::DumpTail();
			if (Dir == nullptr || Tail == nullptr)
			{
				return;
			}
			if (FILE* F = std::fopen((std::string(Dir) + "/" + Name + Tail + ".jsonl").c_str(), "w"))
			{
				std::fprintf(F, "{\"w\":%.1f}\n%s", static_cast<double>(ScreenW), Dump.c_str());
				std::fclose(F);
			}
		}
#else
		void Save(const char*) const {}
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
		virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override
		{
#if defined(BS_CLOUD_TESTS)
			std::string S;
			for (const FBSMenuPoint& P : Points) { S += (S.empty() ? "[" : ",[") + N(P.X) + "," + N(P.Y) + "]"; }
			Put("\"k\":\"poly\",\"p\":[" + S + "],\"c\":" + C4(C));
#else
			Put(FString());
#endif
		}

	private:
		float ScreenW;
	};
}
