#ifndef VANILLA_BUILDING_LOADER_H
#define VANILLA_BUILDING_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"

namespace V3
{
class VanillaBuildingLoader: commonItems::parser
{
  public:
	VanillaBuildingLoader() = default;
	void loadVanillaBuildings(const commonItems::ModFilesystem& modFS);
	void loadVanillaBuildings(std::istream& theStream); // for testing

	[[nodiscard]] const auto& getBuildingElements() const { return buildingElements; }
	[[nodiscard]] const auto& getBuildingLevels() const { return buildingLevels; }

  private:
	void registerKeys();
	parser stateParser;

	std::map<std::string, std::map<std::string, std::vector<std::string>>> buildingElements;
	std::map<std::string, std::map<std::string, int>> buildingLevels; // state -> building -> levels
};
} // namespace V3
#endif // VANILLA_BUILDING_LOADER_H