#ifndef COLONIAL_TAG_MAPPER_H
#define COLONIAL_TAG_MAPPER_H
#include "ColonialTagMapping.h"
#include "Parser.h"
#include <filesystem>
#include <vector>

namespace V3
{
class ClayManager;
}
namespace mappers
{
class ColonialTagMapper: commonItems::parser
{
  public:
	ColonialTagMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);

	[[nodiscard]] std::optional<std::string> matchColonialTag(const V3::Country& country,
		 const ColonialRegionMapper& colonialRegionMapper,
		 const V3::ClayManager& clayManager) const;

	// Every tag a colony could go by, best first: rules its capital matches, in file order, then rules for where most of its land is. A colony
	// whose favorite is taken by a bigger sibling can still be someone.
	[[nodiscard]] std::vector<std::string> getColonialTagCandidates(const V3::Country& country,
		 const ColonialRegionMapper& colonialRegionMapper,
		 const V3::ClayManager& clayManager) const;

  private:
	void registerKeys();
	static void addCandidate(std::vector<std::string>& candidates, const std::string& candidate);

	std::vector<ColonialTagMapping> colonialTagMappings;
	std::set<std::string> knownColonialTags;
};
} // namespace mappers

#endif // COLONIAL_TAG_MAPPER_H