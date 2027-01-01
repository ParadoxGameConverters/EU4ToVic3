#include "SubState.h"
#include "EconomyManager/Building/Building.h"
#include "EconomyManager/Building/BuildingGroup.h"
#include "Log.h"
#include "Mappers/CultureMapper/CultureMapper.h"
#include "Mappers/ReligionMapper/ReligionMapper.h"
#include "PoliticalManager/Country/Country.h"
#include "Province.h"
#include "ProvinceManager/PopRatio.h"
#include "State.h"
#include "StateModifier.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <ranges>

namespace
{
std::vector<std::string> sortMap(const std::map<std::string, int>& theMap)
{
	std::vector<std::string> sorted;

	std::vector<std::pair<std::string, int>> pairs;
	for (const auto& theElement: theMap)
		pairs.emplace_back(theElement);

	std::sort(pairs.begin(), pairs.end(), [=](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) {
		return a.second > b.second;
	});

	for (const auto& tag: pairs | std::views::keys)
		sorted.emplace_back(tag);

	return sorted;
}
} // namespace


V3::SubState::SubState(std::shared_ptr<State> theHomeState, ProvinceMap theProvinces): homeState(std::move(theHomeState)), provinces(std::move(theProvinces))
{
	calculateTerrainFrequency();
}

void V3::SubState::setProvinces(const ProvinceMap& theProvinces)
{
	provinces = theProvinces;
	calculateTerrainFrequency();
}

int V3::SubState::getResource(const std::string& theResource) const
{
	if (const auto resource = resources.find(theResource); resource != resources.end())
	{
		return resource->second;
	}
	return 0;
}

double V3::SubState::getTerrainFrequency(const std::string& theTerrain) const
{
	if (const auto terrain = terrainFrequency.find(theTerrain); terrain != terrainFrequency.end())
	{
		return terrain->second;
	}
	return 0;
}

double V3::SubState::getOverPopulation() const
{
	// TODO(Gawquon) Have this check type of subsistence, they give different amount of jobs now. Also capacity is land * jobs / working_adult_ratio.
	const double pops = subStatePops.getPopCount();
	const double capacity = getResource("bg_agriculture") * 5000.0; // One arable land supports roughly 5k people.
	if (capacity < 5000)
	{
		return 10.0;
	}
	const auto ratio = pops / capacity;
	if (ratio < 1.0)
	{
		return 1.0;
	}
	return ratio;
}

void V3::SubState::gatherPossibleBuildings(const std::map<std::string, Building>& templateBuildings,
	 const BuildingGroups& buildingGroups,
	 const std::map<std::string, std::map<std::string, double>>& buildingTerrainModifiers,
	 const mappers::BuildingMapper& buildingMapper,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap,
	 const double traitStrength)
{
	for (const auto& templateBuilding: templateBuildings | std::views::values)
	{
		if (!isBuildingValid(templateBuilding, buildingGroups, lawsMap, techMap, traitMap))
		{
			continue;
		}

		// New building from template. Initialize weight and add to substate
		const auto building = std::make_shared<Building>(templateBuilding);

		building->setWeight(calcBuildingWeight(*building, buildingGroups, buildingTerrainModifiers, buildingMapper, lawsMap, techMap, traitMap, traitStrength));
		buildings.push_back(building);
	}
	sortBuildingsByWeight();
}

void V3::SubState::weightBuildings(const BuildingGroups& buildingGroups,
	 const std::map<std::string, std::map<std::string, double>>& buildingTerrainModifiers,
	 const mappers::BuildingMapper& buildingMapper,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap,
	 const double traitStrength)
{
	for (const auto& building: buildings)
	{
		building->setWeight(calcBuildingWeight(*building, buildingGroups, buildingTerrainModifiers, buildingMapper, lawsMap, techMap, traitMap, traitStrength));
	}

	sortBuildingsByWeight();
}

void V3::SubState::sortBuildingsByWeight()
{
	std::ranges::sort(buildings, [](const std::shared_ptr<Building>& lhs, const std::shared_ptr<Building>& rhs) {
		return lhs->getWeight() > rhs->getWeight();
	});
}

bool V3::SubState::isCoastal() const
{
	return std::ranges::any_of(provinces, [this](const auto& province) {
		return province.second->isCoastal();
	});
}

