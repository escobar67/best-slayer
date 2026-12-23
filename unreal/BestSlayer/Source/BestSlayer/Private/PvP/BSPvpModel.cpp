#include "PvP/BSPvpModel.h"

#include "PvP/BSDebordementLayout.h"
#include "Vfx/BSVfxTypes.h"

namespace BSPvpModelImpl
{
	/** Texte JSON découpé en jetons à plat ; Next : premier jeton après l'élément. */
	struct FToken
	{
		uint8 Kind = 0;
		int32 From = 0;
		int32 To = 0;
		int32 Next = 0;
	};

	class FText8
	{
	public:
		FText8(const TArray<uint8>& InBytes, int32 InFrom, int32 InTo) : Bytes(InBytes), At(InFrom), End(InTo) {}

		bool Parse() { return Value(0) && Tokens.Num() > 0; }

		/** Valeur de Key dans l'objet Obj, −1 si absente. */
		int32 Get(int32 Obj, const char* Key) const
		{
			if (Obj < 0 || Tokens[Obj].Kind != '{') { return -1; }
			for (int32 I = Obj + 1; I < Tokens[Obj].Next;)
			{
				if (Same(Tokens[I], Key)) { return I + 1; }
				I = Tokens[I + 1].Next;
			}
			return -1;
		}
		/** Élément Index de la liste List, −1 au-delà. */
		int32 Item(int32 List, int32 Index) const
		{
			if (List < 0 || Tokens[List].Kind != '[') { return -1; }
			int32 I = List + 1;
			for (int32 K = 0; I < Tokens[List].Next; ++K, I = Tokens[I].Next)
			{
				if (K == Index) { return I; }
			}
			return -1;
		}
		int32 Count(int32 List) const
		{
			int32 N = 0;
			if (List >= 0 && Tokens[List].Kind == '[')
			{
				for (int32 I = List + 1; I < Tokens[List].Next; I = Tokens[I].Next) { ++N; }
			}
			return N;
		}
		double Number(int32 Token, double Default) const
		{
			if (Token < 0 || Tokens[Token].Kind != '0') { return Default; }
			int32 I = Tokens[Token].From;
			const int32 Stop = Tokens[Token].To;
			double Sign = 1.0, V = 0.0;
			int32 Power = 0;
			if (Bytes[I] == '-') { Sign = -1.0; ++I; }
			for (; I < Stop && IsDigit(Bytes[I]); ++I) { V = V * 10.0 + (Bytes[I] - '0'); }
			if (I < Stop && Bytes[I] == '.')
			{
				for (++I; I < Stop && IsDigit(Bytes[I]); ++I) { V = V * 10.0 + (Bytes[I] - '0'); --Power; }
			}
			if (I < Stop && (Bytes[I] == 'e' || Bytes[I] == 'E'))
			{
				++I;
				const bool bMinus = Bytes[I] == '-';
				if (bMinus || Bytes[I] == '+') { ++I; }
				int32 E = 0;
				for (; I < Stop && IsDigit(Bytes[I]); ++I) { E = E * 10 + (Bytes[I] - '0'); }
				Power += bMinus ? -E : E;
			}
			for (; Power > 0; --Power) { V *= 10.0; }
			for (; Power < 0; ++Power) { V /= 10.0; }
			return Sign * V;
		}
		int32 Whole(int32 Token, int32 Default) const { return static_cast<int32>(Number(Token, Default)); }
		FString Text(int32 Token) const
		{
			FString S;
			if (Token >= 0 && Tokens[Token].Kind == '"')
			{
				for (int32 I = Tokens[Token].From; I < Tokens[Token].To; ++I)
				{
					const TCHAR One[2] = {static_cast<TCHAR>(Bytes[I]), 0};
					S = S + FString(One);
				}
			}
			return S;
		}

	private:
		const TArray<uint8>& Bytes;
		TArray<FToken> Tokens;
		int32 At = 0;
		int32 End = 0;

