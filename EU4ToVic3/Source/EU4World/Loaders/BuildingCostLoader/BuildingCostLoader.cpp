#include "BuildingCostLoader.h"
#include "BuildingCost.h"
#include "CommonFunctions.h"
#include "CommonRegexes.h"
#include "OSCompatibilityLayer.h"
#include <filesystem>
#include <ranges>

void EU4::BuildingCostLoader::loadBuildingCosts(const commonItems::ModFilesystem& modFS)
{
	registerKeys();

	for (const auto& file: modFS.GetAllFilesInFolder("common/buildings"))
	{
		if (file.extension() != ".txt")
			continue;
		parseFile(file);
	}

	clearRegisteredKeywords();
}

void EU4::BuildingCostLoader::loadBuildingCosts(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void EU4::BuildingCostLoader::registerKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& buildingName, std::istream& theStream) {
		const BuildingCost building(theStream);
		buildingCosts.emplace(buildingName, building.getCost());
		if (building.isManufactory())
			manufactories.emplace(buildingName);
	});
}

std::optional<double> EU4::BuildingCostLoader::getBuildingCost(const std::string& buildingName) const
{
	const auto& building = buildingCosts.find(buildingName);
	if (building == buildingCosts.end())
		return std::nullopt;
	// Manufactories without a cost of their own cost as much as the generic one.
	if (building->second <= 0 && isManufactory(buildingName) && buildingCosts.contains("manufactory"))
		return buildingCosts.at("manufactory");
	return building->second;
}
