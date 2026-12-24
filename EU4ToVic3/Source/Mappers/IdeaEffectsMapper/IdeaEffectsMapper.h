#ifndef IDEA_EFFECTS_MAPPER_H
#define IDEA_EFFECTS_MAPPER_H
#include "IdeaEffectsMapping.h"
#include "Parser.h"
#include <filesystem>
#include <optional>

namespace mappers
{
struct IdeaEffect
{
	[[nodiscard]] auto getTechMod() const { return adm + dip + mil; }

	int literacy = 0;
	int adm = 0;
	int dip = 0;
	int mil = 0;
	std::set<std::string> rulingInterestGroups;
	std::optional<std::string> strongestInterestGroup; // the ruling one with the most points, the ruler's own
	std::set<std::string> boostedInterestGroups;
	std::set<std::string> suppressedInterestGroups;
};
class IdeaEffectsMapper: commonItems::parser
{
  public:
	IdeaEffectsMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] IdeaEffect getEffectForIdeas(const std::set<std::string>& ideas) const;

  private:
	void registerKeys();

	std::map<std::string, IdeaEffectsMapping> ideaEffects; // idea->effect
};
} // namespace mappers

#endif // IDEA_EFFECTS_MAPPER_H