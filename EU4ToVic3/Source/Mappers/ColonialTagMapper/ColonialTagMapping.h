#ifndef COLONIAL_TAG_MAPPING_H
#define COLONIAL_TAG_MAPPING_H
#include "Parser.h"
#include <set>
#include <vector>

namespace V3
{
class Country;
class ClayManager;
} // namespace V3
namespace mappers
{
class ColonialRegionMapper;
class ColonialTagMapping: commonItems::parser
{
  public:
	ColonialTagMapping() = default;
	explicit ColonialTagMapping(std::istream& theStream);

	[[nodiscard]] std::optional<std::string> matchColonialTag(const V3::Country& country,
		 const ColonialRegionMapper& colonialRegionMapper,
		 const V3::ClayManager& clayManager) const;
	[[nodiscard]] std::optional<std::string> matchColonialTagByLand(const V3::Country& country, const V3::ClayManager& clayManager) const;
	[[nodiscard]] const auto& getTag() const { return tag; }

  private:
	void registerKeys();
	[[nodiscard]] std::optional<std::string> matchByCapital(const V3::Country& country, const V3::ClayManager& clayManager) const;
	[[nodiscard]] std::optional<std::string> matchByWholeRegion(const V3::Country& country,
		 const ColonialRegionMapper& colonialRegionMapper,
		 const V3::ClayManager& clayManager) const;
	[[nodiscard]] std::optional<std::set<std::string>> getRequiredStates(const ColonialRegionMapper& colonialRegionMapper,
		 const V3::ClayManager& clayManager) const;
	[[nodiscard]] bool regionsHoldState(const std::string& stateName, const V3::ClayManager& clayManager) const;
	[[nodiscard]] std::string describeRegions() const;

	std::vector<std::string> regions; // a link may list several, the east coast is no single Vic3 region
	std::string aloneName;
	std::string tag;
};
} // namespace mappers

#endif // COLONIAL_TAG_MAPPING_H