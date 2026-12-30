#include "Net/BSNetUpnp.h"

#include "Net/BSNetCode.h"
#include "Net/BSNetHandshake.h"

namespace BSNetUpnpImpl
{
	constexpr int32 LinesMax = 64;

	std::string Lower(std::string S)
	{
		for (char& C : S) { if (C >= 'A' && C <= 'Z') { C = static_cast<char>(C - 'A' + 'a'); } }
		return S;
	}

	std::string Trim(const std::string& S)
	{
		const size_t A = S.find_first_not_of(" \t\r\n");
		return A == std::string::npos ? std::string() : S.substr(A, S.find_last_not_of(" \t\r\n") - A + 1);
	}

	/** Valeur d'un en-tête (nom en minuscules) ; la première ligne est sautée. */
	std::string Header(const std::string& Raw, const std::string& Name)
	{
		const size_t End = Raw.find("\r\n\r\n");
		size_t At = Raw.find('\n');
		for (int32 I = 0; I < LinesMax && At != std::string::npos && At < End; ++I)
		{
			const size_t Next = Raw.find('\n', At + 1);
			const std::string Line = Raw.substr(At + 1, Next == std::string::npos ? std::string::npos : Next - At - 1);
			const size_t Colon = Line.find(':');
			if (Colon != std::string::npos && Lower(Trim(Line.substr(0, Colon))) == Name) { return Trim(Line.substr(Colon + 1)); }
			At = Next;
		}
		return std::string();
	}

	/** Entier positif, au plus Max ; −1 sinon. */
	int32 Number(const std::string& S, int32 Max, int32 Base = 10)
	{
		int64 V = 0;
		if (S.empty()) { return -1; }
		for (const char Raw : S)
		{
			const char C = Lower(std::string(1, Raw))[0];
			const int32 Digit = C >= '0' && C <= '9' ? C - '0' : (Base == 16 && C >= 'a' && C <= 'f' ? C - 'a' + 10 : -1);
			if (Digit < 0) { return -1; }
			V = V * Base + Digit;
			if (V > Max) { return -1; }
		}
		return static_cast<int32>(V);
	}

	/** Rien qui puisse couper une ligne HTTP ou une balise. */
	bool IsPlain(const std::string& S)
	{
		for (const char C : S)
		{
			if (static_cast<unsigned char>(C) <= 0x20 || static_cast<unsigned char>(C) >= 0x7f || C == '<' || C == '>' || C == '"') { return false; }
		}
		return !S.empty() && S.size() <= 512;
	}

	bool IsLan(const std::string& Host)
	{
		const BSNetAddress::EKind Kind = BSNetAddress::KindOf(FString(Host.c_str()));
		return Kind == BSNetAddress::EKind::Private || Kind == BSNetAddress::EKind::LinkLocal || Kind == BSNetAddress::EKind::Tunnel;
	}

	/** Contenu d'une balise à partir de From ; OutEnd : juste après sa fermeture. */
	bool Element(const std::string& Xml, const std::string& Tag, size_t From, std::string& Out, size_t& OutEnd)
	{
		size_t At = From;
		while ((At = Xml.find('<', At)) != std::string::npos)
		{
			const size_t Close = Xml.find('>', At);
			if (Close == std::string::npos) { return false; }
			std::string Name = Xml.substr(At + 1, Close - At - 1);
			Name = Name.substr(0, Name.find_first_of(" \t\r\n/"));
			const std::string Full = Name;
			const size_t Colon = Name.find(':');
			if (Colon != std::string::npos) { Name = Name.substr(Colon + 1); }
			if (Name == Tag)
			{
				const std::string EndTag = "</" + Full + ">";
				const size_t End = Xml.find(EndTag, Close);
				if (End == std::string::npos) { return false; }
				Out = Xml.substr(Close + 1, End - Close - 1);
				OutEnd = End + EndTag.size();
				return true;
			}
			At = Close + 1;
		}
		return false;
	}

	std::string Escape(const std::string& S)
	{
		std::string Out;
		for (const char C : S)
		{
			if (C == '&') { Out += "&amp;"; }
			else if (C == '<') { Out += "&lt;"; }
			else if (C == '>') { Out += "&gt;"; }
			else { Out += C; }
		}
		return Out;
	}

	std::string HostLine(const std::string& Host, int32 Port)
	{
		return "Host: " + Host + ":" + std::to_string(Port) + "\r\nConnection: close\r\nUser-Agent: BestSlayer UPnP/1.1\r\n";
	}