std::optional<std::string> V3::SubState::getOwnerTag() const
{
	if (owner)
		return owner->getTag();
	return std::nullopt;
}

const std::string& V3::SubState::getHomeStateName() const
{
	if (homeState)
	{
		return homeState->getName();
	}
	else
	{
		static const std::string empty;
		Log(LogLevel::Warning) << "Attempted to access the name of a nullptr state from a substate. Returning empty name.";
		return empty;
	}
}

bool V3::SubState::greaterBudget(const std::shared_ptr<SubState>& lhs, const std::shared_ptr<SubState>& rhs)
{
	return lhs->getCPBudget() > rhs->getCPBudget();
}

void V3::SubState::calculateTerrainFrequency()
{
	for (const auto& province: std::views::values(provinces))
	{
		if (province->isCoastal())
		{
			// Create in effect coastal_mountains, coastal_plains, etc. terrain.
			terrainFrequency["coastal"] += 0.5;
			terrainFrequency[province->getTerrain()] += 0.5;
		}
		else
		{
			terrainFrequency[province->getTerrain()] += 1;
		}
	}

	const auto& frequencies = std::views::values(terrainFrequency);
	const double total = std::reduce(frequencies.begin(), frequencies.end());

	for (const auto& [terrain, count]: terrainFrequency)
	{
		terrainFrequency[terrain] = count / total;
	}
}

double V3::SubState::getPopInfrastructure(const std::map<std::string, Tech>& techMap, const int popPerInfrastructure) const
{
	const double popInfra = subStatePops.getPopCount() * owner->getTechInfraMult(techMap) / popPerInfrastructure;
	if (const int cap = owner->getTechInfraCap(techMap); popInfra > cap)
	{
		return cap;
	}
	return popInfra;
}

std::pair<int, double> V3::SubState::getStateInfrastructureModifiers(const StateModifiers& theStateModifiers) const
{
	int bonus = 0;
	double mult = 0;
	for (const auto& stateModifier: getHomeState()->getTraits())
	{
		if (!theStateModifiers.contains(stateModifier))
		{
			// should never happen
			continue;
		}
		bonus += theStateModifiers.at(stateModifier)->getInfrastructureBonus();
		mult += theStateModifiers.at(stateModifier)->getInfrastructureMult();
	}
	return std::make_pair(bonus, mult);
}



double V3::SubState::calcBuildingTerrainWeight(const std::string& building,
	 const std::map<std::string, std::map<std::string, double>>& buildingTerrainModifiers) const
{

	double theWeight = 0.0;
	// Weight due to terrain
	for (const auto& [terrain, frequency]: terrainFrequency)
	{
		if (!buildingTerrainModifiers.contains(terrain))
			continue;
		if (!buildingTerrainModifiers.at(terrain).contains(building))
			continue;

		theWeight += frequency * buildingTerrainModifiers.at(terrain).at(building);
	}
	return theWeight;
}

double V3::SubState::calcBuildingEU4Weight(const std::string& v3BuildingName, const mappers::BuildingMapper& buildingMapper) const
{
	// Weight from having EU4 buildings that map to VIC3 buildings in SubState weighted data.
	// For a substate made from 5 full chunks each containing a university, weight for building_university will be 0.5.
	// Give diminishing returns past 0.5 weight

	double totalWeight = 0;
	for (const auto& [weightedData, dataWeight]: weightedSourceProvinceData)
		for (const auto& eu4building: weightedData.buildings)
			if (buildingMapper.getVic3Buildings(eu4building).contains(v3BuildingName))
				totalWeight += dataWeight / 10;

	// Diminishing returns past 5 buildings
	if (totalWeight <= 0.5)
		return totalWeight;

	// The lower this coefficient the more powerful the diminishing effect
	constexpr double diminishingCoefficient = 0.8;
	return 0.5 + diminishingCoefficient * (totalWeight - 0.5) / log10(1 + totalWeight);
}

