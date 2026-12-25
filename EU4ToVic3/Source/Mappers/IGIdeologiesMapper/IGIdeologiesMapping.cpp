#include "IGIdeologiesMapping.h"
#include "ClayManager/ClayManager.h"
#include "CommonRegexes.h"
#include "CountryManager/EU4Country.h"
#include "CultureMapper/CultureMapper.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "PoliticalManager/Country/Country.h"
#include "ReligionMapper/ReligionMapper.h"
#include <algorithm>

mappers::IGIdeologiesMapping::IGIdeologiesMapping(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::IGIdeologiesMapping::registerKeys()
{
	registerKeyword("heritage", [this](std::istream& theStream) {
		heritageTraits.emplace(commonItems::getString(theStream));
	});
	registerKeyword("language", [this](std::istream& theStream) {
		languageTraits.emplace(commonItems::getString(theStream));
	});
	registerKeyword("tradition", [this](std::istream& theStream) {
		traditionTraits.emplace(commonItems::getString(theStream));
	});
	registerKeyword("religiontrait", [this](std::istream& theStream) {
		religionTraits.emplace(commonItems::getString(theStream));
	});
	registerKeyword("eu4religion", [this](std::istream& theStream) {
		eu4Religions.emplace(commonItems::getString(theStream));
	});
	registerKeyword("eu4gov", [this](std::istream& theStream) {
		eu4Govs.emplace(commonItems::getString(theStream));
	});
	registerKeyword("eu4idea", [this](std::istream& theStream) {
		eu4Ideas.emplace(commonItems::getString(theStream));
	});
	registerKeyword("eu4reform", [this](std::istream& theStream) {
		eu4Reforms.emplace(commonItems::getString(theStream));
	});
	registerKeyword("capital", [this](std::istream& theStream) {
		capitals.emplace(commonItems::getString(theStream));
	});
	registerKeyword("law", [this](std::istream& theStream) {
		laws.emplace(commonItems::getString(theStream));
	});
	registerKeyword("colony", [this](std::istream& theStream) {
		colony = (commonItems::getString(theStream) == "yes");
	});
	registerKeyword("eoc", [this](std::istream& theStream) {
		emperorOfChina = (commonItems::getString(theStream) == "yes");
	});
	registerKeyword("hremperor", [this](std::istream& theStream) {
		HREmperor = (commonItems::getString(theStream) == "yes");
	});
	registerRegex(R"(ig_\w+)", [this](const std::string& IGName, std::istream& theStream) {
		if (!IGIdeologyMods.contains(IGName))
			IGIdeologyMods.emplace(IGName, IGIdeologyMod());

		const auto mod = commonItems::getString(theStream);
		if (mod.starts_with("add:"))
			IGIdeologyMods.at(IGName).addedIdeologies.emplace(mod.substr(4, mod.size()));
		else if (mod.starts_with("remove:"))
			IGIdeologyMods.at(IGName).removedIdeologies.emplace(mod.substr(7, mod.size()));
		else
			Log(LogLevel::Warning) << "Unrecognized IG Ideology mod: " << mod << " for " << IGName << "! Skipping!";
	});

	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::map<std::string, mappers::IGIdeologyMod> mappers::IGIdeologiesMapping::alterIdeologyMods(const std::map<std::string, IGIdeologyMod>& incMods,
	 const V3::Country& country,
	 const CultureMapper& cultureMapper,
	 const ReligionMapper& religionMapper,
	 const V3::ClayManager& clayManager) const
{
	if (!matchCountry(country, cultureMapper, religionMapper, clayManager))
		return incMods;

	auto newMods = incMods;
	for (const auto& [ig, theMod]: IGIdeologyMods)
	{
		if (!newMods.contains(ig))
			newMods.emplace(ig, IGIdeologyMod());
		for (const auto& ideology: theMod.addedIdeologies)
			if (newMods.at(ig).removedIdeologies.contains(ideology))
				newMods.at(ig).removedIdeologies.erase(ideology);
			else
				newMods.at(ig).addedIdeologies.emplace(ideology);

		for (const auto& ideology: theMod.removedIdeologies)
			if (newMods.at(ig).addedIdeologies.contains(ideology))
				newMods.at(ig).addedIdeologies.erase(ideology);
			else
				newMods.at(ig).removedIdeologies.emplace(ideology);
	}
	return newMods;
}

bool mappers::IGIdeologiesMapping::matchCountry(const V3::Country& country,
	 const CultureMapper& cultureMapper,
	 const ReligionMapper& religionMapper,
	 const V3::ClayManager& clayManager) const
{
	const auto& srcCountry = country.getSourceCountry();
	if (!srcCountry)
		return false;
	if (!cultureTraitsMatch(country, cultureMapper) || !religionTraitsMatch(country, religionMapper))
		return false;
	if (!eu4ReligionAndGovernmentMatch(*srcCountry) || !standingMatches(*srcCountry))
		return false;
	return capitalMatches(country, clayManager) && lawsMatch(country);
}

bool mappers::IGIdeologiesMapping::cultureTraitsMatch(const V3::Country& country, const CultureMapper& cultureMapper) const
{
	// Each kind of trait the mapping asks for must be found in at least one of the country's cultures.
	auto heritageFound = heritageTraits.empty();
	auto languageFound = languageTraits.empty();
	auto traditionFound = traditionTraits.empty();
	const auto& definitions = cultureMapper.getV3CultureDefinitions();
	for (const auto& culture: country.getProcessedData().cultures)
	{
		const auto& definitionItr = definitions.find(culture);
		if (definitionItr == definitions.end())
			continue;
		const auto& definition = definitionItr->second;
		heritageFound |= heritageTraits.contains(definition.heritage);
		languageFound |= languageTraits.contains(definition.language);
		traditionFound |= std::ranges::any_of(definition.traditions, [this](const auto& tradition) {
			return traditionTraits.contains(tradition);
		});
	}
	return heritageFound && languageFound && traditionFound;
}

bool mappers::IGIdeologiesMapping::religionTraitsMatch(const V3::Country& country, const ReligionMapper& religionMapper) const
{
	if (religionTraits.empty())
		return true;
	const auto& definitions = religionMapper.getV3ReligionDefinitions();
	const auto& definitionItr = definitions.find(country.getProcessedData().religion);
	return definitionItr != definitions.end() && religionTraits.contains(definitionItr->second.heritage);
}

bool mappers::IGIdeologiesMapping::eu4ReligionAndGovernmentMatch(const EU4::Country& srcCountry) const
{
	if (!eu4Religions.empty() && !eu4Religions.contains(srcCountry.getReligion()))
		return false;
	if (!eu4Govs.empty() && !eu4Govs.contains(srcCountry.getGovernment()))
		return false;
	const auto ideaFound = eu4Ideas.empty() || std::ranges::any_of(eu4Ideas, [&srcCountry](const auto& idea) {
		return srcCountry.getNationalIdeas().contains(idea);
	});
	const auto reformFound = eu4Reforms.empty() || std::ranges::any_of(eu4Reforms, [&srcCountry](const auto& reform) {
		return srcCountry.getReforms().contains(reform);
	});
	return ideaFound && reformFound;
}

bool mappers::IGIdeologiesMapping::standingMatches(const EU4::Country& srcCountry) const
{
	if (colony && srcCountry.isColony() != *colony)
		return false;
	if (emperorOfChina && srcCountry.isCelestialEmperor() != *emperorOfChina)
		return false;
	return !HREmperor || srcCountry.isHREmperor() == *HREmperor;
}

bool mappers::IGIdeologiesMapping::capitalMatches(const V3::Country& country, const V3::ClayManager& clayManager) const
{
	return capitals.empty() || std::ranges::any_of(capitals, [&country, &clayManager](const auto& region) {
		return clayManager.stateIsInRegion(country.getProcessedData().capitalStateName, region);
	});
}

bool mappers::IGIdeologiesMapping::lawsMatch(const V3::Country& country) const
{
	return laws.empty() || std::ranges::any_of(laws, [&country](const auto& law) {
		return country.getProcessedData().laws.contains(law);
	});
}