	/** Appel SOAP ; vrai et le corps de la réponse si la box accepte. */
	bool Call(IBSNetUpnpWire& Wire, const FBSNetGateway& G, const std::string& Action, const std::string& Args, std::string& Out)
	{
		const std::string Body = "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
			"s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + Action + " xmlns:u=\"" + G.Service + "\">" + Args
			+ "</u:" + Action + "></s:Body></s:Envelope>\r\n";
		const std::string Request = "POST " + G.Path + " HTTP/1.1\r\n" + HostLine(G.Host, G.Port)
			+ "Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + G.Service + "#" + Action + "\"\r\nContent-Length: " + std::to_string(Body.size())
			+ "\r\n\r\n" + Body;
		int32 Code = 0;
		return BSNetUpnp::ParseHttp(Wire.Exchange(G.Host, G.Port, Request), Code, Out) && Code == 200;
	}

	int32 OuterOf(const FBSNetGateway& G, int32 Port) { return G.OuterPort > 0 ? G.OuterPort : Port; }

	/** Vrai si la box mène déjà ce port à un autre PC : plusieurs box remplacent alors l'ouverture sans rien dire, et l'autre salon devient injoignable. */
	bool IsTaken(IBSNetUpnpWire& Wire, const FBSNetGateway& G, int32 Port)
	{
		std::string Reply;
		if (!Call(Wire, G, "GetSpecificPortMappingEntry", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(OuterOf(G, Port))
			+ "</NewExternalPort><NewProtocol>UDP</NewProtocol>", Reply)) { return false; } // 714 : libre
		const std::string Client = BSNetUpnp::TagText(Reply, "NewInternalClient");
		return !Client.empty() && (Client != G.LocalAddress || BSNetUpnp::TagText(Reply, "NewInternalPort") != std::to_string(Port));
	}

	bool Map(IBSNetUpnpWire& Wire, const FBSNetGateway& G, int32 Port, const FBSNetConfig& Config, bool* OutConflict = nullptr)
	{
		const std::string P = std::to_string(Port);
		const std::string Outer = std::to_string(OuterOf(G, Port));
		const auto Ask = [&](int32 LeaseS, std::string& Reply)
		{
			return Call(Wire, G, "AddPortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + Outer + "</NewExternalPort><NewProtocol>UDP</NewProtocol>"
				"<NewInternalPort>" + P + "</NewInternalPort><NewInternalClient>" + G.LocalAddress + "</NewInternalClient><NewEnabled>1</NewEnabled>"
				"<NewPortMappingDescription>" + Escape(Config.UpnpDescription) + "</NewPortMappingDescription><NewLeaseDuration>"
				+ std::to_string(LeaseS) + "</NewLeaseDuration>", Reply);
		};
		std::string Reply;
		if (Ask(Config.UpnpLeaseS, Reply)) { return true; }
		// 725 : cette box ne connaît que les ouvertures sans fin. Le jeu la referme en quittant
		if (Reply.find("<errorCode>725<") != std::string::npos && Ask(0, Reply)) { return true; }
		// 718 : port pris
		if (OutConflict) { *OutConflict = Reply.find("<errorCode>718<") != std::string::npos; }
		return false;
	}
}

std::vector<std::string> BSNetUpnp::SearchMessages(int32 WaitS)
{
	std::vector<std::string> Out;
	for (const char* Target : {"urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
		"urn:schemas-upnp-org:service:WANIPConnection:1"})
	{
		Out.push_back(std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: ")
			+ std::to_string(FMath::Clamp(WaitS, 1, 5)) + "\r\nST: " + Target + "\r\n\r\n");
	}
	return Out;
}

std::string BSNetUpnp::LocationOf(const FBSNetUpnpAnswer& Answer)
{
	if (Answer.Text.compare(0, 5, "HTTP/") != 0 || Answer.Text.find(" 200") == std::string::npos) { return std::string(); }
	const std::string Target = BSNetUpnpImpl::Header(Answer.Text, "st");
	if (Target.find("InternetGatewayDevice") == std::string::npos && Target.find("WANIPConnection") == std::string::npos) { return std::string(); }
	const std::string Location = BSNetUpnpImpl::Header(Answer.Text, "location");
	std::string Host, Path;
	int32 Port = 0;
	// Une machine du réseau ne peut pas envoyer le jeu parler à une autre
	return ParseUrl(Location, Host, Port, Path) && Host == Answer.From && BSNetUpnpImpl::IsLan(Host) ? Location : std::string();
}