		static bool IsDigit(uint8 C) { return C >= '0' && C <= '9'; }
		void Skip() { while (At < End && Bytes[At] <= ' ') { ++At; } }
		bool Same(const FToken& T, const char* Key) const
		{
			int32 I = T.From;
			for (; I < T.To && *Key != 0; ++I, ++Key)
			{
				if (Bytes[I] != static_cast<uint8>(*Key)) { return false; }
			}
			return I == T.To && *Key == 0;
		}
		bool Value(int32 Depth)
		{
			Skip();
			if (At >= End || Depth > 32) { return false; }
			const int32 Me = Tokens.Num();
			const uint8 C = Bytes[At];
			Tokens.AddDefaulted();
			Tokens[Me].Kind = C;
			Tokens[Me].From = At;
			if (C == '{' || C == '[')
			{
				const uint8 Close = C == '{' ? '}' : ']';
				++At;
				Skip();
				while (At < End && Bytes[At] != Close)
				{
					if (!Value(Depth + 1)) { return false; }
					Skip();
					if (C == '{')
					{
						if (At >= End || Bytes[At] != ':') { return false; }
						++At;
						if (!Value(Depth + 1)) { return false; }
						Skip();
					}
					if (At < End && Bytes[At] == ',') { ++At; Skip(); }
				}
				if (At >= End) { return false; }
				++At;
			}
			else if (C == '"')
			{
				Tokens[Me].From = ++At;
				while (At < End && Bytes[At] != '"') { At += Bytes[At] == '\\' ? 2 : 1; }
				if (At >= End) { return false; }
				Tokens[Me].To = At++;
			}
			else
			{
				if (C == '-' || IsDigit(C)) { Tokens[Me].Kind = '0'; }
				while (At < End && Bytes[At] > ' ' && Bytes[At] != ',' && Bytes[At] != '}' && Bytes[At] != ']') { ++At; }
				Tokens[Me].To = At;
			}
			Tokens[Me].Next = Tokens.Num();
			return true;
		}
	};

	uint32 Word(const TArray<uint8>& B, int32 At)
	{
		return static_cast<uint32>(B[At]) | static_cast<uint32>(B[At + 1]) << 8 | static_cast<uint32>(B[At + 2]) << 16
			| static_cast<uint32>(B[At + 3]) << 24;
	}

	/** Flottant IEEE 754 petit-boutiste, sans copie de mémoire. */
	double Real(const TArray<uint8>& B, int32 At)
	{
		const uint32 W = Word(B, At);
		const int32 Exp = static_cast<int32>((W >> 23) & 0xffu);
		const uint32 Man = W & 0x7fffffu;
		if (Exp == 0 && Man == 0) { return 0.0; }
		double V = Exp == 0 ? Man / 8388608.0 : 1.0 + Man / 8388608.0;
		for (int32 K = Exp == 0 ? -126 : Exp - 127; K != 0; K += K > 0 ? -1 : 1) { V *= K > 0 ? 2.0 : 0.5; }
		return (W >> 31) != 0u ? -V : V;
	}

	struct FColumn
	{
		int32 At = 0;
		int32 Stride = 0;
		int32 Num = 0;
		int32 Type = 0;
	};

	/** Colonne de l'accesseur Index ; faux si elle sort du fichier ou n'a pas le type attendu. */
	bool Column(const FText8& J, const TArray<uint8>& B, int32 Data, int32 Index, int32 Fields, FColumn& Out)
	{
		const int32 A = J.Item(J.Get(0, "accessors"), Index);
		const int32 V = J.Item(J.Get(0, "bufferViews"), J.Whole(J.Get(A, "bufferView"), -1));
		if (Index < 0 || A < 0 || V < 0) { return false; }
		Out.Type = J.Whole(J.Get(A, "componentType"), 0);
		const int32 Size = Out.Type == 5126 || Out.Type == 5125 ? 4 : (Out.Type == 5123 ? 2 : 0);
		Out.Num = J.Whole(J.Get(A, "count"), 0);
		Out.At = Data + J.Whole(J.Get(V, "byteOffset"), 0) + J.Whole(J.Get(A, "byteOffset"), 0);
		Out.Stride = J.Whole(J.Get(V, "byteStride"), Size * Fields);
		return Size > 0 && Out.Num > 0 && Out.At >= 0 && Out.At + static_cast<int64>(Out.Stride) * (Out.Num - 1) + Size * Fields <= B.Num();
	}

	/** Repère de Godot (glTF) → Unreal, sans échelle. */
	FVector Turn(double X, double Y, double Z) { return FVector(-Z, X, Y); }

