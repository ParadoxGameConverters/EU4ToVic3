#include "BuildingCost.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

EU4::BuildingCost::BuildingCost(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void EU4::BuildingCost::registerKeys()
{
	registerSetter("cost", cost);
	registerKeyword("manufactory", [this](std::istream& theStream) {
		commonItems::ignoreItem("manufactory", theStream); // Trade goods it's built for.
		manufactory = true;
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