double V3::SubState::calcBuildingTraitWeight(const Building& building, const std::map<std::string, StateModifier>& traitMap, const double traitStrength) const
{
	// Weight from having state traits that boost the building or building_group of building
	// Goods outputs will be done later in PM pass

	const auto& buildingGroupName = building.getBuildingGroup();
	const auto& subStateTraits = getHomeState()->getTraits();
	for (const auto& trait: subStateTraits)
	{
		if (!traitMap.contains(trait))
			continue;
		const auto& modifier = traitMap.at(trait);

		// take building if present, otherwise take building group. Don't stack both.
		if (modifier.getBuildingModifiersMap().contains(building.getName()))
			return 1 + modifier.getBuildingModifiersMap().at(building.getName()) * traitStrength;
		if (modifier.getBuildingGroupModifiersMap().contains(buildingGroupName))
			return 1 + modifier.getBuildingGroupModifiersMap().at(buildingGroupName) * traitStrength;
	}
	return 1;
}

double V3::SubState::calcBuildingInvestmentWeight(const Building& building) const
{
	// Weight modifier due to amount already built of given Building
	// Simple percentage
	if (originalCPBudget <= 0)
	{
		return 1;
	}

	return std::max(1 - building.getConstructionCost() * building.getLevel() / static_cast<double>(originalCPBudget), 0.0);
}

double V3::SubState::calcBuildingIndustrialWeight(const Building& building, const BuildingGroups& buildingGroups) const
{
	// Must be at least a little bit industrial for this.
	// If you're industrial then check for incorporation.
	if (owner->getIndustryFactor() > 0 && owner->getProcessedData().civLevel >= 40)
		return calcBuildingIncorporationWeight(building, buildingGroups);

	// You're non-industrial so urban buildings are not built.
	const auto& category = buildingGroups.getAncestralCategory(building.getBuildingGroup());
	if (category)
	{
		if (*category == "urban")
			return 0;
	}

	// If building isn't urban, run incorporation check.
	return calcBuildingIncorporationWeight(building, buildingGroups);
}

double V3::SubState::calcBuildingOverPopulationWeight(const Building& building, const BuildingGroups& buildingGroups) const
{
	auto overPop = getOverPopulation();
	if (overPop <= 1.0)
	{
		return 1.0;
	}
	if (buildingGroups.usesArableLand(building.getBuildingGroup()))
	{
		return 1.0;
	}
	return overPop;
}

double V3::SubState::calcBuildingIncorporationWeight(const Building& building, const BuildingGroups& buildingGroups) const
{
	// Only adjust unincorporated states.
	if (isIncorporated())
		return 1;

	// Build fewer urban and military buildings for unincorps.
	auto buildingGroup = buildingGroups.getBuildingGroupMap().at(building.getBuildingGroup());
	if (buildingGroup->getCategory())
	{
		if (*buildingGroup->getCategory() == "urban")
			return 0.8;
	}
	if (buildingGroup->getName() == "bg_military")
		return 0.4;

	while (buildingGroup->getParentName())
	{
		buildingGroup = buildingGroups.getBuildingGroupMap().at(*buildingGroup->getParentName());
		if (buildingGroup->getCategory())
		{
			if (*buildingGroup->getCategory() == "urban")
				return 0.8;
		}
		if (buildingGroup->getName() == "bg_military")
			return 0.4;
	}

	// If building isn't urban or military, no effect.
	return 1;
}
bool V3::SubState::isBuildingValid(const Building& building,
	 const BuildingGroups& buildingGroups,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap) const
{
	// Government Admin is a special case, we're not building it.
	if (building.getName() == "building_government_administration" || building.getName() == "building_port")
	{
		return false;
	}
	if (building.isCoastalOnly() && !isCoastal())
	{
		return false;
	}
	if (!building.isBuildable())
	{
		return false;
	}
	// Economy builder will ignore all monuments, canals, and power block statues.
	if (building.isUnique() || building.isStatue() || building.isMonumental())
	{
		return false;
	}
	// We can only build what we have the tech for.
	if (!getOwner()->hasAnyOfTech(building.getUnlockingTechs()))
	{
		return false;
	}
	// Important, can't build a building if we have no CP to build it. This is what ends the loop.
	if (building.getConstructionCost() > CPBudget)
	{
		return false;
	}
	// Unincorporated states shouldn't build any heavy industry.
	if (!isIncorporated() && building.getBuildingGroup() == "bg_heavy_industry")
	{
		return false;
	}
	if (!hasRGO(building, buildingGroups))
	{
		return false;
	}
	if (!hasCapacity(building, buildingGroups, lawsMap, techMap, traitMap))
	{
		return false;
	}
	return true;
}

