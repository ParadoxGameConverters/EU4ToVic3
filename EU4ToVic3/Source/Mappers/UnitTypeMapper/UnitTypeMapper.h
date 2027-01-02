#ifndef UNIT_TYPE_MAPPER_H
#define UNIT_TYPE_MAPPER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <filesystem>
#include <map>
#include <optional>
#include <set>

/* EU4 unit types (infantry, cavalry, artillery, heavy_ship, light_ship, galley, transport) to Vic3 combat unit and ship types, best
 * first. A country gets the first one it has the technology for, so the last one of each link should need none. We read the
 * technologies and ship crews from Vic3's own combat_unit_types and ship_types, so the configurable needs no upkeep when Paradox
 * moves them around.
 */

namespace mappers
{
class UnitTypeMapper: commonItems::parser
{
  public:
	UnitTypeMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);
	void loadVic3UnitTypes(const commonItems::ModFilesystem& modFS);
	void loadVic3UnitTypes(std::istream& theStream);

	[[nodiscard]] std::optional<std::string> matchUnitType(const std::string& eu4Category, const std::set<std::string>& techs) const;
	[[nodiscard]] int getCrew(const std::string& shipType) const;										 // sailors a ship needs, 0 for anything that isn't one
	[[nodiscard]] const auto& getBattalionsPerMillion() const { return battalionsPerMillion; } // the most a country raises, no limit if empty
	[[nodiscard]] const auto& getMappings() const { return mappings; }

  private:
	void registerKeys();
	void registerVic3Keys();

	std::optional<double> battalionsPerMillion;
	std::map<std::string, std::vector<std::string>> mappings;			  // eu4 category -> vic3 types, best first
	std::map<std::string, std::set<std::string>> unlockingTechnologies; // vic3 type -> any of these unlocks it
	std::map<std::string, int> crews;											  // ship type -> sailors
};
} // namespace mappers

#endif // UNIT_TYPE_MAPPER_H
