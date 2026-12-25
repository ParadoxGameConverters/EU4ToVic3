#ifndef TREATY_ARTICLE_DEFINITION_H
#define TREATY_ARTICLE_DEFINITION_H
#include "Parser.h"
#include <set>

/* A Vic3 treaty article (common/treaty_articles): mutual or directed, the articles it can't share a treaty with, and the DLC features
 * it asks for anywhere in it (has_dlc_feature), any one of which will do.
 */

namespace V3
{
class TreatyArticleDefinition: commonItems::parser
{
  public:
	TreatyArticleDefinition() = default;
	explicit TreatyArticleDefinition(std::istream& theStream);

	[[nodiscard]] bool isMutual() const { return mutual; }
	[[nodiscard]] const auto& getMutualExclusions() const { return mutualExclusions; }
	[[nodiscard]] const auto& getDLCFeatures() const { return dlcFeatures; }

  private:
	void registerKeys();
	[[nodiscard]] static std::set<std::string> scanDLCFeatures(const std::string& item);

	bool mutual = false;
	std::set<std::string> mutualExclusions;
	std::set<std::string> dlcFeatures;
};
} // namespace V3

#endif // TREATY_ARTICLE_DEFINITION_H
