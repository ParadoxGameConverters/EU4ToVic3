#include "CountryTierMapping.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

mappers::CountryTierMapping::CountryTierMapping(std::istream& theStream, std::string theName): name(std::move(theName))
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::CountryTierMapping::registerKeys()
{
	registerKeyword("size", [this](std::istream& theStream) {
		size = commonItems::getInt(theStream);
	});
	registerKeyword("size_provinces", [this](std::istream& theStream) {
		sizeProvinces = commonItems::getInt(theStream);
	});
	registerKeyword("rank", [this](std::istream& theStream) {
		rank = commonItems::getInt(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::optional<std::string> mappers::CountryTierMapping::matchTier(const int incRank, const size_t incSize, const std::optional<int> incProvinces) const
{
	if (size && incSize > *size)
		return std::nullopt;
	// Countries without land have no provinces to count.
	if (sizeProvinces && (!incProvinces || *incProvinces > *sizeProvinces))
		return std::nullopt;
	if (incRank > rank)
		return std::nullopt;
	return name;
}