bool BSNetUpnp::ParseUrl(const std::string& Url, std::string& OutHost, int32& OutPort, std::string& OutPath)
{
	if (BSNetUpnpImpl::Lower(Url.substr(0, 7)) != "http://" || !BSNetUpnpImpl::IsPlain(Url)) { return false; }
	const size_t Slash = Url.find('/', 7);
	const std::string Place = Url.substr(7, Slash == std::string::npos ? std::string::npos : Slash - 7);
	const size_t Colon = Place.find(':');
	OutHost = Place.substr(0, Colon);
	OutPort = Colon == std::string::npos ? 80 : BSNetUpnpImpl::Number(Place.substr(Colon + 1), 65535);
	OutPath = Slash == std::string::npos ? std::string("/") : Url.substr(Slash);
	return !OutHost.empty() && OutPort > 0;
}

std::string BSNetUpnp::TagText(const std::string& Xml, const std::string& Tag)
{
	std::string Out;
	size_t End = 0;
	return BSNetUpnpImpl::Element(Xml, Tag, 0, Out, End) ? BSNetUpnpImpl::Trim(Out) : std::string();
}

bool BSNetUpnp::FindService(const std::string& Xml, const std::string& Location, FBSNetGateway& Out)
{
	std::string Host, Path;
	int32 Port = 0;
	if (!ParseUrl(Location, Host, Port, Path)) { return false; }
	std::string Entry;
	size_t At = 0;
	int32 Best = 0;
	while (BSNetUpnpImpl::Element(Xml, "service", At, Entry, At))
	{
		const std::string Type = TagText(Entry, "serviceType");
		std::string Control = TagText(Entry, "controlURL");
		// La fibre et le câble d'abord ; PPP (vieil ADSL) seulement à défaut
		const int32 Rank = Type.find(":WANIPConnection:") != std::string::npos ? 2 : (Type.find(":WANPPPConnection:") != std::string::npos ? 1 : 0);
		if (Rank <= Best || !BSNetUpnpImpl::IsPlain(Type) || !BSNetUpnpImpl::IsPlain(Control)) { continue; }
		std::string ToHost = Host, ToPath;
		int32 ToPort = Port;
		if (BSNetUpnpImpl::Lower(Control.substr(0, 7)) == "http://")
		{
			if (!ParseUrl(Control, ToHost, ToPort, ToPath) || ToHost != Host) { continue; }
		}
		else if (Control[0] == '/') { ToPath = Control; }
		else { ToPath = Path.substr(0, Path.rfind('/') + 1) + Control; }
		Best = Rank;
		Out.Host = ToHost;
		Out.Port = ToPort;
		Out.Path = ToPath;
		Out.Service = Type;
	}
	return Best > 0;
}

bool BSNetUpnp::IsHttpComplete(const std::string& Raw)
{
	const size_t Head = Raw.find("\r\n\r\n");
	if (Head == std::string::npos) { return false; }
	if (BSNetUpnpImpl::Lower(BSNetUpnpImpl::Header(Raw, "transfer-encoding")) == "chunked") { return Raw.find("\r\n0\r\n", Head) != std::string::npos; }
	const int32 Length = BSNetUpnpImpl::Number(BSNetUpnpImpl::Header(Raw, "content-length"), AnswerMax);
	return Length >= 0 && Raw.size() >= Head + 4 + static_cast<size_t>(Length);
}

bool BSNetUpnp::ParseHttp(const std::string& Raw, int32& OutCode, std::string& OutBody)
{
	const size_t Head = Raw.find("\r\n\r\n");
	const size_t Space = Raw.find(' ');
	if (Raw.compare(0, 5, "HTTP/") != 0 || Head == std::string::npos || Space == std::string::npos || Space > Head) { return false; }
	OutCode = BSNetUpnpImpl::Number(Raw.substr(Space + 1, 3), 999);
	OutBody = Raw.substr(Head + 4);
	if (BSNetUpnpImpl::Lower(BSNetUpnpImpl::Header(Raw, "transfer-encoding")) != "chunked") { return OutCode > 0; }
	std::string Whole;
	size_t At = 0;
	while (true)
	{
		const size_t Line = OutBody.find("\r\n", At);
		if (Line == std::string::npos) { return false; }
		const std::string Size = OutBody.substr(At, Line - At);
		const int32 Bytes = BSNetUpnpImpl::Number(BSNetUpnpImpl::Trim(Size.substr(0, Size.find(';'))), AnswerMax, 16);
		if (Bytes < 0 || Line + 2 + static_cast<size_t>(Bytes) > OutBody.size()) { return false; }
		if (Bytes == 0) { break; }
		Whole += OutBody.substr(Line + 2, static_cast<size_t>(Bytes));
		At = Line + 2 + static_cast<size_t>(Bytes) + 2;
	}
	OutBody = Whole;
	return OutCode > 0;
}