bool V3::SubState::hasValidBuildings(const BuildingGroups& buildingGroups,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap) const
{
	return std::ranges::any_of(buildings, [this, buildingGroups, lawsMap, techMap, traitMap](const std::shared_ptr<Building>& building) {
		return isBuildingValid(*building, buildingGroups, lawsMap, techMap, traitMap);
	});
}

int V3::SubState::getBuildingCapacity(const Building& building,
	 const BuildingGroups& buildingGroups,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap) const
{
	if (building.isCappedByGov())
	{
		return getGovCapacity(building.getName(), lawsMap, techMap, traitMap);
	}

	if (const auto& isCapped = buildingGroups.tryGetIsCapped(building.getBuildingGroup()); isCapped && isCapped.value())
	{
		return getRGOCapacity(building);
	}

	return INT_MAX;
}

double V3::SubState::getTotalDev() const
{
	return std::accumulate(weightedSourceProvinceData.begin(), weightedSourceProvinceData.end(), 0.0, [](double sum, const auto& sourceProv) {
		return sum + sourceProv.first.weight;
	});
}

std::optional<double> V3::SubState::getAverageInvestment() const
{
	double investment = 0;
	double totalWeight = 0;
	for (const auto& [data, dataWeight]: weightedSourceProvinceData)
	{
		investment += std::max(0.0, data.investedWeight) * dataWeight; // Devastated provinces lose development. That's as good as nothing invested.
		totalWeight += dataWeight;
	}
	if (totalWeight <= 0)
		return std::nullopt;
	return investment / totalWeight;
}

bool V3::SubState::hasCapacity(const Building& building,
	 const BuildingGroups& buildingGroups,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap) const
{
	// Check building cap first. The cap is the most levels a state may hold, not how many more we may add.
	if (building.isCappedByGov())
	{
		return getGovCapacity(building.getName(), lawsMap, techMap, traitMap) > building.getLevel();
	}

	// If no cap on building, return true.
	if (const auto& isCapped = buildingGroups.tryGetIsCapped(building.getBuildingGroup()); isCapped && !isCapped.value() || !isCapped)
	{
		return true;
	}
	// Then check building group cap. Arable land shrinks as we build on it, while other resources (logging camps, wharves, mines) stay what
	// the state has, so those must still have room above what's built.
	const auto& arables = homeState->getArableResources();
	if (std::ranges::find(arables, building.getName()) != arables.end())
		return getRGOCapacity(building) > 0;
	return getRGOCapacity(building) > building.getLevel();
}

int V3::SubState::getRGOCapacity(const Building& building) const
{
	/*
	 NOTE: prior to 1.12 we had to deal with a hierarchy of building groups. Nowadays the buildings are listed directly if allowed in a state.
	 Resources are stored in SubState, already calculated from State and landshare. Also, we already manually assigned arable_land as "bg_agriculture" capped
	 resource in all substates.

	 arable_land = 120
	 arable_resources = { "building_wheat_farm" "building_livestock_ranch" "building_cotton_plantation" }
	 capped_resources = {
		building_coal_mine = 10
		building_lead_mine = 27
		building_iron_mine = 10
		building_fishing_wharf = 7
	 }
	 */

	const std::set<std::string> stateArables = {homeState->getArableResources().begin(), homeState->getArableResources().end()};

	// Is this a mineral-type, or agroculturally capped resource?
	if (resources.contains(building.getName()))
	{
		return resources.at(building.getName());
	}

	// Maybe an arable one?
	if (stateArables.contains(building.getName()))
	{
		if (resources.contains("bg_agriculture"))
			return resources.at("bg_agriculture");
		else
			return 0;
	}

	return 0;
}

int V3::SubState::getGovCapacity(const std::string& building,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap) const
{
	const auto nationwide = owner->getGovBuildingMax(building, lawsMap, techMap);
	const auto traits =
		 std::accumulate(homeState->getTraits().begin(), homeState->getTraits().end(), 0, [building, traitMap](const int sum, const std::string& trait) {
			 if (!traitMap.contains(trait))
			 {
				 Log(LogLevel::Error) << "Couldn't find state trait definition for: " << trait;
				 return sum;
			 }
			 if (const auto bonus = traitMap.at(trait).getMaxBuildingBonus(building); bonus)
			 {
				 return sum + bonus.value();
			 }

			 return sum;
		 });
	return nationwide + traits;
}

