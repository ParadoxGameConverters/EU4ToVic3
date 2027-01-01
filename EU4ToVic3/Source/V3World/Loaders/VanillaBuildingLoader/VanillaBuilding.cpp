#include "VanillaBuilding.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

V3::VanillaBuilding::VanillaBuilding(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void V3::VanillaBuilding::registerKeys()
{
	registerKeyword("building", [this](std::istream& theStream) {
		name = commonItems::getString(theStream);
	});
	registerKeyword("level", [this](std::istream& theStream) {
		level += commonItems::getInt(theStream);
	});
	registerKeyword("add_ownership", [this](std::istream& theStream) {
		ownershipParser.parseStream(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	ownershipParser.registerRegex("building|country|company", [this](const std::string& ownerType, std::istream& theStream) {
		shareParser.parseStream(theStream);
	});
	ownershipParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	shareParser.registerKeyword("levels", [this](std::istream& theStream) {
		level += commonItems::getInt(theStream);
	});
	shareParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
