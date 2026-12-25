#include "TreatyArticleLoader.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

void V3::TreatyArticleLoader::loadTreatyArticles(const commonItems::ModFilesystem& modFS)
{
	Log(LogLevel::Info) << "-> Loading treaty articles.";
	registerKeys();
	for (const auto& fileName: modFS.GetAllFilesInFolder("common/treaty_articles"))
		if (fileName.extension() == ".txt")
			parseFile(fileName);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Loaded " << treatyArticles.size() << " treaty articles.";
}

void V3::TreatyArticleLoader::loadTreatyArticles(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void V3::TreatyArticleLoader::registerKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& article, std::istream& theStream) {
		treatyArticles.insert_or_assign(article, TreatyArticleDefinition(theStream)); // Mods override.
	});
}
