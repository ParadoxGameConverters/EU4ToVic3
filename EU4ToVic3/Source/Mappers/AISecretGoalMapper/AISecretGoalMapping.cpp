#include "AISecretGoalMapping.h"
#include "ClayManager/ClayManager.h"
#include "ClayManager/State/SubState.h"
#include "CommonRegexes.h"
#include "CountryManager/EU4Country.h"
#include "Loaders/SuperRegionLoader/V3SuperRegion.h"
#include "ParserHelpers.h"
#include "PoliticalManager/Country/Country.h"

mappers::AISecretGoalMapping::AISecretGoalMapping(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::AISecretGoalMapping::registerKeys()
{
	registerKeyword("capital", [this](std::istream& theStream) {
		capital = commonItems::getString(theStream);
	});
	registerKeyword("target_capital", [this](std::istream& theStream) {
		targetCapital = commonItems::getString(theStream);
	});
	registerKeyword("target_capital_diff_region", [this](std::istream& theStream) {
		targetCapitalDiffRegion = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("target_rank_leq", [this](std::istream& theStream) {
		targetRankLEQ = commonItems::getInt(theStream);
	});
	registerKeyword("target_rank_geq", [this](std::istream& theStream) {
		targetRankGEQ = commonItems::getInt(theStream);
	});
	registerKeyword("target_subject", [this](std::istream& theStream) {
		targetSubject = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("target_overlord", [this](std::istream& theStream) {
		targetOverlord = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("target_is_rival", [this](std::istream& theStream) {
		targetRival = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("target_gp", [this](std::istream& theStream) {
		targetGP = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("gp", [this](std::istream& theStream) {
		gp = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("target_is_claimed", [this](std::istream& theStream) {
		targetIsClaimed = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("target_is_claimed_by_rival", [this](std::istream& theStream) {
		targetIsClaimedByRival = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("gov_form_diff", [this](std::istream& theStream) {
		govFormDiff = commonItems::getString(theStream) == "yes";
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

bool mappers::AISecretGoalMapping::matchGoal(const V3::Country& country, const V3::Country& target, const V3::ClayManager& clayManager) const
{
	// Every filter the mapping sets must pass; filters it leaves out pass by default.
	if (!capitalMatches(country, capital, clayManager) || !capitalMatches(target, targetCapital, clayManager))
		return false;
	if (!capitalSuperRegionsMatch(country, target, clayManager))
		return false;
	if (!rankDifferenceMatches(country, target))
		return false;
	if (!overlordMatches(country, target, targetSubject) || !overlordMatches(target, country, targetOverlord))
		return false;
	if (!rivalMatches(country, target))
		return false;
	if (!greatPowerMatches(target, targetGP) || !greatPowerMatches(country, gp))
		return false;
	if (!claimsMatch(country, target))
		return false;
	return governmentFormMatches(country, target);
}

bool mappers::AISecretGoalMapping::capitalMatches(const V3::Country& country, const std::optional<std::string>& region, const V3::ClayManager& clayManager)
{
	if (!region)
		return true;
	const auto& capitalState = country.getProcessedData().capitalStateName;
	return !capitalState.empty() && clayManager.stateIsInRegion(capitalState, *region);
}

bool mappers::AISecretGoalMapping::capitalSuperRegionsMatch(const V3::Country& country, const V3::Country& target, const V3::ClayManager& clayManager) const
{
	if (!targetCapitalDiffRegion)
		return true;
	const auto& countryCapital = country.getProcessedData().capitalStateName;
	const auto& targetCapitalState = target.getProcessedData().capitalStateName;
	if (countryCapital.empty() || targetCapitalState.empty())
		return false;

	const auto& countrySuperRegion = clayManager.getParentSuperRegion(countryCapital);
	const auto& targetSuperRegion = clayManager.getParentSuperRegion(targetCapitalState);
	if (!countrySuperRegion || !targetSuperRegion)
		return false;
	return (countrySuperRegion->getName() != targetSuperRegion->getName()) == *targetCapitalDiffRegion;
}

bool mappers::AISecretGoalMapping::rankDifferenceMatches(const V3::Country& country, const V3::Country& target) const
{
	if (!targetRankLEQ && !targetRankGEQ)
		return true;
	const auto& difference = getRankDifference(country, target);
	if (!difference)
		return false;
	if (targetRankLEQ && *difference > *targetRankLEQ)
		return false;
	return !targetRankGEQ || *difference >= *targetRankGEQ;
}

std::optional<int> mappers::AISecretGoalMapping::getRankDifference(const V3::Country& country, const V3::Country& target)
{
	// How many tiers the target stands above the country; negative when below.
	static const std::map<std::string, int> tierRanks =
		 {{"city_state", 1}, {"principality", 2}, {"grand_principality", 3}, {"kingdom", 4}, {"empire", 5}, {"hegemony", 6}};

	const auto& countryRank = tierRanks.find(country.getProcessedData().tier);
	const auto& targetRank = tierRanks.find(target.getProcessedData().tier);
	if (countryRank == tierRanks.end() || targetRank == tierRanks.end())
		return std::nullopt;
	return targetRank->second - countryRank->second;
}

bool mappers::AISecretGoalMapping::overlordMatches(const V3::Country& overlord, const V3::Country& subject, const std::optional<bool>& wanted)
{
	// With the filter set, a subject that has no overlord at all fails it, either way.
	if (!wanted)
		return true;
	const auto& overlordTag = subject.getProcessedData().overlordTag;
	return !overlordTag.empty() && (overlordTag == overlord.getTag()) == *wanted;
}

bool mappers::AISecretGoalMapping::rivalMatches(const V3::Country& country, const V3::Country& target) const
{
	return !targetRival || country.getProcessedData().rivals.contains(target.getTag()) == *targetRival;
}

bool mappers::AISecretGoalMapping::greatPowerMatches(const V3::Country& country, const std::optional<bool>& wanted)
{
	if (!wanted)
		return true;
	return country.getSourceCountry() && country.getSourceCountry()->isGP() == *wanted;
}

bool mappers::AISecretGoalMapping::claimsMatch(const V3::Country& country, const V3::Country& target) const
{
	if (targetIsClaimed && isClaimedBy(target, country.getTag()) != *targetIsClaimed)
		return false;
	return !targetIsClaimedByRival || isClaimedByAny(target, country.getProcessedData().rivals) == *targetIsClaimedByRival;
}

bool mappers::AISecretGoalMapping::isClaimedBy(const V3::Country& target, const std::string& claimant)
{
	for (const auto& subState: target.getSubStates())
		if (subState->getClaims().contains(claimant))
			return true;
	return false;
}

bool mappers::AISecretGoalMapping::isClaimedByAny(const V3::Country& target, const std::set<std::string>& claimants)
{
	for (const auto& subState: target.getSubStates())
		for (const auto& claim: subState->getClaims())
			if (claimants.contains(claim))
				return true;
	return false;
}

bool mappers::AISecretGoalMapping::governmentFormMatches(const V3::Country& country, const V3::Country& target) const
{
	if (!govFormDiff)
		return true;
	const auto& countryForm = getGovernmentForm(country);
	const auto& targetForm = getGovernmentForm(target);
	if (!countryForm || !targetForm)
		return false;
	return (*countryForm != *targetForm) == *govFormDiff;
}

std::optional<std::string> mappers::AISecretGoalMapping::getGovernmentForm(const V3::Country& country)
{
	// The first law that is a form of government; the republics count as one.
	static const std::map<std::string, std::string> govForms = {{"law_chiefdom", "tribe"},
		 {"law_monarchy", "monarchy"},
		 {"law_theocracy", "theocracy"},
		 {"law_presidential_republic", "republic"},
		 {"law_parliamentary_republic", "republic"},
		 {"law_council_republic", "republic"}};

	for (const auto& law: country.getProcessedData().laws)
		if (const auto& formItr = govForms.find(law); formItr != govForms.end())
			return formItr->second;
	return std::nullopt;
}
