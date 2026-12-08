#include "ColonialRegion.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

EU4::ColonialRegion::ColonialRegion(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void EU4::ColonialRegion::registerKeys()
{
	registerKeyword("provinces", [this](std::istream& theStream) {
		provinces = commonItems::getInts(theStream);
	});
	registerKeyword("names", [this](std::istream& theStream) {
		// names = { trigger = { ... } name = "COLONIAL_ALASKA_Alaska" } - the loc keys EU4 picks a new colony's name from.
		commonItems::parser namesParser;
		namesParser.registerKeyword("name", [this](std::istream& theStream) {
			nameKeys.emplace(commonItems::getString(theStream));
		});
		namesParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		namesParser.parseStream(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
