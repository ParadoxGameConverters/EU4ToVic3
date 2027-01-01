#ifndef BUILDING_COST_LOADER
#define BUILDING_COST_LOADER
#include "BuildingCostLoader.h"
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <map>
#include <optional>
#include <set>

namespace EU4
{
class BuildingCostLoader: commonItems::parser
{
  public:
	BuildingCostLoader() = default;

	void loadBuildingCosts(const commonItems::ModFilesystem& modFS);
	void loadBuildingCosts(std::istream& theStream);

	[[nodiscard]] std::optional<double> getBuildingCost(const std::string& buildingName) const;
	[[nodiscard]] bool isManufactory(const std::string& buildingName) const { return manufactories.contains(buildingName); }

  private:
	void registerKeys();

	std::map<std::string, double> buildingCosts;
	std::set<std::string> manufactories;
};
} // namespace EU4

#endif // BUILDING_COST_LOADER