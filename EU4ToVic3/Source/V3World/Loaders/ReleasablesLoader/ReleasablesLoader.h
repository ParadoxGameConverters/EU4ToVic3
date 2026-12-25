#ifndef RELEASABLES_LOADER_H
#define RELEASABLES_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <set>

/* common/country_creation: which countries can be released, and with what land. We don't replace those files, so whatever the game can
 * release, it still can after the conversion. We only need to know who that is:
 *		ICL = { states = { STATE_ICELAND } ai_will_do = { always = no } }
 */

namespace V3
{
class ReleasablesLoader: commonItems::parser
{
  public:
	ReleasablesLoader() = default;
	void loadReleasables(const commonItems::ModFilesystem& modFS);
	void loadReleasables(std::istream& theStream);

	[[nodiscard]] const auto& getReleasables() const { return releasables; } // tags

  private:
	void registerKeys();

	std::set<std::string> releasables;
};
} // namespace V3
#endif // RELEASABLES_LOADER_H
