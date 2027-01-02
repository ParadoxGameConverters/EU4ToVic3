#include "UnitTypeMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>
#include <ranges>

void mappers::UnitTypeMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing unit type mapping rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << mappings.size() << " rules loaded.";
}

void mappers::UnitTypeMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::UnitTypeMapper::registerKeys()
{
	registerKeyword("link", [this](std::istream& theStream) {
		std::vector<std::string> categories;
		std::vector<std::string> vic3Types;
		parser linkParser;
		linkParser.registerKeyword("eu4", [&categories](std::istream& stream) {
			categories.emplace_back(commonItems::getString(stream));
		});
		linkParser.registerKeyword("vic3", [&vic3Types](std::istream& stream) {
			vic3Types.emplace_back(commonItems::getString(stream));
		});
		linkParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		linkParser.parseStream(theStream);
		for (const auto& category: categories)
			if (!mappings.contains(category)) // first match wins.
				mappings.emplace(category, vic3Types);
	});
	registerKeyword("battalions_per_million", [this](std::istream& theStream) {
		battalionsPerMillion = commonItems::getDouble(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void mappers::UnitTypeMapper::loadVic3UnitTypes(const commonItems::ModFilesystem& modFS)
{
	registerVic3Keys();
	for (const auto& folder: {"common/combat_unit_types", "common/ship_types"})
		for (const auto& file: modFS.GetAllFilesInFolder(folder))
			if (file.extension() == ".txt")
				parseFile(file);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << unlockingTechnologies.size() << " Vic3 unit and ship types loaded.";
}

void mappers::UnitTypeMapper::loadVic3UnitTypes(std::istream& theStream)
{
	registerVic3Keys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::UnitTypeMapper::registerVic3Keys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& unitType, std::istream& theStream) {
		std::set<std::string> techs;
		int crew = 0;
		parser modifierParser;
		modifierParser.registerKeyword("ship_crew_max_add", [&crew](std::istream& stream) {
			crew = commonItems::getInt(stream);
		});
		modifierParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		parser unitParser;
		unitParser.registerKeyword("modifier", [&modifierParser](std::istream& stream) {
			modifierParser.parseStream(stream);
		});
		unitParser.registerKeyword("unlocking_technologies", [&techs](std::istream& stream) {
			for (const auto& tech: commonItems::getStrings(stream))
				techs.emplace(tech);
		});
		unitParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		unitParser.parseStream(theStream);
		unlockingTechnologies[unitType] = techs; // Mods override.
		crews[unitType] = crew;
	});
}

int mappers::UnitTypeMapper::getCrew(const std::string& shipType) const
{
	const auto& itr = crews.find(shipType);
	return itr == crews.end() ? 0 : itr->second;
}

std::optional<std::string> mappers::UnitTypeMapper::matchUnitType(const std::string& eu4Category, const std::set<std::string>& techs) const
{
	const auto& itr = mappings.find(eu4Category);
	if (itr == mappings.end())
		return std::nullopt;

	for (const auto& vic3Type: itr->second)
	{
		// A type Vic3 doesn't know is no use to anyone.
		const auto& techItr = unlockingTechnologies.find(vic3Type);
		if (techItr == unlockingTechnologies.end())
			continue;
		if (techItr->second.empty() || std::ranges::any_of(techItr->second, [&techs](const auto& tech) {
				 return techs.contains(tech);
			 }))
			return vic3Type;
	}
	return std::nullopt;
}
