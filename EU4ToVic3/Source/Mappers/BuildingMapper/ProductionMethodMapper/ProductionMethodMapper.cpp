#include "ProductionMethodMapper.h"
#include "ClayManager/State/SubState.h"
#include "CommonRegexes.h"
#include "EconomyManager/Building/Building.h"
#include "EconomyManager/Building/ProductionMethods/ProductionMethod.h"
#include "EconomyManager/Building/ProductionMethods/ProductionMethodGroup.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "PoliticalManager/Country/Country.h"
#include "ProductionMethodMapping.h"
#include <algorithm>
#include <numeric>
#include <ranges>

void mappers::ProductionMethodMapper::loadRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Loading PM rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Loaded PM rules for " << buildingToRules.size() << " buildings.";
}

void mappers::ProductionMethodMapper::registerKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& buildingName, std::istream& theStream) {
		ProductionMethodMapping PMMapping;
		PMMapping.loadRules(theStream);

		// building_government_administration doesn't go through applyRules: EconomyManager::pickBureaucracyPM picks the PM giving the
		// most bureaucracy the country's tech allows, because the number of administrations built depends on it. Its rule caps that
		// pick, so a country with the tech still doesn't run a PM that costs more paper than it is worth (production_method_rules.txt
		// says which and why). Percent is ignored.
		if (buildingName == "building_government_administration")
		{
			if (!PMMapping.getRules().empty())
				administrationCap = PMMapping.getRules().front().pm;
		}
		else
			buildingToRules.emplace(buildingName, PMMapping.getRules());
	});
}

void mappers::ProductionMethodMapper::applyRules(const V3::Country& country,
	 const std::map<std::string, V3::ProductionMethod>& PMs,
	 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups,
	 const std::optional<std::set<std::string>>& availableGoods) const
{
	for (const auto& buildingType: getCountryBuildingTypes(country))
	{
		if (!buildingToRules.contains(buildingType))
			continue;

		auto builtBuildings = getBuiltBuildings(country, buildingType); // All instances of the current building type in the country
		for (const auto& rule: buildingToRules.at(buildingType))
		{
			auto selectedBuildings = pickBuildings(builtBuildings, rule.percent);
			if (selectedBuildings.empty())
				continue;

			const auto picked = pickPM(country, rule.pm, *selectedBuildings[0], PMs, PMGroups, availableGoods);
			if (!picked)
				continue; // EconomyManager::setPMs gives the group its basic PM.
			const auto& [defaultPM, selectedPM] = *picked;

			// For each building in the vector, add the PMs to it
			for (const auto& builtBuilding: builtBuildings)
			{
				if (std::ranges::find(selectedBuildings, builtBuilding) != selectedBuildings.end())
					builtBuilding->addPM(selectedPM);
				else
					builtBuilding->addPM(defaultPM);
			}
		}
	}
}

std::set<std::string> mappers::ProductionMethodMapper::getCountryBuildingTypes(const V3::Country& country)
{
	std::set<std::string> countryBuildingTypes;
	for (const auto& subState: country.getSubStates())
	{
		for (const auto& building: subState->getBuildings())
			countryBuildingTypes.emplace(building->getName());
	}

	return countryBuildingTypes;
}

std::vector<std::shared_ptr<V3::Building>> mappers::ProductionMethodMapper::getBuiltBuildings(const V3::Country& country, const std::string& buildingType)
{
	std::vector<std::shared_ptr<V3::Building>> builtBuildings;

	const auto& findBuilding = [buildingType](const std::shared_ptr<V3::Building>& subStateBuilding) {
		return subStateBuilding->getName() == buildingType;
	};

	for (const auto& subState: country.getSubStates())
	{
		if (const auto& builtBuilding = std::ranges::find_if(subState->getBuildings(), findBuilding); builtBuilding != subState->getBuildings().end())
			builtBuildings.push_back(*builtBuilding);
	}

	return builtBuildings;
}

std::vector<std::shared_ptr<V3::Building>> mappers::ProductionMethodMapper::pickBuildings(const std::vector<std::shared_ptr<V3::Building>>& buildings,
	 const double percent)
{
	if (percent >= 1)
		return buildings;

	// A rule wants a share of a building type's levels on its PM, but a building runs one PM per group for all its levels. So we look for
	// the buildings whose levels add up closest to that share.
	const int totalLevels = std::accumulate(buildings.begin(), buildings.end(), 0, [](const int sum, const std::shared_ptr<V3::Building>& building) {
		return sum + std::max(building->getLevel(), 0);
	});
	const auto lastBuildingPerSum = findLevelSums(buildings, totalLevels);
	return traceLevelSum(buildings, lastBuildingPerSum, closestLevelSum(lastBuildingPerSum, totalLevels * percent));
}

