#ifndef POLITICAL_DEFINES_LOADER_H
#define POLITICAL_DEFINES_LOADER_H
#include "Parser.h"
#include <set>

/* political_defines.txt: what the political side of the conversion goes by. The defaults are the file's values, so that a missing key
 * changes nothing.
 */

namespace V3
{
class PoliticalDefinesLoader: commonItems::parser
{
  public:
	PoliticalDefinesLoader() = default;

	void loadPoliticalDefines(const std::filesystem::path& filePath);
	void loadPoliticalDefines(std::istream& theStream);

	[[nodiscard]] const auto& getFranchiseLaws() const { return franchiseLaws; }
	[[nodiscard]] const auto& getElectingParliamentCultures() const { return electingParliamentCultures; }
	[[nodiscard]] const auto& getElectedRulerInterestGroup() const { return electedRulerInterestGroup; }
	[[nodiscard]] const auto& getTribalGovernments() const { return tribalGovernments; }
	[[nodiscard]] const auto& getTribalStateReforms() const { return tribalStateReforms; }
	[[nodiscard]] auto getMostCountries() const { return mostCountries; }

  private:
	void registerKeys();

	std::set<std::string> franchiseLaws =
		 {"law_census_voting", "law_labour_suffrage", "law_landed_voting", "law_single_party_state", "law_universal_suffrage", "law_wealth_voting"};
	std::set<std::string> electingParliamentCultures = {"yankee", "dixie", "afro_american", "cajun"};
	std::string electedRulerInterestGroup = "ig_landowners";
	std::set<std::string> tribalGovernments = {"tribal", "native"};
	std::set<std::string> tribalStateReforms = {"steppe_horde", "great_mongol_state_reform", "tribe_becomes_horde_reform"};
	int mostCountries = 440;
};
} // namespace V3

#endif // POLITICAL_DEFINES_LOADER_H
