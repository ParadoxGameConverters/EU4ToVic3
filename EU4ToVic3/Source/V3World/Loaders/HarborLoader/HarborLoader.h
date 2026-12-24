#ifndef HARBOR_LOADER_H
#define HARBOR_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <set>
#include <string>

/* common/travel_network/naval_network.txt: the nodes ships travel by, at sea and in harbors.
 *		nodes={ { province=x26CAFC x=2564 y=75 type=sea } { province=x0A1B2C x=2600 y=80 type=harbor } ... }
 *		connections={ { from=0 to=1 } ... }
 * We keep the provinces with a harbor. Armies go to sea from those.
 */

namespace V3
{
class HarborLoader: commonItems::parser
{
  public:
	HarborLoader() = default;

	void loadHarbors(const commonItems::ModFilesystem& modFS);
	void loadHarbors(std::istream& theStream);
	[[nodiscard]] const auto& getHarborProvinces() const { return harborProvinces; }

  private:
	void registerKeys();

	parser nodeParser;
	std::string nodeProvince;
	std::string nodeType;

	std::set<std::string> harborProvinces; // in xA2345A format
};
} // namespace V3
#endif // HARBOR_LOADER_H
