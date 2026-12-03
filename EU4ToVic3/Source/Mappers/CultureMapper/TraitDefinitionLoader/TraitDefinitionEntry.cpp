#include "TraitDefinitionEntry.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

mappers::TraitDefinitionEntry::TraitDefinitionEntry(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::TraitDefinitionEntry::registerKeys()
{
	// Vic3 1.15 says "type = heritage/language/tradition". Older games and some mods still say "heritage = yes", so we take both.
	registerKeyword("type", [this](std::istream& theStream) {
		const auto type = commonItems::getString(theStream);
		traitDef.isHeritage = type == "heritage";
		traitDef.isLanguage = type == "language";
		traitDef.isTradition = type == "tradition";
	});
	registerKeyword("trait_group", [this](std::istream& theStream) {
		traitDef.traitGroup = commonItems::getString(theStream);
	});
	registerKeyword("tradition", [this](std::istream& theStream) {
		traitDef.isTradition = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("heritage", [this](std::istream& theStream) {
		traitDef.isHeritage = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("language", [this](std::istream& theStream) {
		traitDef.isLanguage = commonItems::getString(theStream) == "yes";
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