	bool Primitive(const FText8& J, const TArray<uint8>& B, int32 Data, int32 Prim, FBSPvpModelPart& Out)
	{
		FColumn P, N, U, I;
		const int32 Attr = J.Get(Prim, "attributes");
		if (!Column(J, B, Data, J.Whole(J.Get(Attr, "POSITION"), -1), 3, P) || P.Type != 5126
			|| !Column(J, B, Data, J.Whole(J.Get(Attr, "NORMAL"), -1), 3, N) || N.Type != 5126 || N.Num != P.Num
			|| !Column(J, B, Data, J.Whole(J.Get(Attr, "TEXCOORD_0"), -1), 2, U) || U.Type != 5126 || U.Num != P.Num
			|| !Column(J, B, Data, J.Whole(J.Get(Prim, "indices"), -1), 1, I) || I.Type == 5126)
		{
			return false;
		}
		for (int32 K = 0; K < P.Num; ++K)
		{
			const int32 Pa = P.At + K * P.Stride, Na = N.At + K * N.Stride, Ua = U.At + K * U.Stride;
			Out.Points.Add(Turn(Real(B, Pa), Real(B, Pa + 4), Real(B, Pa + 8)) * 100.0);
			Out.Normals.Add(Turn(Real(B, Na), Real(B, Na + 4), Real(B, Na + 8)));
			Out.UVs.Add(FVector2D(Real(B, Ua), Real(B, Ua + 4)));
		}
		for (int32 K = 0; K + 2 < I.Num; K += 3)
		{
			int32 T[3];
			for (int32 C = 0; C < 3; ++C)
			{
				const int32 A = I.At + (K + C) * I.Stride;
				T[C] = I.Type == 5125 ? static_cast<int32>(Word(B, A)) : B[A] | B[A + 1] << 8;
				if (T[C] < 0 || T[C] >= P.Num) { return false; }
			}
			const FVector Face = FVector::CrossProduct(Out.Points[T[1]] - Out.Points[T[0]], Out.Points[T[2]] - Out.Points[T[0]]);
			const bool bFlip = FVector::DotProduct(Face, Out.Normals[T[0]]) < 0.0;
			Out.Triangles.Add(T[0]);
			Out.Triangles.Add(T[bFlip ? 2 : 1]);
			Out.Triangles.Add(T[bFlip ? 1 : 2]);
		}
		return true;
	}
}

bool BSPvpModel::Read(const TArray<uint8>& Bytes, TArray<FBSPvpModelPart>& Out, FString& OutError)
{
	using namespace BSPvpModelImpl;
	Out.Reset();
	if (Bytes.Num() < 28 || Word(Bytes, 0) != 0x46546C67u || Word(Bytes, 16) != 0x4E4F534Au)
	{
		OutError = TEXT("ce n'est pas un GLB");
		return false;
	}
	const int64 JsonEnd = 20 + static_cast<int64>(Word(Bytes, 12));
	if (JsonEnd + 8 > Bytes.Num())
	{
		OutError = TEXT("GLB tronqué");
		return false;
	}
	FText8 J(Bytes, 20, static_cast<int32>(JsonEnd));
	if (!J.Parse())
	{
		OutError = TEXT("description illisible");
		return false;
	}
	const int32 Nodes = J.Get(0, "nodes"), Meshes = J.Get(0, "meshes"), Materials = J.Get(0, "materials");
	for (int32 I = 0; I < J.Count(Nodes); ++I)
	{
		const int32 Node = J.Item(Nodes, I);
		const int32 Mesh = J.Item(Meshes, J.Whole(J.Get(Node, "mesh"), -1));
		if (Mesh < 0) { continue; }
		const int32 T = J.Get(Node, "translation"), R = J.Get(Node, "rotation");
		if (J.Get(Node, "children") >= 0 || J.Get(Node, "matrix") >= 0 || FMath::Abs(J.Number(J.Item(R, 0), 0.0)) > 1.0e-3
			|| FMath::Abs(J.Number(J.Item(R, 2), 0.0)) > 1.0e-3)
		{
			OutError = FString(TEXT("nœud hors du cadre : ")) + J.Text(J.Get(Node, "name"));
			return false;
		}
		const int32 Prims = J.Get(Mesh, "primitives");
		for (int32 K = 0; K < J.Count(Prims); ++K)
		{
			const int32 Prim = J.Item(Prims, K);
			FBSPvpModelPart& Part = Out.AddDefaulted_GetRef();
			Part.Node = J.Text(J.Get(Node, "name"));
			Part.Material = J.Text(J.Get(J.Item(Materials, J.Whole(J.Get(Prim, "material"), -1)), "name"));
			Part.At = Turn(J.Number(J.Item(T, 0), 0.0), J.Number(J.Item(T, 1), 0.0), J.Number(J.Item(T, 2), 0.0)) * 100.0;
			// le changement de main inverse le sens de rotation
			Part.YawDeg = -2.f * FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(J.Number(J.Item(R, 1), 0.0)), static_cast<float>(J.Number(J.Item(R, 3), 1.0))));
			if (!Primitive(J, Bytes, static_cast<int32>(JsonEnd) + 8, Prim, Part))
			{
				OutError = FString(TEXT("géométrie illisible : ")) + Part.Node;
				return false;
			}
		}
	}
	if (Out.Num() == 0) { OutError = TEXT("aucune pièce"); }
	return Out.Num() > 0;
}

