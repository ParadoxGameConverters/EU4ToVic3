#ifndef TREATY_ARTICLE_LOADER_H
#define TREATY_ARTICLE_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include "TreatyArticleDefinition.h"
#include <map>

namespace V3
{
class TreatyArticleLoader: commonItems::parser
{
  public:
	TreatyArticleLoader() = default;
	void loadTreatyArticles(const commonItems::ModFilesystem& modFS);
	void loadTreatyArticles(std::istream& theStream);

	[[nodiscard]] const auto& getTreatyArticles() const { return treatyArticles; }
	[[nodiscard]] bool isTreatyArticle(const std::string& article) const { return treatyArticles.contains(article); }

  private:
	void registerKeys();

	std::map<std::string, TreatyArticleDefinition> treatyArticles;
};
} // namespace V3

#endif // TREATY_ARTICLE_LOADER_H
