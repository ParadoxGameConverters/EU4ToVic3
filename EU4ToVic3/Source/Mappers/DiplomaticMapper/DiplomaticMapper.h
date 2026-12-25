#ifndef DIPLOMATIC_MAPPER_H
#define DIPLOMATIC_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <set>

namespace mappers
{
class DiplomaticMapper: commonItems::parser
{
  public:
	DiplomaticMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);

	[[nodiscard]] std::optional<std::string> getAgreementType(const std::string& agreement) const;
	[[nodiscard]] int getRelationshipBoost(const std::string& agreement) const;
	[[nodiscard]] int getArticleStrength(const std::string& article) const; // 0 is the strongest. Unlisted articles are weaker than all listed.
	[[nodiscard]] const auto& getTreatyBindingYears() const { return treatyBindingYears; }

  private:
	void registerKeys();

	std::map<int, std::set<std::string>> relationshipBoosts;
	std::map<std::string, std::set<std::string>> agreementTypes;
	std::vector<std::string> articleStrength; // strongest first
	int treatyBindingYears = 5;
};
} // namespace mappers

#endif // DIPLOMATIC_MAPPER_H