FBSPvpModelPart BSPvpModel::Broken(const FBSPvpModelPart& Part, float HeightCm, float ToothCm)
{
	FBSPvpModelPart O = Part;
	O.Triangles.Reset();
	for (int32 I = 0; I + 2 < Part.Triangles.Num(); I += 3)
	{
		const FVector& A = Part.Points[Part.Triangles[I]];
		const FVector& B = Part.Points[Part.Triangles[I + 1]];
		const FVector& C = Part.Points[Part.Triangles[I + 2]];
		const FVector Mid = (A + B + C) / 3.0 + Part.At;
		const float Turn = FMath::Atan2(static_cast<float>(Mid.Y), static_cast<float>(Mid.X));
		const float Edge = HeightCm + ToothCm * (0.6f * FMath::Sin(Turn * 3.f + 0.8f) + 0.4f * FMath::Sin(Turn * 7.f));
		if (FMath::Max(A.Z, FMath::Max(B.Z, C.Z)) + Part.At.Z > Edge) { continue; }
		for (int32 K = 0; K < 3; ++K) { O.Triangles.Add(Part.Triangles[I + K]); }
	}
	return O;
}

void BSPvpModel::Faces(const FBSPvpPart& Part, TFunctionRef<void(const FVector&, const FVector&, const FVector&)> Tri)
{
	const float C = FMath::Cos(FMath::DegreesToRadians(Part.YawDeg)), S = FMath::Sin(FMath::DegreesToRadians(Part.YawDeg));
	// deux contours de même longueur (bas et haut, ou les deux bouts du profil), reliés par des quadrilatères
	TArray<FVector> Low, High;
	const auto Put = [&](TArray<FVector>& Ring, double X, double Y, double Z)
	{
		const FVector G(Part.Center.X + X * C + Z * S, Part.Center.Y + Y, Part.Center.Z - X * S + Z * C);
		Ring.Add(BSPvpModelImpl::Turn(G.X, G.Y, G.Z) * 100.0);
	};
	if (Part.Shape == FBSPvpPart::EShape::Box)
	{
		constexpr double Corner[4][2] = {{-0.5, -0.5}, {0.5, -0.5}, {0.5, 0.5}, {-0.5, 0.5}};
		for (const auto& K : Corner)
		{
			Put(Low, K[0] * Part.Size.X, -0.5 * Part.Size.Y, K[1] * Part.Size.Z);
			Put(High, K[0] * Part.Size.X, 0.5 * Part.Size.Y, K[1] * Part.Size.Z);
		}
	}
	else if (Part.Shape == FBSPvpPart::EShape::Prism)
	{
		for (int32 I = 0; I < FMath::Max(Part.Sides, 3); ++I)
		{
			const float A = 2.f * PI * I / FMath::Max(Part.Sides, 3);
			Put(Low, FMath::Sin(A) * Part.Size.X, 0.0, FMath::Cos(A) * Part.Size.X);
			Put(High, FMath::Sin(A) * Part.Size.Z, Part.Size.Y, FMath::Cos(A) * Part.Size.Z);
		}
	}
	else
	{
		for (const FVector2D& K : Part.Profile)
		{
			Put(Low, -0.5 * Part.Size.X, K.Y, K.X);
			Put(High, 0.5 * Part.Size.X, K.Y, K.X);
		}
	}
	const int32 N = Low.Num();
	if (N < 3) { return; }
	FVector Mid(0, 0, 0);
	for (int32 I = 0; I < N; ++I) { Mid += (Low[I] + High[I]) * (0.5 / N); }
	const auto Out = [&](const FVector& P, const FVector& Q, const FVector& R)
	{
		const FVector Normal = FVector::CrossProduct(Q - P, R - P);
		if (Normal.SizeSquared() < 1.0e-6) { return; }
		if (FVector::DotProduct(Normal, P - Mid) >= 0.0) { Tri(P, Q, R); }
		else { Tri(P, R, Q); }
	};
	for (int32 I = 0; I < N; ++I)
	{
		const int32 J = (I + 1) % N;
		Out(Low[I], Low[J], High[J]);
		Out(Low[I], High[J], High[I]);
		if (I > 0 && J > 0)
		{
			Out(Low[0], Low[I], Low[J]);
			Out(High[0], High[I], High[J]);
		}
	}
}
