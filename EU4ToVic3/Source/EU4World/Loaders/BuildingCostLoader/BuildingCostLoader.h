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

  private:
	void registerKeys();

	std::map<std::string, double> buildingCosts;
	std::set<std::string> manufactories; // Those without a cost of their own, they cost as much as the generic manufactory.
};
} // namespace EU4

#endif // BUILDING_COST_LOADER