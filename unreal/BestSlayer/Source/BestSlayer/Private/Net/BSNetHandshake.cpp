#include "Net/BSNetHandshake.h"
#include "Net/BSNetSlots.h"
#include "Net/BSNetWire.h"

void FBSNetHello::Write(FBSNetWriter& W) const
{
	W.U16(Build.Protocol);
	W.I32(Build.DataVersion);
	W.Text(Build.ContentHash);
	W.I32(Build.GenVersion);
	W.Text(Build.VersionId);
	W.Text(HeroId);
	W.Text(Name);
	W.Bool(bRejoin);
	if (bRejoin)
	{
		W.U8(RejoinSlot);
		W.Blob(Secret);
		W.Bool(bCold);
	}
}

void FBSNetHello::Read(FBSNetReader& R)
{
	*this = FBSNetHello();
	Build.Protocol = R.U16();
	if (!R.Ok() || Build.Protocol != FBSNetBuild::ProtocolVersion)
	{
		return;
	}
	Build.DataVersion = R.I32();
	Build.ContentHash = R.Text(64);
	Build.GenVersion = R.I32();
	Build.VersionId = R.Text(64);
	HeroId = R.Text(32);
	Name = R.Text(64);
	bRejoin = R.Bool();
	if (bRejoin)
	{
		RejoinSlot = R.U8();
		Secret = R.Blob(FBSNetSlots::SecretBytes);
		bCold = R.Bool();
	}
	bReadable = R.Done();
}

namespace BSNetHandshake
{
	FBSNetVerdict Refuse(const TCHAR* Code, const FString& Guest, const FString& Host)
	{
		FBSNetVerdict V;
		V.Code = FString(Code);
		V.Guest = Guest;
		V.Host = Host;
		return V;
	}

	FBSNetVerdict Check(const FBSNetHello& Hello, const FBSNetBuild& Host)
	{
		if (Hello.Build.Protocol != Host.Protocol)
		{
			return Refuse(Protocol(), FString::FromInt(Hello.Build.Protocol), FString::FromInt(Host.Protocol));
		}
		if (!Hello.bReadable)
		{
			return Refuse(Malformed());
		}
		if (Hello.Build.DataVersion != Host.DataVersion)
		{
			return Refuse(DataVersion(), FString::FromInt(Hello.Build.DataVersion), FString::FromInt(Host.DataVersion));
		}
		if (Hello.Build.ContentHash != Host.ContentHash)
		{
			return Refuse(ContentHash(), Hello.Build.ContentHash, Host.ContentHash);
		}
		if (Hello.Build.GenVersion != Host.GenVersion)
		{
			return Refuse(GenVersion(), FString::FromInt(Hello.Build.GenVersion), FString::FromInt(Host.GenVersion));
		}
		if (Hello.Build.VersionId != Host.VersionId)
		{
			return Refuse(GameVersion(), Hello.Build.VersionId, Host.VersionId);
		}
		return FBSNetVerdict();
	}
}

namespace BSNetAddress
{
	namespace
	{
		constexpr int32 PortMin = 1024;
		constexpr int32 PortMax = 65535;

		/** Position du premier C à partir de From, −1 s'il n'y en a pas. */
		int32 IndexOf(const FString& Text, TCHAR C, int32 From = 0)
		{
			const TCHAR* S = *Text;
			for (int32 I = From; I < Text.Len(); ++I)
			{
				if (S[I] == C)
				{
					return I;
				}
			}
			return -1;
		}

		/** Entier décimal de 1 à 6 chiffres, −1 sinon. */
		int32 Decimal(const FString& Text)
		{
			if (Text.IsEmpty() || Text.Len() > 6)
			{
				return -1;
			}
			const TCHAR* S = *Text;
			int32 V = 0;
			for (int32 I = 0; I < Text.Len(); ++I)
			{
				if (S[I] < TEXT('0') || S[I] > TEXT('9'))
				{
					return -1;
				}
				V = V * 10 + static_cast<int32>(S[I] - TEXT('0'));
			}
			return V;
		}

		FString Trimmed(const FString& Text)
		{
			const TCHAR* S = *Text;
			int32 A = 0;
			int32 B = Text.Len();
			while (A < B && (S[A] == TEXT(' ') || S[A] == TEXT('\t') || S[A] == TEXT('\n') || S[A] == TEXT('\r')))
			{
				++A;
			}
			while (B > A && (S[B - 1] == TEXT(' ') || S[B - 1] == TEXT('\t') || S[B - 1] == TEXT('\n') || S[B - 1] == TEXT('\r')))
			{
				--B;
			}
			return Text.Mid(A, B - A);
		}

