#include "VanillaBuildingLoader.h"
#include "CommonFunctions.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"
#include "VanillaBuildingEntries.h"

void V3::VanillaBuildingLoader::loadVanillaBuildings(const commonItems::ModFilesystem& modFS)
{
	registerKeys();
	for (const auto& fileName: modFS.GetAllFilesInFolder("common/history/buildings"))
	{
		if (fileName.extension() == ".txt")
			parseFile(fileName);
	}
	clearRegisteredKeywords();
}

void V3::VanillaBuildingLoader::loadVanillaBuildings(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void V3::VanillaBuildingLoader::registerKeys()
{
	registerKeyword("BUILDINGS", [this](std::istream& theStream) {
		stateParser.parseStream(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	stateParser.registerRegex(R"([s,S]:\w+)", [this](const std::string& stateName, std::istream& theStream) {
		const auto activeState = stateName.substr(2, stateName.size());
		const VanillaBuildingEntries entries(theStream);
		buildingElements[activeState] = entries.getBuildingElements();
		buildingLevels[activeState] = entries.getBuildingLevels();
	});
	stateParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
