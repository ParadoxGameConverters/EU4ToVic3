#include "SecessionNationMapper.h"
#include "ClayManager/ClayManager.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

void mappers::SecessionNationMapper::loadSecessionNations(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Loading secession nation regions.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << recognizedRegions.size() << " recognized regions loaded.";
}

void mappers::SecessionNationMapper::loadSecessionNations(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::SecessionNationMapper::registerKeys()
{
	registerKeyword("recognized", [this](std::istream& theStream) {
		for (const auto& region: commonItems::getStrings(theStream))
			recognizedRegions.emplace(region);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::string_view mappers::SecessionNationMapper::getType(const V3::ClayManager& clayManager, const std::string& state) const
{
	for (const auto& region: recognizedRegions)
		if (clayManager.stateIsInRegion(state, region))
			return "recognized";
	return "unrecognized";
}