bool V3::SubState::hasRGO(const Building& building, const BuildingGroups& buildingGroups) const
{
	if (!buildingGroups.getBuildingGroupMap().contains(building.getBuildingGroup()))
		return false;

	if (const auto& isCapped = buildingGroups.tryGetIsCapped(building.getBuildingGroup()); (isCapped && !isCapped.value()) || !isCapped)
		return true;

	if (const auto& arables = homeState->getArableResources(); std::ranges::find(arables, building.getName()) != arables.end())
		return true;

	return homeState->getCappedResources().contains(building.getName());
}

double V3::SubState::calcBuildingWeight(const Building& building,
	 const BuildingGroups& buildingGroups,
	 const std::map<std::string, std::map<std::string, double>>& buildingTerrainModifiers,
	 const mappers::BuildingMapper& buildingMapper,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, Tech>& techMap,
	 const std::map<std::string, StateModifier>& traitMap,
	 const double traitStrength) const
{
	if (!isBuildingValid(building, buildingGroups, lawsMap, techMap, traitMap))
	{
		return -1;
	}

	const double terrainWeight = calcBuildingTerrainWeight(building.getName(), buildingTerrainModifiers);
	const double EU4BuildingWeight = calcBuildingEU4Weight(building.getName(), buildingMapper);
	const double traitWeight = calcBuildingTraitWeight(building, traitMap, traitStrength);
	const double investmentWeight = calcBuildingInvestmentWeight(building);
	const double industrialWeight = calcBuildingIndustrialWeight(building, buildingGroups);
	const double overPopWeight = calcBuildingOverPopulationWeight(building, buildingGroups);

	return (1 + terrainWeight + EU4BuildingWeight) * traitWeight * investmentWeight * industrialWeight * overPopWeight;
}

void V3::SubState::calculateInfrastructure(const StateModifiers& theStateModifiers, const std::map<std::string, Tech>& techMap, const int popPerInfrastructure)
{
	const double popInfra = getPopInfrastructure(techMap, popPerInfrastructure);
	auto [stateModBonus, stateModMultipliers] = getStateInfrastructureModifiers(theStateModifiers);

	// Principal = Base + isCoastal(substate lvl) + State modifier bonus + (Pop * tech)_capped.
	const double infraBase = 3 + 2 * isCoastal() + stateModBonus + popInfra;

	// Multipliers are additive, market capital + incorporation status + state modifier multipliers.
	double multipliers = 0.25 * marketCapital + -0.25 * !isIncorporated() + stateModMultipliers;
	multipliers = std::max(0.0, multipliers + 1);

	infrastructure = infraBase * multipliers;
}

void V3::SubState::convertDemographics(const ClayManager& clayManager,
	 mappers::CultureMapper& cultureMapper,
	 const mappers::ReligionMapper& religionMapper,
	 const EU4::CultureLoader& cultureLoader,
	 const EU4::ReligionLoader& religionLoader)
{
	// Just a few sanity checks which should never fail.
	if (!homeState || !owner)
		Log(LogLevel::Error) << "Not converting demographics in insane substate!";

	std::vector<Demographic> newDemographics;
	for (const auto& sourceData: weightedSourceProvinceData | std::views::keys)
	{
		for (const auto& popratio: sourceData.popRatios)
		{
			Demographic newDemo;
			// Religion.
			auto religionMatch = religionMapper.getV3Religion(popratio.getReligion());
			if (!religionMatch)
				newDemo.religion = "noreligion";
			else
				newDemo.religion = *religionMatch;

			// Culture.
			auto cultureMatch = cultureMapper.cultureMatch(clayManager,
				 cultureLoader,
				 religionLoader,
				 popratio.getCulture(),
				 popratio.getReligion(),
				 homeState->getName(),
				 owner->getTag(),
				 popratio.isNeoCulture());
			if (!cultureMatch)
			{
				// This should happen literally never unless there is a system error in one of the mapping rules.
				newDemo.culture = "noculture";
				if (popratio.isNeoCulture())
					Log(LogLevel::Warning) << "No neoculture match for: " << popratio.getCulture() << "/" << popratio.getReligion() << " in " << homeState->getName()
												  << " for " << owner->getTag();
				else
					Log(LogLevel::Warning) << "No culture match for: " << popratio.getCulture() << "/" << popratio.getReligion() << " in " << homeState->getName()
												  << " for " << owner->getTag();
			}
			else
				newDemo.culture = *cultureMatch;

			newDemo.upperRatio = popratio.getUpperRatio();
			newDemo.middleRatio = popratio.getMiddleRatio();
			newDemo.lowerRatio = popratio.getLowerRatio();

			newDemographics.push_back(newDemo);
		}
	}
	demographics.swap(newDemographics);
}