FBSNetUpnpResult BSNetUpnp::Open(IBSNetUpnpWire& Wire, int32 Port, const FBSNetConfig& Config)
{
	FBSNetUpnpResult Out;
	std::vector<std::string> Seen;
	for (const FBSNetUpnpAnswer& Answer : Wire.Discover(SearchMessages(1), Config.UpnpDiscoverMs))
	{
		const std::string Location = LocationOf(Answer);
		bool bKnown = Location.empty();
		for (const std::string& Old : Seen) { bKnown |= Old == Location; }
		if (bKnown) { continue; }
		Seen.push_back(Location);
		std::string Host, Path, Xml;
		int32 HttpPort = 0, Code = 0;
		FBSNetGateway Found;
		if (!ParseUrl(Location, Host, HttpPort, Path)
			|| !ParseHttp(Wire.Exchange(Host, HttpPort, "GET " + Path + " HTTP/1.1\r\n" + BSNetUpnpImpl::HostLine(Host, HttpPort) + "\r\n"), Code, Xml)
			|| Code != 200 || !FindService(Xml, Location, Found))
		{
			continue;
		}
		Found.LocalAddress = Answer.LocalAddress;
		Out.Gateway = Found;
		break;
	}
	if (!Out.Gateway.IsValid()) { return Out; }

	std::string Reply;
	const std::string External = BSNetUpnpImpl::Call(Wire, Out.Gateway, "GetExternalIPAddress", std::string(), Reply) ? TagText(Reply, "NewExternalIPAddress") : std::string();
	const FString Address(External.c_str());
	switch (BSNetAddress::KindOf(Address))
	{
	case BSNetAddress::EKind::Tunnel: Out.Nat = EBSNetNat::Cgnat; return Out;
	case BSNetAddress::EKind::Private:
	case BSNetAddress::EKind::Loopback:
	case BSNetAddress::EKind::LinkLocal: Out.Nat = EBSNetNat::DoubleNat; return Out;
	case BSNetAddress::EKind::Public: break;
	default: Out.Nat = EBSNetNat::Failed; return Out;
	}
	// Box pas encore connectée à Internet
	Out.Nat = EBSNetNat::Failed;
	if (External == "0.0.0.0") { return Out; }
	std::vector<int32> Tries{Port};
	for (int32 I = 0; I < BSNetCode::Ports; ++I)
	{
		if (Config.Port + I != Port) { Tries.push_back(Config.Port + I); }
	}
	for (const int32 Outer : Tries)
	{
		Out.Gateway.OuterPort = Outer;
		if (BSNetUpnpImpl::IsTaken(Wire, Out.Gateway, Port)) { continue; }
		bool bConflict = false;
		if (BSNetUpnpImpl::Map(Wire, Out.Gateway, Port, Config, &bConflict))
		{
			Out.Nat = EBSNetNat::Open;
			Out.PublicAddress = Address;
			break;
		}
		if (!bConflict) { break; } // refus d'une autre sorte : les autres ports auraient le même
	}
	return Out;
}

bool BSNetUpnp::Renew(IBSNetUpnpWire& Wire, const FBSNetGateway& Gateway, int32 Port, const FBSNetConfig& Config)
{
	return Gateway.IsValid() && BSNetUpnpImpl::Map(Wire, Gateway, Port, Config);
}

bool BSNetUpnp::Close(IBSNetUpnpWire& Wire, const FBSNetGateway& Gateway, int32 Port)
{
	std::string Reply;
	return Gateway.IsValid() && BSNetUpnpImpl::Call(Wire, Gateway, "DeletePortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>"
		+ std::to_string(BSNetUpnpImpl::OuterOf(Gateway, Port)) + "</NewExternalPort><NewProtocol>UDP</NewProtocol>", Reply);
}

FString BSNetUpnp::TextKey(EBSNetNat Nat)
{
	switch (Nat)
	{
	case EBSNetNat::Searching: return TEXT("net.nat.searching");
	case EBSNetNat::Open: return TEXT("net.nat.open");
	case EBSNetNat::Cgnat: return TEXT("net.nat.cgnat");
	case EBSNetNat::DoubleNat: return TEXT("net.nat.double_nat");
	case EBSNetNat::NoUpnp: return TEXT("net.nat.no_upnp");
	case EBSNetNat::Failed: return TEXT("net.nat.failed");
	default: return FString();
	}
}
