#include "TreatyArticleDefinition.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"
#include <regex>

V3::TreatyArticleDefinition::TreatyArticleDefinition(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void V3::TreatyArticleDefinition::registerKeys()
{
	registerKeyword("kind", [this](std::istream& theStream) {
		mutual = commonItems::getString(theStream) == "mutual";
	});
	registerKeyword("mutual_exclusions", [this](std::istream& theStream) {
		for (const auto& article: commonItems::getStrings(theStream))
			mutualExclusions.emplace(article);
	});
	registerKeyword("has_dlc_feature", [this](std::istream& theStream) {
		dlcFeatures.emplace(commonItems::getString(theStream));
	});
	registerRegex(commonItems::catchallRegex, [this](const std::string& unused, std::istream& theStream) {
		const auto features = scanDLCFeatures(commonItems::stringOfItem(theStream).getString());
		dlcFeatures.insert(features.begin(), features.end());
	});
}

std::set<std::string> V3::TreatyArticleDefinition::scanDLCFeatures(const std::string& item)
{
	// Triggers compare with >=, < and != the parser can't read, and we only want has_dlc_feature out of them, at any depth.
	static const std::regex dlcFeature(R"(has_dlc_feature\s*\??=\s*"?([A-Za-z0-9_]+))");
	std::set<std::string> features;
	for (auto match = std::sregex_iterator(item.begin(), item.end(), dlcFeature); match != std::sregex_iterator(); ++match)
		features.emplace((*match)[1].str());
	return features;
}