std::vector<std::optional<size_t>> mappers::ProductionMethodMapper::findLevelSums(const std::vector<std::shared_ptr<V3::Building>>& buildings,
	 const int totalLevels)
{
	// Every sum of levels some of the buildings add up to, each with the building that reached it first. Sum 0 needs no building.
	std::vector<std::optional<size_t>> lastBuildingPerSum(static_cast<size_t>(totalLevels) + 1);
	std::vector reachable(static_cast<size_t>(totalLevels) + 1, false);
	reachable[0] = true;
	for (size_t index = 0; index < buildings.size(); ++index)
	{
		const int level = buildings[index]->getLevel();
		if (level <= 0)
			continue;
		// Downwards, so each building counts once: the sums below are still those of the buildings before it.
		for (int sum = totalLevels; sum >= level; --sum)
			if (!reachable[sum] && reachable[sum - level])
			{
				reachable[sum] = true;
				lastBuildingPerSum[sum] = index;
			}
	}
	return lastBuildingPerSum;
}

int mappers::ProductionMethodMapper::closestLevelSum(const std::vector<std::optional<size_t>>& lastBuildingPerSum, const double target)
{
	// On a tie the smaller sum wins: a conservative start upgrades less rather than more.
	int closest = 0;
	for (int sum = 1; sum < static_cast<int>(lastBuildingPerSum.size()); ++sum)
		if (lastBuildingPerSum[sum] && std::abs(sum - target) < std::abs(closest - target))
			closest = sum;
	return closest;
}

std::vector<std::shared_ptr<V3::Building>> mappers::ProductionMethodMapper::traceLevelSum(const std::vector<std::shared_ptr<V3::Building>>& buildings,
	 const std::vector<std::optional<size_t>>& lastBuildingPerSum,
	 const int levelSum)
{
	// Each step back lands on a sum reached by earlier buildings only, so no building is taken twice.
	std::vector picked(buildings.size(), false);
	for (int sum = levelSum; sum > 0; sum -= buildings[*lastBuildingPerSum[sum]]->getLevel())
		picked[*lastBuildingPerSum[sum]] = true;

	std::vector<std::shared_ptr<V3::Building>> pickedBuildings;
	for (size_t index = 0; index < buildings.size(); ++index)
		if (picked[index])
			pickedBuildings.push_back(buildings[index]);
	return pickedBuildings;
}

std::optional<std::pair<std::string, std::string>> mappers::ProductionMethodMapper::pickPM(const V3::Country& country,
	 const std::string& targetName,
	 const V3::Building& building,
	 const std::map<std::string, V3::ProductionMethod>& PMs,
	 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups,
	 const std::optional<std::set<std::string>>& availableGoods)
{
	// Upgrades from the group's basic PM towards the target and stops there, or before the first PM the country lacks the tech or goods for.
	// Laws aren't checked: no PM production_method_rules.txt names is bound by a law in vanilla 1.15. The groups no rule touches,
	// ownership included, get EconomyManager::pickBasicPM, which checks techs and laws both.
	for (const auto& PMGroup: PMGroups | std::views::values)
	{
		if (!building.getPMGroups().contains(PMGroup.getName()))
		{
			continue; // We're only checking PMGroups that are present in the building we're working on
		}

		const auto& groupPMs = PMGroup.getPMs();
		const auto target = std::ranges::find(groupPMs, targetName);
		if (target == groupPMs.end())
			continue;

		// Buildings the rule leaves out run the basic PM, so without it there's nothing to fall back on.
		if (!PMs.contains(groupPMs[0]))
		{
			Log(LogLevel::Warning) << "PM group " << PMGroup.getName() << " lists unknown basic PM " << groupPMs[0] << ", " << building.getName()
										  << " isn't upgraded towards " << targetName << ".";
			return std::nullopt;
		}

		// A PM the game files don't define can't run: the upgrade stops before it. Those past the target don't matter.
		const auto isUnknown = [&PMs](const std::string& PM) {
			return !PMs.contains(PM);
		};
		if (const auto unknownPM = std::ranges::find_if(groupPMs.begin(), std::next(target), isUnknown); unknownPM != std::next(target))
			Log(LogLevel::Warning) << "PM group " << PMGroup.getName() << " lists unknown PM " << *unknownPM << ", " << building.getName()
										  << " stops before it on the way to " << targetName << ".";

		return std::make_pair(groupPMs[0], groupPMs[upgradePMTechbound(groupPMs, country, targetName, PMs, availableGoods)]);
	}

	Log(LogLevel::Warning) << "production_method_rules.txt: " << building.getName() << " has no PM group with " << targetName << ", rule skipped.";
	return std::nullopt;
}

