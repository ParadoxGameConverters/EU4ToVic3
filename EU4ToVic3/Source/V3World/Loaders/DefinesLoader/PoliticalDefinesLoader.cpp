#include "PoliticalDefinesLoader.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

void V3::PoliticalDefinesLoader::loadPoliticalDefines(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Loading political defines.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
}

void V3::PoliticalDefinesLoader::loadPoliticalDefines(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void V3::PoliticalDefinesLoader::registerKeys()
{
	registerKeyword("franchise_laws", [this](std::istream& theStream) {
		const auto& laws = commonItems::getStrings(theStream);
		franchiseLaws = {laws.begin(), laws.end()};
	});
	registerKeyword("electing_parliament_cultures", [this](std::istream& theStream) {
		const auto& cultures = commonItems::getStrings(theStream);
		electingParliamentCultures = {cultures.begin(), cultures.end()};
	});
	registerKeyword("elected_ruler_interest_group", [this](std::istream& theStream) {
		electedRulerInterestGroup = commonItems::getString(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
