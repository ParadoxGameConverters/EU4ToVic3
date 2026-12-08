#ifndef COLONIAL_REGION_LOADER
#define COLONIAL_REGION_LOADER
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <map>
#include <set>

namespace EU4
{
class ColonialRegionLoader: commonItems::parser
{
  public:
	ColonialRegionLoader() = default;

	void loadColonialRegions(std::istream& theStream);
	void loadColonialRegions(const commonItems::ModFilesystem& modFS);

	[[nodiscard]] std::optional<std::string> getColonialRegionForProvince(int province) const;
	[[nodiscard]] const auto& getColonialNameKeys() const { return colonialNameKeys; } // every region's, all in one bag.

  private:
	void registerKeys();

	std::map<int, std::string> provinceToColonialRegions;
	std::set<std::string> colonialNameKeys;
};
} // namespace EU4

#endif // COLONIAL_REGION_LOADER