void V3::SubState::generatePops(int totalAmount, const int slaveAmount)
{
	// At this moment we're not concerned with pop types. HOWEVER, demographics do carry a varying amount of ratios,
	// which are (were?) supposed to apply to those types.
	//
	// For now, we'll sum those ratios together and divide by 3, averaging them out.

	if (demographics.empty())
		return;

	if (totalAmount <= 0)
		return;

	// *Technically* demoTotal should always equal 1.
	const auto demoTotal = std::accumulate(demographics.begin(), demographics.end(), 0.0, [](double sum, const auto& demo) {
		return sum + (demo.upperRatio + demo.middleRatio + demo.lowerRatio) / 3;
	});

	// TODO: plug in poptypes via PopPoints.h. If needed.
	for (const auto& demo: demographics)
	{
		const double demoSum = (demo.upperRatio + demo.middleRatio + demo.lowerRatio) / 3;
		if (totalAmount - slaveAmount >= 0)
		{
			auto pop = Pop(demo.culture, demo.religion, "", static_cast<int>(round(static_cast<double>(totalAmount - slaveAmount) * demoSum / demoTotal)));
			subStatePops.addPop(pop);
			if (slaveAmount > 0)
			{
				auto slavePop = Pop(demo.culture, demo.religion, "slaves", static_cast<int>(round(static_cast<double>(slaveAmount) * demoSum / demoTotal)));
				subStatePops.addPop(slavePop);
			}
		}
		else
		{
			Log(LogLevel::Warning) << "Substate in " << getHomeStateName() << " wants " << slaveAmount << " slaves but only gets " << totalAmount
										  << " pops! Bailing!";
		}
	}
}

double V3::SubState::getJob(const std::string& job) const
{
	return estimatedJobs.contains(job) ? estimatedJobs.at(job) : 0;
}

std::optional<std::string> V3::SubState::getPrimaryCulture() const
{
	if (subStatePops.getPopCount() == 0)
		return std::nullopt;

	std::map<std::string, int> census;
	for (const auto& pop: subStatePops.getPops())
	{
		if (pop.getCulture().empty())
			continue;
		census[pop.getCulture()] += pop.getSize();
	}
	if (census.empty())
	{
		Log(LogLevel::Error) << "State " << getHomeStateName() << " contains substate with blank culture pops!";
		return std::nullopt;
	}
	auto sorted = sortMap(census);
	return *sorted.begin();
}

std::set<std::string> V3::SubState::getProvinceIDs() const
{
	std::set<std::string> IDs;
	for (const auto& province: provinces | std::views::keys)
		IDs.emplace(province);
	return IDs;
}

void V3::SubState::setSubStateTypes(const std::set<std::string>& theTypes)
{
	subStateTypes = theTypes;
	subStateTypes.erase("treaty_port"); // Not a state type since 1.15: a treaty makes those.
}

void V3::SubState::setIncorporated(bool status)
{
	treatyPort = false;
	subStateTypes.clear();
	if (status)
		subStateTypes.emplace("incorporated");
	else
		subStateTypes.emplace("unincorporated");
}

void V3::SubState::setTreatyPort()
{
	subStateTypes.clear();
	subStateTypes.emplace("unincorporated");
	treatyPort = true;
}

void V3::SubState::vacateTreatyPortPops()
{
	// Goal of this function is to shift 80% of pops from this substate, which is a treaty port, to other substates in this homestate.
	// Otherwise the pops will starve.

	const auto totalPops = getSubStatePops().getPopCount();
	const auto popsToVacate = static_cast<int>(std::round(totalPops * 0.8));

	subStatePops.multiplyPops(0.2);
	homeState->distributeNonTreatyPortPops(popsToVacate);
}