		/** Minuscules ASCII : une adresse n'a pas d'accents. */
		FString Lower(const FString& Text)
		{
			FString Out;
			const TCHAR* S = *Text;
			for (int32 I = 0; I < Text.Len(); ++I)
			{
				const TCHAR C = S[I] >= TEXT('A') && S[I] <= TEXT('Z') ? static_cast<TCHAR>(S[I] + (TEXT('a') - TEXT('A'))) : S[I];
				const TCHAR One[2] = { C, TEXT('\0') };
				Out = Out + FString(One);
			}
			return Out;
		}

		FTarget Bad(const TCHAR* Why)
		{
			FTarget T;
			T.Error = FString(Why);
			return T;
		}
	}

	FString FTarget::Key() const
	{
		const FString Host = IndexOf(Address, TEXT(':')) >= 0 ? FString(TEXT("[")) + Address + FString(TEXT("]")) : Address;
		return Lower(Host + FString(TEXT(":")) + FString::FromInt(Port));
	}

	FTarget Parse(const FString& Text, int32 DefaultPort)
	{
		const FString T = Trimmed(Text);
		if (T.IsEmpty())
		{
			return Bad(TEXT("empty"));
		}
		FTarget Out;
		Out.Address = T;
		FString PortText;
		bool bPort = false;
		const int32 Colon = IndexOf(T, TEXT(':'));
		if (T.StartsWith(TEXT("[")))
		{
			const int32 End = IndexOf(T, TEXT(']'));
			if (End < 0)
			{
				return Bad(TEXT("bad_address"));
			}
			Out.Address = T.Mid(1, End - 1);
			const FString Rest = T.Mid(End + 1, T.Len() - End - 1);
			if (Rest.StartsWith(TEXT(":")))
			{
				PortText = Rest.Mid(1, Rest.Len() - 1);
				bPort = !PortText.IsEmpty();
			}
			else if (!Rest.IsEmpty())
			{
				return Bad(TEXT("bad_address"));
			}
		}
		else if (Colon >= 0 && IndexOf(T, TEXT(':'), Colon + 1) < 0)   // plusieurs « : » : IPv6 nue, sans port
		{
			Out.Address = T.Mid(0, Colon);
			PortText = T.Mid(Colon + 1, T.Len() - Colon - 1);
			bPort = !PortText.IsEmpty();
		}
		if (Out.Address.IsEmpty() || Out.Address.Len() > 253 || IndexOf(Out.Address, TEXT(' ')) >= 0 || IndexOf(Out.Address, TEXT('/')) >= 0
			|| IndexOf(Out.Address, TEXT('|')) >= 0)
		{
			return Bad(TEXT("bad_address"));
		}
		Out.Port = bPort ? Decimal(PortText) : DefaultPort;
		return Out.Port < PortMin || Out.Port > PortMax ? Bad(TEXT("bad_port")) : Out;
	}

	EKind KindOf(const FString& Address)
	{
		int32 B[4] = {};
		int32 From = 0;
		for (int32 I = 0; I < 4; ++I)
		{
			const int32 Dot = IndexOf(Address, TEXT('.'), From);
			if ((Dot < 0) != (I == 3))
			{
				return EKind::None;
			}
			const int32 End = Dot < 0 ? Address.Len() : Dot;
			B[I] = Decimal(Address.Mid(From, End - From));
			if (B[I] < 0 || B[I] > 255)
			{
				return EKind::None;
			}
			From = End + 1;
		}
		if (B[0] == 127)
		{
			return EKind::Loopback;
		}
		if (B[0] == 169 && B[1] == 254)
		{
			return EKind::LinkLocal;
		}
		if (B[0] == 10 || (B[0] == 172 && B[1] >= 16 && B[1] <= 31) || (B[0] == 192 && B[1] == 168))
		{
			return EKind::Private;
		}
		return B[0] == 100 && B[1] >= 64 && B[1] <= 127 ? EKind::Tunnel : EKind::Public;
	}

	TArray<FString> Shareable(const TArray<FString>& Addresses)
	{
		TArray<FString> Lan;
		TArray<FString> Tunnel;
		for (const FString& A : Addresses)
		{
			const EKind Kind = KindOf(A);
			if ((Kind == EKind::Private || Kind == EKind::Public) && !Lan.Contains(A))
			{
				Lan.Add(A);
			}
			else if (Kind == EKind::Tunnel && !Tunnel.Contains(A))
			{
				Tunnel.Add(A);
			}
		}
		const auto ByText = [](const FString& A, const FString& B) { return A < B; };
		Lan.Sort(ByText);
		Tunnel.Sort(ByText);
		for (const FString& A : Tunnel)
		{
			Lan.Add(A);
		}
		return Lan;
	}
}
