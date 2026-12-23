#include "Core/BSContentHash.h"
#include "Core/BSSaveJson.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace BSContentHashDetail
{
	bool HasSchema(const FBSSaveValue& V)
	{
		const FBSSaveValue& Schema = V["schema_version"];
		return Schema.IsNumber() && Schema.AsDouble() == std::floor(Schema.AsDouble());
	}

	std::string UnixLines(const std::string& Text)
	{
		std::string Out;
		Out.reserve(Text.size());
		for (size_t I = 0; I < Text.size(); ++I)
		{
			if (Text[I] != '\r' || I + 1 >= Text.size() || Text[I + 1] != '\n')
			{
				Out.push_back(Text[I]);
			}
		}
		return Out;
	}
}

FBSContentStamp BSContentHash::Compute(const std::function<bool(const std::string&, std::string&)>& ReadFile)
{
	using namespace BSContentHashDetail;
	FBSContentStamp Out;
	std::string Text;
	FBSSaveValue Manifest;
	if (!ReadFile(ManifestName, Text) || !BSSaveJson::Parse(Text, Manifest) || !Manifest["files"].IsObject())
	{
		return Out;
	}
	Out.DataVersion = Manifest["data_version"].AsInt();
	const FBSSaveValue& Files = Manifest["files"];
	std::vector<std::string> Domains;
	for (int32 I = 0; I < Files.Num(); ++I)
	{
		Domains.push_back(Files.KeyAt(I));
	}
	std::sort(Domains.begin(), Domains.end());
	std::string Bytes;
	for (const std::string& Domain : Domains)
	{
		FBSSaveValue Data;
		if (ReadFile(Files[Domain].AsText(), Text) && BSSaveJson::Parse(Text, Data) && HasSchema(Data))
		{
			Bytes += Domain;
			Bytes += UnixLines(Text);
		}
	}
	Out.Hash = BSSaveJson::Sha256Hex(Bytes);
	return Out;
}
