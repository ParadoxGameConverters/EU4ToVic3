#include "ColonialTagMapping.h"
#include "ClayManager/ClayManager.h"
#include "ClayManager/State/SubState.h"
#include "ColonialRegionMapper/ColonialRegionMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "PoliticalManager/Country/Country.h"
#include <algorithm>

mappers::ColonialTagMapping::ColonialTagMapping(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::ColonialTagMapping::registerKeys()
{
	registerKeyword("region", [this](std::istream& theStream) {
		regions.emplace_back(commonItems::getString(theStream));
	});
	registerKeyword("alone", [this](std::istream& theStream) {
		aloneName = commonItems::getString(theStream);
	});
	registerKeyword("tag", [this](std::istream& theStream) {
		tag = commonItems::getString(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::optional<std::string> mappers::ColonialTagMapping::matchColonialTag(const V3::Country& country,
	 const ColonialRegionMapper& colonialRegionMapper,
	 const V3::ClayManager& clayManager) const
{
	// A tag goes to the colony whose capital is in the regions; an alone name to a colony present across all of them.
	if (country.getSubStates().empty())
		return std::nullopt;
	if (!tag.empty())
		return matchByCapital(country, clayManager);
	return matchByWholeRegion(country, colonialRegionMapper, clayManager);
}

std::optional<std::string> mappers::ColonialTagMapping::matchByCapital(const V3::Country& country, const V3::ClayManager& clayManager) const
{
	const auto& capitalStateName = country.getProcessedData().capitalStateName;
	if (capitalStateName.empty())
		return std::nullopt;
	if (regionsHoldState(capitalStateName, clayManager))
		return tag;
	return std::nullopt;
}

std::optional<std::string> mappers::ColonialTagMapping::matchByWholeRegion(const V3::Country& country,
	 const ColonialRegionMapper& colonialRegionMapper,
	 const V3::ClayManager& clayManager) const
{
	if (aloneName.empty())
	{
		Log(LogLevel::Warning) << "There is an error with " << describeRegions() << " mapping in colonial_tags.txt. No alone entry.";
		return std::nullopt;
	}
	const auto& requiredStates = getRequiredStates(colonialRegionMapper, clayManager);
	if (!requiredStates)
		return std::nullopt;

	// what is owned
	std::set<std::string> ownedStates;
	for (const auto& state: country.getSubStates())
		ownedStates.emplace(state->getHomeStateName());

	// do we have presence in each of the required states? No need to check for 100% ownership, presence is sufficient.
	if (std::ranges::all_of(*requiredStates, [&ownedStates](const auto& requiredState) {
			 return ownedStates.contains(requiredState);
		 }))
		return aloneName;
	return std::nullopt;
}

std::optional<std::string> mappers::ColonialTagMapping::matchColonialTagByLand(const V3::Country& country, const V3::ClayManager& clayManager) const
{
	// A colony whose capital sits on the edge of things is still where most of its land is.
	if (tag.empty() || country.getSubStates().empty())
		return std::nullopt;

	const auto inRegion = std::ranges::count_if(country.getSubStates(), [this, &clayManager](const auto& subState) {
		return regionsHoldState(subState->getHomeStateName(), clayManager);
	});
	if (inRegion * 2 > static_cast<long long>(country.getSubStates().size()))
		return tag;
	return std::nullopt;
}

std::optional<std::set<std::string>> mappers::ColonialTagMapping::getRequiredStates(const ColonialRegionMapper& colonialRegionMapper,
	 const V3::ClayManager& clayManager) const
{
	// Each region is a colonial region from colonial_regions.txt, or anything Vic3 knows: a state, a strategic or geographic region.
	std::set<std::string> requiredStates;
	const auto& colonialRegions = colonialRegionMapper.getColonialRegions();
	for (const auto& region: regions)
	{
		std::set<std::string> parts{region};
		if (colonialRegions.contains(region))
			parts = colonialRegions.at(region).getRegions();
		else if (!clayManager.regionIsValid(region))
		{
			Log(LogLevel::Warning) << "Colonial tag " << aloneName << " in colonial_tags.txt wants " << region
										  << ", which is neither in colonial_regions.txt nor a Vic3 region!";
			return std::nullopt;
		}
		for (const auto& part: parts)
		{
			const auto& states = clayManager.getStateNamesForRegion(part);
			requiredStates.insert(states.begin(), states.end());
		}
	}
	if (requiredStates.empty())
		return std::nullopt;
	return requiredStates;
}

bool mappers::ColonialTagMapping::regionsHoldState(const std::string& stateName, const V3::ClayManager& clayManager) const
{
	// A region can be a state, or anything larger that holds states (region_gran_colombia).
	return std::ranges::any_of(regions, [&stateName, &clayManager](const auto& region) {
		return stateName == region || clayManager.stateIsInRegion(stateName, region);
	});
}

std::string mappers::ColonialTagMapping::describeRegions() const
{
	std::string description;
	for (const auto& region: regions)
		description += (description.empty() ? "" : " ") + region;
	return description;
}