int mappers::ProductionMethodMapper::upgradePMTechbound(const std::vector<std::string>& groupPMs,
	 const V3::Country& country,
	 const std::string& targetName,
	 const std::map<std::string, V3::ProductionMethod>& PMs,
	 const std::optional<std::set<std::string>>& availableGoods)
{
	// Upgrade towards the target PM, as far as tech and goods allow. A PM the game files don't define can't run either.
	int pick = 0;
	for (const auto& PM: groupPMs)
	{
		if (!PMs.contains(PM) || !country.hasAnyOfTech(PMs.at(PM).getUnlockingTechs()) || !hasGoodsFor(PMs.at(PM), PMs.at(groupPMs[0]), availableGoods))
			return std::max(pick - 1, 0);
		if (PM == targetName)
			return pick;
		++pick;
	}
	return std::max(pick - 1, 0);
}

bool mappers::ProductionMethodMapper::hasGoodsFor(const V3::ProductionMethod& PM,
	 const V3::ProductionMethod& basicPM,
	 const std::optional<std::set<std::string>>& availableGoods)
{
	// What the basic PM already uses can't be helped, the building needs it either way.
	return !availableGoods || std::ranges::all_of(PM.getInputs() | std::views::keys, [&basicPM, &availableGoods](const std::string& good) {
		return basicPM.getInputs().contains(good) || availableGoods->contains(good);
	});
}

// No explicit target, finds the first PM allowed by law.
int mappers::ProductionMethodMapper::pickPMLawbound(const std::vector<std::string>& groupPMs,
	 const V3::Country& country,
	 const std::map<std::string, V3::ProductionMethod>& PMs)
{
	int pick = 0;

	for (const auto& PM: groupPMs)
	{
		const auto& thePM = PMs.at(PM);
		const bool hasUnlockingLaws = country.hasAnyOfLawUnlocking(thePM.getUnlockingLaws());
		const bool hasBlockingLaws = country.hasAnyOfLawBlocking(thePM.getBlockingLaws());

		if (hasUnlockingLaws && !hasBlockingLaws)
			return std::max(pick, 0);
		++pick;
	}
	return 0; // Nothing is legal, just go with default PM.
}

std::map<mappers::PmGroup, std::tuple<mappers::PmIndex, mappers::PmFraction>> mappers::ProductionMethodMapper::estimatePMs(const V3::Country& country,
	 const std::map<std::string, V3::ProductionMethod>& PMs,
	 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups,
	 const std::map<std::string, V3::Building>& buildings) const
{
	// Estimates are kept per PM group, and a group shared by buildings gets the estimate of the first of them (by name) that has rules.
	// Vic3 1.15.3 shares 5 groups (pmg_automation_building_arms_industry with the artillery foundry, pmg_canal, pmg_dummy,
	// company headquarters' ownership, pmg_principle_freedom_of_movement_3), none of them in a building with rules. No building lists
	// a PM in two of its groups.
	std::map<std::string, std::tuple<int, double>> expectedPMs; // PMGroup -> (expected PM index, %)

	// Configuration based PMs, checked against available tech.
	for (const auto& [buildingName, building]: buildings)
	{
		const auto& rulesIter = buildingToRules.find(buildingName);
		if (rulesIter == buildingToRules.end())
			continue;
		for (const auto& PMGroup: building.getPMGroups())
			expectedPMs.emplace(PMGroup, estimateConfiguredPM(PMGroup, rulesIter->second, country, PMs, PMGroups));
	}

	// Law based PMs (Subsistence & Clergy)
	for (const auto& [buildingName, building]: buildings)
	{
		if (buildingName.find("subsistence") == std::string::npos)
			continue;

		for (const auto& PMGroup: building.getPMGroups())
		{
			const auto& groupPMs = PMGroups.at(PMGroup).getPMs();
			expectedPMs.emplace(PMGroup, std::make_tuple(pickPMLawbound(groupPMs, country, PMs), 1));
		}
	}
	return expectedPMs;
}

std::tuple<mappers::PmIndex, mappers::PmFraction> mappers::ProductionMethodMapper::estimateConfiguredPM(const std::string& PMGroup,
	 const std::vector<PMRule>& rules,
	 const V3::Country& country,
	 const std::map<std::string, V3::ProductionMethod>& PMs,
	 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups)
{
	// While EconomyManager builds, the real PMs aren't set yet: applyRules splits a building's levels between PMs, so it waits until all
	// buildings stand. Meanwhile the market tracker counts every new building's jobs, inputs and outputs with this estimate, and that
	// steers what gets built next. We return the index of the PM the rule upgrades to, as far as the country's tech allows, and the
	// share of levels that will run it; the rest run the group's first PM. The first rule naming a PM of this group decides. With none,
	// the group's first PM goes everywhere.
	if (rules.empty())
		return {0, 1.0};
	const auto& groupPMs = PMGroups.at(PMGroup).getPMs();
	for (const auto& rule: rules)
	{
		if (std::ranges::find(groupPMs, rule.pm) == groupPMs.end())
			continue;
		return {upgradePMTechbound(groupPMs, country, rule.pm, PMs), rule.percent};
	}
	return {0, 1.0};
}
