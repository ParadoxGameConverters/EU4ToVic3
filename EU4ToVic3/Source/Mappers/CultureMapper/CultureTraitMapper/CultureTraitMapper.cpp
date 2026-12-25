#include "CultureTraitMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <ranges>

void mappers::CultureTraitMapper::loadMappingRules(const std::filesystem::path& heritageFilePath,
	 const std::filesystem::path& languageFilePath,
	 const std::filesystem::path& traditionFilePath,
	 const std::filesystem::path& obsessionFilePath)
{
	Log(LogLevel::Info) << "-> Parsing culture trait mapping rules.";
	registerHeritageKeys();
	parseFile(heritageFilePath);
	clearRegisteredKeywords();
	registerLanguageKeys();
	parseFile(languageFilePath);
	clearRegisteredKeywords();
	registerTraditionKeys();
	parseFile(traditionFilePath);
	clearRegisteredKeywords();
	registerObsessionKeys();
	parseFile(obsessionFilePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << heritageMappings.size() + languageMappings.size() + traditionMappings.size() + obsessionMappings.size() << " rules loaded.";
}

void mappers::CultureTraitMapper::loadMappingRules(std::istream& heritageStream,
	 std::istream& languageStream,
	 std::istream& traditionStream,
	 std::istream& obsessionStream)
{
	registerHeritageKeys();
	parseStream(heritageStream);
	clearRegisteredKeywords();
	registerLanguageKeys();
	parseStream(languageStream);
	clearRegisteredKeywords();
	registerTraditionKeys();
	parseStream(traditionStream);
	clearRegisteredKeywords();
	registerObsessionKeys();
	parseStream(obsessionStream);
	clearRegisteredKeywords();
}

void mappers::CultureTraitMapper::registerHeritageKeys()
{
	registerKeyword("link", [this](std::istream& theStream) {
		heritageMappings.emplace_back(CultureTraitMapping(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void mappers::CultureTraitMapper::registerLanguageKeys()
{
	registerKeyword("link", [this](std::istream& theStream) {
		languageMappings.emplace_back(CultureTraitMapping(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void mappers::CultureTraitMapper::registerTraditionKeys()
{
	registerKeyword("link", [this](std::istream& theStream) {
		traditionMappings.emplace_back(CultureTraitMapping(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void mappers::CultureTraitMapper::registerObsessionKeys()
{
	registerKeyword("link", [this](std::istream& theStream) {
		obsessionMappings.emplace_back(CultureTraitMapping(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::optional<mappers::CultureTraitMapping> mappers::CultureTraitMapper::getTraitsForCulture(const std::string& eu4Culture,
	 const std::string& eu4CultureGroup) const
{
	auto toReturn = findMapping(heritageMappings, eu4Culture, eu4CultureGroup);
	if (!toReturn)
		return std::nullopt; // We found nothing, bail.

	// We found something, let's fill up the language, traditions and obsessions (if any).
	if (const auto& languageMatch = findMapping(languageMappings, eu4Culture, eu4CultureGroup); languageMatch)
		toReturn->setLanguage(languageMatch->getLanguage());
	else
	{
		Log(LogLevel::Warning) << "EU4 Culture " << eu4Culture << " from " << eu4CultureGroup
									  << " has no language mapped in culture_trait_language_map.txt! This is severely bad. Fix this asap! Assigning ... GREEK.";
		toReturn->setLanguage("language_greek");
	}
	if (const auto& traditionMatch = findMapping(traditionMappings, eu4Culture, eu4CultureGroup); traditionMatch)
		toReturn->setTraditions(traditionMatch->getTraditions());
	if (const auto& obsessionMatch = findMapping(obsessionMappings, eu4Culture, eu4CultureGroup); obsessionMatch)
		toReturn->setObsessions(obsessionMatch->getObsessions());
	return toReturn;
}

std::optional<mappers::CultureTraitMapping> mappers::CultureTraitMapper::findMapping(const std::vector<CultureTraitMapping>& mappings,
	 const std::string& eu4Culture,
	 const std::string& eu4CultureGroup)
{
	// Cultures go before groups. If several links fit, the last one counts.
	for (const auto& mapping: mappings | std::views::reverse)
		if (!eu4Culture.empty() && mapping.getCultures().contains(eu4Culture))
			return mapping;
	for (const auto& mapping: mappings | std::views::reverse)
		if (!eu4CultureGroup.empty() && mapping.getCultureGroups().contains(eu4CultureGroup))
			return mapping;
	return std::nullopt;
}
