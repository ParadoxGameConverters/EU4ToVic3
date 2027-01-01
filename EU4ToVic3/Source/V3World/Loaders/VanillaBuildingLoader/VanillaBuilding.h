#ifndef VANILLA_BUILDING_H
#define VANILLA_BUILDING_H
#include "Parser.h"

namespace V3
{
/* create_building = {
 *		building = "building_textile_mill"
 *		add_ownership = {
 *			building = { type = "building_textile_mill" country = "c:SWE" levels = 3 region = "STATE_SVEALAND" }
 *		}
 *		reserves = 1
 * }
 * Buildings nobody owns have a level = 3 instead.
 */
class VanillaBuilding: commonItems::parser
{
  public:
	VanillaBuilding() = default;
	explicit VanillaBuilding(std::istream& theStream);

	[[nodiscard]] const auto& getName() const { return name; }
	[[nodiscard]] auto getLevel() const { return level; }

  private:
	void registerKeys();
	parser ownershipParser;
	parser shareParser;

	std::string name;
	int level = 0;
};
} // namespace V3
#endif // VANILLA_BUILDING_H
