#include "EconomyManager.h"
#include "Building/Building.h"
#include "Building/BuildingGroups.h"
#include "Building/ProductionMethods/ProductionMethod.h"
#include "Building/ProductionMethods/ProductionMethodGroup.h"
#include "ClayManager/State/State.h"
#include "ClayManager/State/StateModifier.h"
#include "ClayManager/State/SubState.h"
#include "EU4World/CountryManager/EU4Country.h"
#include "Loaders/BuildingLoader/BuildingGroupLoader.h"
#include "Loaders/BuildingLoader/BuildingLoader.h"
#include "Loaders/BuildingLoader/ProductionMethodLoader/ProductionMethodGroupLoader.h"
#include "Loaders/BuildingLoader/ProductionMethodLoader/ProductionMethodLoader.h"
#include "Loaders/DefinesLoader/EconDefinesLoader.h"
#include "Loaders/StateModifierLoader/StateModifierLoader.h"
#include "Loaders/SuperRegionLoader/V3Region.h"
#include "Loaders/SuperRegionLoader/V3SuperRegion.h"
#include "Loaders/TerrainLoader/TerrainModifierLoader.h"
#include "Loaders/VanillaBuildingLoader/VanillaBuildingLoader.h"
#include "Log.h"
#include "MilitaryManager/MilitaryManager.h"
#include "Packet.h"
#include "PoliticalManager/Country/Country.h"
#include "PoliticalManager/PoliticalManager.h"
#include "UnitTypeMapper/UnitTypeMapper.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <queue>
#include <ranges>

namespace
{
constexpr int sailorsPerLevel = 1000; // SAILORS_PER_BUILDING_LEVEL in Vic3's defines
// Vanilla's big navies of 1836 have sailors for 1.25 times their crews, and the AI wants as many (MONEY_SPENDING_NAVY_MIN_NEEDED_SAILORS_FACTOR).
constexpr double sailorReserve = 1.25;

// Colonies and companies of recognized powers have capitalists like their overlords do. Vanilla's USA and its Canadian and Australian
// colonies have financial districts, China and Persia have next to none.
bool hasCapitalists(const V3::Country& country)
{
	const auto& type = country.getProcessedData().type;
	return type == "recognized" || type == "colonial" || type == "company";
}
} // namespace

void V3::EconomyManager::loadCentralizedStates(const std::map<std::string, std::shared_ptr<Country>>& countries)
{
	Log(LogLevel::Info) << "-> Loading Centralized Countries for Economy Application.";
	for (const auto& country: std::views::values(countries))
	{
		if (!country)
			continue;
		if (country->getProcessedData().type == "decentralized")
			continue;
		if (country->getSubStates().empty())
			continue;
		if (!country->getSourceCountry())
			continue;
		if (country->getPopCount() <= 0)
			continue;

		centralizedCountries.push_back(country);
	}
	Log(LogLevel::Info) << "<> Loaded " << centralizedCountries.size() << " Centralized Countries.";
}

void V3::EconomyManager::loadMappersAndConfigs(const commonItems::ModFilesystem& modFS, const std::filesystem::path& filePath)
{
	// If anything else ends up needing these, pass them in from World instead of loading direct in Econ

	loadTerrainModifierMatrices(filePath);
	loadStateTraits(modFS);
	loadBuildingInformation(modFS);
	loadBuildingMappings(filePath);
	loadPMMappings(filePath);
	loadEconDefines(filePath);
	loadNationalBudgets(filePath);
	loadOwnerships(filePath);
	loadTechMap(modFS);
	loadDemand(modFS);
	loadPopTypes(modFS);
}

void V3::EconomyManager::establishBureaucracy(const Country& country, const std::map<std::string, Law>& lawsMap, const Vic3DefinesLoader& defines) const
{
	if (!buildings.contains("building_government_administration"))
	{
		Log(LogLevel::Error) << "No building definition found for: building_government_administration.";
		return;
	}

	const auto& govAdmin = buildings.at("building_government_administration");

	// Check tech requirement for government administrations.
	if (!country.hasAnyOfTech(govAdmin.getUnlockingTechs()))
	{
		return;
	}

	// Give 10% extra for trade routes - cap at +400
	const double usage = country.calculateBureaucracyUsage(lawsMap, defines);
	const double generationTarget = std::min(usage * 1.1, usage + 500) - 100;

	// Use the PM with the most generation available
	int PMGeneration = 35;
	const auto& PMName = pickBureaucracyPM(country);
	if (PMs.contains(PMName))
	{
		PMGeneration = PMs.at(PMName).getBureaucracy();
	}

	country.distributeGovAdmins(generationTarget, PMGeneration, techMap.getTechs(), buildings.at("building_government_administration"));
}

void V3::EconomyManager::hardcodePorts(const Country& country) const
{
	// Only the port sites ClayManager picked, one per landmass, not every coastal state.
	for (const auto& subState: country.getSubStates())
	{
		if (!subState->isPortSite())
			continue;

		auto port = std::make_shared<Building>(buildings.at("building_port"));
		port->setLevel(1);

		subState->addBuilding(port);
		subState->getOwner()->addTech("navigation");
	}
}

void V3::EconomyManager::establishNavalAdministrations(const std::map<std::string, std::vector<MilitaryFormation>>& formations,
	 const mappers::UnitTypeMapper& unitTypeMapper) const
{
	const auto& blueprint = buildings.find("building_naval_administration");
	if (blueprint == buildings.end())
	{
		Log(LogLevel::Error) << "No building definition found for: building_naval_administration.";
		return;
	}

	int raised = 0;
	for (const auto& country: centralizedCountries)
	{
		const auto& countryFormations = formations.find(country->getTag());
		if (countryFormations == formations.end())
			continue;
		int crew = 0;
		for (const auto& formation: countryFormations->second)
			for (const auto& [shipType, count]: formation.ships)
				crew += unitTypeMapper.getCrew(shipType) * count;
		if (crew <= 0)
			continue;

		// Sailors come from the coast, from incorporated states if we have any there.
		std::vector<std::shared_ptr<SubState>> coast;
		for (const auto& subState: country->getSubStates())
			if (subState->isCoastal() && subState->getSubStatePops().getPopCount() > 0)
				coast.push_back(subState);
		if (std::ranges::any_of(coast, [](const auto& subState) {
				 return subState->isIncorporated();
			 }))
			std::erase_if(coast, [](const auto& subState) {
				return !subState->isIncorporated();
			});
		if (coast.empty())
			continue;

		for (const auto& tech: blueprint->second.getUnlockingTechs())
			country->addTech(tech);

		// Hand levels out by population. Rounding the running total keeps the sum exact.
		const int levels = static_cast<int>(std::ceil(crew * sailorReserve / sailorsPerLevel));
		const double coastPop = Country::getPopCount(coast);
		double popSoFar = 0;
		int handedOut = 0;
		for (const auto& subState: coast)
		{
			popSoFar += subState->getSubStatePops().getPopCount();
			const int share = static_cast<int>(std::round(levels * popSoFar / coastPop)) - handedOut;
			if (share <= 0)
				continue;
			const auto navalAdministration = std::make_shared<Building>(blueprint->second);
			navalAdministration->setLevel(share);
			subState->addBuilding(navalAdministration);
			handedOut += share;
		}
		raised += handedOut;
	}
	Log(LogLevel::Info) << "<> Raised " << raised << " levels of naval administrations to crew the fleets.";
}

void V3::EconomyManager::integrateHardcodedBuildings(const Country& country,
	 double defaultRatio,
	 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, PopType>& popTypes,
	 MarketTracker& market) const
{
	for (const auto& subState: country.getSubStates())
	{
		for (const auto& building_ref: subState->getBuildings())
		{
			const auto& building = *building_ref;
			if (building.getLevel() <= 0)
				continue;

			market.integrateBuilding(building,
				 building.getLevel(),
				 defaultRatio,
				 estimatedPMs,
				 PMGroups,
				 PMs,
				 buildingGroups,
				 {}, // All currently hardcoded buildings do not use ownership.
				 lawsMap,
				 techMap.getTechs(),
				 stateTraits,
				 popTypes,
				 buildings,
				 subState);
		}
	}
}

void V3::EconomyManager::assignCountryCPBudgets(const Configuration::ECONOMY economyType,
	 const Configuration::STARTDATE startDate,
	 const DatingData& dateData,
	 const PoliticalManager& politicalManager,
	 const bool vn) const
{
	Log(LogLevel::Info) << "-> Assigning CP Budgets to Countries.";
	// Some global value of CP to spend
	double globalCP;
	if (!vn)
		globalCP = econDefines.getGlobalCP();
	else
		globalCP = econDefines.getVNGlobalCP();
	const double dateFactor = calculateDateFactor(startDate, dateData);
	const double globalPopFactor = calculateGlobalPopFactor(politicalManager); // Adjust based on amount of world centralized by population

	// Each country figures out its CP budget weight and reports back
	auto [totalIndustryWeight, specialFactors] = countryBudgetCalcs(economyType);

	// distribute each country its budget. The factors are independent and compound: an early start with a sparsely centralized
	// world gets both cuts. Adding them up would wipe out nearly everything for early saves (1521: 1 - 0.79 - 0.08 - 0.12 = 0.01).
	globalCP *= (1 + dateFactor) * (1 + globalPopFactor) * (1 + specialFactors);
	distributeBudget(globalCP, totalIndustryWeight);
	Log(LogLevel::Info) << std::fixed << std::setprecision(0) << "<> The world has " << globalCP << " CP to spend on industry.";
}

void V3::EconomyManager::assignSubStateCPBudgets(const Configuration::ECONOMY economyType) const
{
	Log(LogLevel::Info) << "-> Distributing Economy Budgets to Substates.";
	auto counter = 0;
	// Distribute CP budget from a country to its substates
	for (const auto& country: centralizedCountries)
	{
		double totalIndustryWeight = 0.0; // accumulate
		for (const auto& subState: country->getSubStates())
		{
			if (!subState)
				continue;
			if (subState->getProvinces().empty())
				continue;

			const double base = getBaseSubStateWeight(subState, economyType);

			// Adjust for terrain, incorporation status & state traits
			const double terrainMultiplier = calculateTerrainMultiplier(subState);
			const double stateTraitMultiplier = calculateStateTraitMultiplier(subState);
			const double incorporatedMultiplier = subState->isIncorporated() ? 0.0 : econDefines.getIncorporatedModifier();

			subState->setIndustryWeight(std::max(0.0, base * (1 + terrainMultiplier + stateTraitMultiplier + incorporatedMultiplier)));
			totalIndustryWeight += subState->getIndustryWeight();
		}

		// Now back through substates, give each a percentage of country's budget based on percent of total industry score
		for (const auto& subState: country->getSubStates())
		{
			const double stateBudget = country->getCPBudget() * subState->getIndustryWeight() / totalIndustryWeight;
			subState->setCPBudget(static_cast<int>(std::round(stateBudget)));
			subState->setOriginalCPBudget(subState->getCPBudget());
			++counter;
		}
	}
	Log(LogLevel::Info) << "<> Primed " << counter << " Substates for construction.";
}

bool V3::EconomyManager::isRegional(const Configuration::ECONOMY economyType)
{
	return economyType == Configuration::ECONOMY::DevPush || economyType == Configuration::ECONOMY::Vanilla;
}

void V3::EconomyManager::loadVanillaIndustry(const VanillaBuildingLoader& vanillaBuildings)
{
	Log(LogLevel::Info) << "-> Appraising Vanilla Industry.";
	vanillaIndustry.clear();
	double total = 0;
	for (const auto& [stateName, levels]: vanillaBuildings.getBuildingLevels())
		for (const auto& [buildingName, level]: levels)
		{
			// Only what national_budget.txt pays for. Administrations and ports we place for free, and nobody rebuilds the Hagia Sophia.
			const auto& building = buildings.find(buildingName);
			if (building == buildings.end() || !nationalBudgets.getSectorName(buildingName))
				continue;
			const double worth = static_cast<double>(level) * building->second.getConstructionCost();
			vanillaIndustry[stateName] += worth;
			total += worth;
		}
	Log(LogLevel::Info) << std::fixed << std::setprecision(0) << "<> Vanilla Industry is worth " << total << " CP.";
}

std::map<std::string, double> V3::EconomyManager::estimateMissingIndustry(const std::map<std::string, std::shared_ptr<SuperRegion>>& superRegions) const
{
	std::map<std::string, double> missingIndustry;
	for (const auto& superRegion: superRegions | std::views::values)
	{
		double superRegionCP = 0;
		int superRegionStates = 0;
		std::map<std::string, std::vector<std::string>> emptyStates; // region -> states
		std::map<std::string, double> regionAverages;
		for (const auto& [regionName, region]: superRegion->getRegions())
		{
			double regionCP = 0;
			int regionStates = 0;
			for (const auto& [stateName, state]: region->getStates())
			{
				if (!state || state->isSea() || state->isLake())
					continue;
				++regionStates;
				if (const auto& industry = vanillaIndustry.find(stateName); industry != vanillaIndustry.end() && industry->second > 0)
					regionCP += industry->second;
				else
					emptyStates[regionName].push_back(stateName);
			}
			regionAverages.emplace(regionName, regionStates > 0 ? regionCP / regionStates : 0);
			superRegionCP += regionCP;
			superRegionStates += regionStates;
		}

		for (const auto& [regionName, stateNames]: emptyStates)
			for (const auto& stateName: stateNames)
				// Some regions have no industry whatsoever. Those look at the whole superregion.
				missingIndustry.emplace(stateName, regionAverages.at(regionName) > 0 ? regionAverages.at(regionName) : superRegionCP / superRegionStates);
	}
	return missingIndustry;
}

double V3::EconomyManager::calculateStateShare(const SubState& subState)
{
	// Industry goes where the people are. Land that isn't from EU4 only has its size to go by.
	const auto& state = *subState.getHomeState();
	double totalProvinces = 0;
	double settledProvinces = 0;
	for (const auto& sibling: state.getSubStates())
	{
		const auto provinceCount = static_cast<double>(sibling->getProvinces().size());
		totalProvinces += provinceCount;
		if (sibling->getWeight().value_or(0) > 0)
			settledProvinces += provinceCount;
	}
	if (totalProvinces <= 0)
		return 0;
	if (subState.getWeight().value_or(0) <= 0)
		return static_cast<double>(subState.getProvinces().size()) / totalProvinces;
	return settledProvinces / totalProvinces * state.calculateSettlementShare(subState);
}

double V3::EconomyManager::calculateIndustryCP(const RegionalIndustry& industry, const double averageInvestment) const
{
	if (!industry.investment || averageInvestment <= 0)
		return industry.vanillaCP;
	const double factor = std::max(econDefines.getDevPushFloor(), std::pow(*industry.investment / averageInvestment, econDefines.getDevPushStrength()));
	// Industry without workers is no use to anyone, but nobody loses what vanilla managed to staff.
	return std::min(industry.vanillaCP * factor, std::max(industry.vanillaCP, industry.staffableCP));
}

double V3::EconomyManager::findAverageInvestment(const std::vector<RegionalIndustry>& industries, const double pool) const
{
	// The plain average won't do, as states ask for far more or less than they have. We're after the one where they ask for exactly what's in the pool.
	double highest = 0;
	for (const auto& industry: industries)
		highest = std::max(highest, industry.investment.value_or(0));
	if (highest <= 0)
		return 0;

	// The higher the average, the less they ask for.
	double low = highest / 1e6;
	double high = highest * 1e6;
	for (int step = 0; step < 100; ++step)
	{
		const double average = std::sqrt(low * high);
		double wantedCP = 0;
		for (const auto& industry: industries)
			wantedCP += calculateIndustryCP(industry, average);
		if (wantedCP > pool)
			low = average;
		else
			high = average;
	}
	return std::sqrt(low * high);
}

void V3::EconomyManager::assignRegionalCPBudgets(const Configuration::ECONOMY economyType,
	 const Configuration::STARTDATE startDate,
	 const DatingData& dateData,
	 const std::map<std::string, std::shared_ptr<SuperRegion>>& superRegions) const
{
	Log(LogLevel::Info) << "-> Assigning CP Budgets by Region.";
	const double dateFactor = 1 + calculateDateFactor(startDate, dateData);
	const auto& missingIndustry = estimateMissingIndustry(superRegions);

	std::map<std::string, std::string> stateSuperRegions;
	for (const auto& [superRegionName, superRegion]: superRegions)
		for (const auto& region: superRegion->getRegions() | std::views::values)
			for (const auto& stateName: region->getStates() | std::views::keys)
				stateSuperRegions.emplace(stateName, superRegionName);

	// What everyone's land was worth in vanilla.
	struct Pool
	{
		std::vector<RegionalIndustry> industries;
		double vanillaCP = 0;
	};
	std::map<std::string, Pool> pools; // superregion -> those who compete for its industry
	for (const auto& country: centralizedCountries)
		for (const auto& subState: country->getSubStates())
		{
			if (!subState || subState->getProvinces().empty())
				continue;
			RegionalIndustry industry{subState,
				 0,
				 subState->getAverageInvestment(),
				 subState->getSubStatePops().getPopCount() / 1000.0 * econDefines.getDevPushMaxCP()};
			// Land taken straight from vanilla brings its own buildings along.
			if (!industry.investment && !subState->getVanillaBuildingElements().empty())
				continue;
			const auto& stateName = subState->getHomeStateName();
			auto& pool = pools[stateSuperRegions.contains(stateName) ? stateSuperRegions.at(stateName) : ""];
			const double share = calculateStateShare(*subState);
			if (const auto& vanilla = vanillaIndustry.find(stateName); vanilla != vanillaIndustry.end() && vanilla->second > 0)
			{
				industry.vanillaCP = vanilla->second * share;
				pool.vanillaCP += industry.vanillaCP;
			}
			else if (const auto& missing = missingIndustry.find(stateName); missing != missingIndustry.end())
				industry.vanillaCP = missing->second * share; // Not a part of the pool, everyone else makes room for these.
			pool.industries.push_back(industry);
		}

	std::map<std::string, int> countryBudgets;
	for (const auto& [superRegionName, pool]: pools)
	{
		const double average = economyType == Configuration::ECONOMY::DevPush ? findAverageInvestment(pool.industries, pool.vanillaCP) : 0;
		double superRegionCP = 0;
		for (const auto& industry: pool.industries)
		{
			const auto& subState = industry.subState;
			const int budget = static_cast<int>(std::round(calculateIndustryCP(industry, average) * dateFactor));
			subState->setCPBudget(budget);
			subState->setOriginalCPBudget(budget);
			countryBudgets[subState->getOwner()->getTag()] += budget;
			superRegionCP += budget;
		}
		Log(LogLevel::Info) << std::fixed << std::setprecision(0) << "<> " << superRegionName << " has " << superRegionCP
								  << " CP to spend on industry, vanilla had " << pool.vanillaCP << " in the same land. Average investment in a province is "
								  << std::setprecision(1) << average << ".";
	}
	for (const auto& country: centralizedCountries)
		country->setCPBudget(countryBudgets[country->getTag()]);
}

void V3::EconomyManager::balanceNationalBudgets() const
{
	Log(LogLevel::Info) << "-> Balancing Sub-National Budgets into Industry Sectors.";
	for (const auto& country: centralizedCountries)
	{
		double totalWeight = 0;

		for (const auto& blueprint: nationalBudgets.getSectorBlueprints())
		{
			const auto sector = std::make_shared<Sector>(blueprint, *country);
			country->addSector(blueprint.getName(), sector);
			totalWeight += sector->getWeight();
		}

		for (const auto& sector: country->getProcessedData().industrySectors | std::views::values)
		{
			sector->calculateBudget(totalWeight, country->getCPBudget());
		}
	}
	Log(LogLevel::Info) << "<> Industry Sectors Primed.";
}

void V3::EconomyManager::buildBuildings(const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, mappers::CultureDef>& cultures,
	 const std::map<std::string, mappers::ReligionDef>& religions,
	 const Vic3DefinesLoader& defines) const
{
	Log(LogLevel::Info) << "-> Building buildings.";
	auto counter = 0;

	// The great negotiation
	// 1. The substate w/ the most CP asks to build its highest scoring building
	// 2. The country checks if the sector that building belongs to has enough CP for at least 1 building
	// 2b. If not, the substate moves on to the next highest scoring building until it exhausts its list.
	// 2c. If a substate exhausts its building list without matching with a country's sector, it gets to ignore the country budget.
	// 2d. The CP then comes out of the country's biggest sector
	// 3. The state then builds as many buildings of that kind as it can, limited by capacity, packet size and sector CP
	// 3b. capacity is RGO/arable land capacity, or can be law/tech based.
	// 3c. packet size is based on the mean amount of CP states have left to build and is configurable
	// 4. If a substate ends up with less CP than the cost for any possible valid building, they relinquish it to the next sector/substate

	MarketTracker market(demand.getGoodsMap(), buildings.at("building_manor_house").getPMGroups(), PMGroups, PMs);

	for (const auto& country: centralizedCountries)
	{
		// Make estimates from country data.
		const auto& sectors = country->getProcessedData().industrySectors;
		auto subStatesByBudget = prepareSubStatesByBudget(country, lawsMap);
		const auto& estimatedPMs = estimatePMs(*country);
		const auto& production = estimateProduction(estimatedPMs);
		const auto& estimatedOwnershipFracs = estimateInvestorBuildings(*country);

		// Initialize the market in a no-buildings state.
		market.resetMarket();
		market.loadPeasants(*country,
			 defines.getWorkingAdultRatioBase(),
			 lawsMap,
			 estimatedPMs,
			 PMs,
			 PMGroups,
			 popTypeLoader.getPopTypes(),
			 buildings,
			 buildingGroups,
			 stateTraits);
		market.loadCultures(country->getCultureBreakdown());

		// Initialize hardcoded buildings needed for balance.
		establishBureaucracy(*country, lawsMap, defines);
		hardcodePorts(*country);
		integrateHardcodedBuildings(*country, defines.getWorkingAdultRatioBase(), estimatedPMs, lawsMap, popTypeLoader.getPopTypes(), market);

		// Until no substate can build.
		while (!subStatesByBudget.empty())
		{
			// Buildings already standing come first: whatever they lack gets a supplier before anyone builds something new. Suppliers need
			// things too, so this runs down the chain: administrations want paper, paper mills want wood, sawmills want tools.
			if (buildSupplier(subStatesByBudget, sectors, lawsMap, production, estimatedPMs, estimatedOwnershipFracs, defines.getWorkingAdultRatioBase(), market))
			{
				++counter;
				std::sort(subStatesByBudget.begin(), subStatesByBudget.end(), SubState::greaterBudget);
				continue;
			}

			// Update the pop's demand.
			market.updatePopNeeds(*country, defines, demand, country->getProcessedData().laws, popTypeLoader.getPopTypes(), cultures, religions, lawsMap);

			// People come next, they have to eat before anyone thinks of furniture.
			if (buildFoodSupplier(subStatesByBudget,
					  sectors,
					  lawsMap,
					  production,
					  estimatedPMs,
					  estimatedOwnershipFracs,
					  defines.getWorkingAdultRatioBase(),
					  market))
			{
				++counter;
				std::sort(subStatesByBudget.begin(), subStatesByBudget.end(), SubState::greaterBudget);
				continue;
			}

			// Enter negotiation.
			// Pick the substate with the most budget.
			const bool built = negotiateBuilding(subStatesByBudget[0],
				 sectors,
				 lawsMap,
				 subStatesByBudget,
				 production,
				 estimatedPMs,
				 estimatedOwnershipFracs,
				 defines.getWorkingAdultRatioBase(),
				 market);
			if (built)
				++counter;
			else
			{
				// Nothing it may build: it leaves the table and hands its budget to the next in line, as finished substates do.
				if (subStatesByBudget.size() >= 2)
					subStatesByBudget[1]->spendCPBudget(-subStatesByBudget[0]->getCPBudget());
				subStatesByBudget.erase(subStatesByBudget.begin());
				if (subStatesByBudget.empty())
					break;
			}

			// A Building has now been built, process for next round.
			std::sort(subStatesByBudget.begin(), subStatesByBudget.end(), SubState::greaterBudget);
			removeSubStateIfFinished(subStatesByBudget, subStatesByBudget.end() - 1, lawsMap);
		}
	}
	Log(LogLevel::Info) << "<> Built " << counter << " buildings world-wide.";
}

double V3::EconomyManager::calculatePopDistanceFactor(const int countryPopulation, const double geoMeanPopulation)
{
	if (const double popPercent = geoMeanPopulation / countryPopulation; popPercent >= 1)
	{
		return log(popPercent) + 1;
	}
	else
	{
		return log1p(popPercent) + 0.7;
	}
}

double V3::EconomyManager::calculateDateFactor(const Configuration::STARTDATE startDate, const DatingData& dateData)
{
	if (startDate == Configuration::STARTDATE::Dynamic)
	{
		double factor = Country::yearCapFactor(dateData.lastEU4Date) - 1.0;
		// Hard cap factor to 100% as we really don't want *10000% for converting a 1948 ET game.
		factor = std::min(factor, 1.0);
		Log(LogLevel::Info) << std::fixed << std::setprecision(0) << "Altering global industry by " << factor * 100 << "% due to start date of "
								  << dateData.lastEU4Date << ".";
		return factor;
	}
	return 0.0;
}

std::pair<double, double> V3::EconomyManager::countryBudgetCalcs(const Configuration::ECONOMY economyType) const
{
	// Returns total weight, and any special multiplicative factors specific to the method.
	double totalWeight = 0;

	if (Configuration::ECONOMY::CivLevel == economyType)
		return civLevelCountryBudgets();
	if (Configuration::ECONOMY::DevPopVanilla == economyType)
		return devCountryBudgets();

	return {totalWeight, 0.0};
}

std::pair<double, double> V3::EconomyManager::civLevelCountryBudgets() const
{
	// The default way.
	double accumulatedWeight = 0;
	double totalCivLevel = 0.0; // weighted by population, or dozens of backward minors would outvote Russia and everyone pays for it
	double totalPopCount = 0.0;
	const double geoMeanPop = calculateGeoMeanCentralizedPops();
	// While determining individual countries' industry scores, accumulate total industry factor and weight.

	for (const auto& country: centralizedCountries)
	{
		const int popCount = country->getPopCount();
		double weight = popCount * (country->getProcessedData().civLevel * 0.01);
		weight *= calculatePopDistanceFactor(popCount, geoMeanPop);
		country->setIndustryWeight(weight);
		accumulatedWeight += country->getIndustryWeight();
		totalCivLevel += country->getProcessedData().civLevel * popCount;
		totalPopCount += popCount;
	}

	// Adjust global total by average industry factor compared to baseline.
	const double globalIndustryFactor = totalPopCount > 0 ? totalCivLevel / totalPopCount / econDefines.getMeanCivlevel() - 1 : 0.0;

	Log(LogLevel::Info) << std::fixed << std::setprecision(0) << "<> The world is " << (globalIndustryFactor + 1) * 100
							  << "% industrial compared to baseline. Compensating.";

	return {accumulatedWeight, globalIndustryFactor};
}

std::pair<double, double> V3::EconomyManager::devCountryBudgets() const
{
	double accumulatedWeight = 0;
	std::vector<double> perCapitaDevs;

	for (const auto& country: centralizedCountries)
	{
		if (country->getVanillaPopCount() <= 0)
			continue;
		country->setPerCapitaDev(country->getTotalDev() / country->getVanillaPopCount());
		// Percentiles run 0 to 100. Knowing nothing still leaves a sixth, people build with what they have.
		const double techFactor = (std::clamp(country->getProcessedData().productionTechPercentile / 100.0, 0.0, 1.0) + 0.2) / 1.2;
		const double densityFactor = getDensityFactor(country->getProcessedData().perCapitaDev);

		country->setIndustryWeight(country->getTotalDev() * densityFactor * techFactor);
		accumulatedWeight += country->getIndustryWeight();
		perCapitaDevs.emplace_back(country->getProcessedData().perCapitaDev);
	}

	if (!perCapitaDevs.empty())
	{
		// For tuning min_dev_per_pop and max_dev_per_pop in econ_defines.txt.
		std::ranges::sort(perCapitaDevs);
		Log(LogLevel::Info) << std::scientific << std::setprecision(2) << "<> Development per person runs from " << perCapitaDevs.front() << " through "
								  << perCapitaDevs[perCapitaDevs.size() / 2] << " (median) to " << perCapitaDevs.back() << ".";
	}

	return {accumulatedWeight, 0};
}

double V3::EconomyManager::calculateGeoMeanCentralizedPops() const
{
	double sum = 0;

	for (const auto& country: centralizedCountries)
	{
		sum += log(country->getPopCount());
	}

	sum /= static_cast<double>(centralizedCountries.size());

	// Log(LogLevel::Debug) << "The Geometric Mean of all centralized countries population is : " << exp(sum);
	return exp(sum);
}

std::string V3::EconomyManager::pickBureaucracyPM(const Country& country) const
{
	int generation = 0;
	std::string bestPMName = "pm_simple_organization";

	if (!PMGroups.contains("pmg_base_building_government_administration"))
	{
		Log(LogLevel::Error) << "pmg_base_building_government_administration: Not in loaded Production Method Groups";
		return bestPMName;
	}

	for (const auto& PMName: PMGroups.at("pmg_base_building_government_administration").getPMs())
	{
		if (!PMs.contains(PMName))
		{
			Log(LogLevel::Error) << PMName << ": Not in loaded Production Methods";
			return bestPMName;
		}

		const auto& PM = PMs.at(PMName);

		// Only use PMs we have unlocked
		if (!country.hasAnyOfTech(PM.getUnlockingTechs()))
		{
			continue;
		}

		// Update best if the PM has a higher bureaucracy value
		if (PM.getBureaucracy() > generation)
		{
			generation = PM.getBureaucracy();
			bestPMName = PM.getName();
		}

		// production_method_rules.txt may cap it: a conservative start runs mid-level administrations, not the most advanced ones.
		if (PMName == PMMapper.getAdministrationCap())
			break;
	}

	return bestPMName;
}

double V3::EconomyManager::calculateGlobalPopFactor(const PoliticalManager& politicalManager) const
{
	const double centralizedPopRatio = static_cast<double>(PoliticalManager::getCountriesPopCount(centralizedCountries)) / politicalManager.getWorldPopCount();
	const double globalPopFactor = centralizedPopRatio / econDefines.getCentralizedPopRatio() - 1;

	Log(LogLevel::Info) << std::fixed << std::setprecision(0) << "<> The world is " << centralizedPopRatio * 100
							  << "% Centralized by population. Adjusting global CP values by: " << globalPopFactor * 100 << "%.";
	return globalPopFactor;
}

double V3::EconomyManager::calculateTerrainMultiplier(const std::shared_ptr<SubState>& subState) const
{
	const auto& country = subState->getOwner();
	double terrainMultiplier = 0;

	for (const auto& [terrain, frequency]: subState->getTerrainFrequencies())
	{
		if (!stateTerrainModifiers.contains(terrain))
		{
			if (terrain == "ocean" || terrain == "lake")
			{
				// Silently ignore oceans in Sahara. Yes, there are oceans in Sahara.
			}
			else
			{
				Log(LogLevel::Warning) << "Unrecognized terrain, " << terrain << ", in " << country->getTag() << "'s SubState "
											  << subState->getHomeState()->getName() << ". Ignoring.";
			}
			continue;
		}
		// 55% desert 45% plains state has a modifier that is 0.55*desert_modifer + 0.45*plains_modifier
		terrainMultiplier += stateTerrainModifiers.at(terrain) * frequency;
	}

	return terrainMultiplier;
}

double V3::EconomyManager::calculateStateTraitMultiplier(const std::shared_ptr<SubState>& subState) const
{
	double stateTraitMultiplier = 0;
	for (const auto& trait: subState->getHomeState()->getTraits())
	{
		if (!stateTraits.contains(trait))
		{
			Log(LogLevel::Warning) << "Unrecognized state trait in " << subState->getHomeState()->getName() << ". Ignoring.";
			continue;
		}
		const auto& stateTrait = stateTraits.at(trait);

		// Throughput bonuses to goods, buildings or whole building groups factor in
		const double goodsModifiers = stateTrait.getAllBonuses(stateTrait.getGoodsModifiersMap());
		const double buildingsModifiers = stateTrait.getAllBonuses(stateTrait.getBuildingModifiersMap());
		const double buildingGroupsModifiers = stateTrait.getAllBonuses(stateTrait.getBuildingGroupModifiersMap());

		// (20% goods bonus + -30% building bonus + 15% building group bonus) @ half strength = 2.5% Bonus = 0.025
		stateTraitMultiplier += (goodsModifiers + buildingsModifiers + buildingGroupsModifiers) * econDefines.getStateTraitStrength();
	}
	return stateTraitMultiplier;
}

double V3::EconomyManager::getDensityFactor(const double perCapitaDev) const
{
	// Plot a line between min and max per capita dev. Return a factor between minFactor and 1 based on % position on that line.
	constexpr double minFactor = 0.3;
	const double span = econDefines.getMaxDevPerPop() - econDefines.getMinDevPerPop();
	if (span <= 0)
		return 1;
	const double p = (perCapitaDev - econDefines.getMinDevPerPop()) / span;
	if (p < 0)
		return minFactor;
	if (p > 1)
		return 1;
	return p + (1 - p) * minFactor;
}

void V3::EconomyManager::distributeBudget(const double globalCP, const double totalIndustryScore) const
{
	for (const auto& country: centralizedCountries)
	{
		int budget = static_cast<int>(std::round(globalCP * (country->getIndustryWeight() / totalIndustryScore)));
		country->setCPBudget(budget);
	}
}

void V3::EconomyManager::investCapital(const std::map<std::string, std::shared_ptr<Country>>& countries) const
{
	Log(LogLevel::Info) << "-> Pops buying ownership shares.";

	// Each building get's it's ownership information from the ownership loader.
	// Ownership levels are apportioned.
	// Non-0 levels are further apportioned based on local/foreign/capital ownership
	int investedLevels = 0;
	int investedBuildings = 0;

	for (const auto& country: centralizedCountries)
	{
		std::map<std::string, double> investorIOUs;
		std::map<std::string, double> capitalIOUs;
		std::map<std::string, double> overlordIOUs;

		const std::string& overlordTag = country->getOverlord();
		std::string overlordCapital;

		if (const auto& overlordIt = countries.find(overlordTag); overlordIt != countries.end())
		{
			overlordCapital = overlordIt->second->getProcessedData().capitalStateName;
		}

		for (const auto& subState: country->getSubStates())
		{
			for (const auto& building: subState->getBuildings())
			{
				if (building->getLevel() == 0)
				{
					continue;
				}

				// First assemble the investor weights conditional on the country's state-space
				const auto& ownershipMap = ownershipLoader.getOwnershipsFromBuilding(building->getName());
				const auto& investorFractions = calcInvestorFractions(ownershipMap, *country);


				// Now apportion the buildings out among the different investor types
				const auto& investorApportionment = apportionInvestors(building->getLevel(), investorFractions, investorIOUs);

				// For each investor class with assigned buildings, split owners between local/foreign/capital as directed
				for (const auto& [type, levels]: investorApportionment)
				{
					if (levels == 0)
					{
						continue;
					}

					int capitalLevels = 0, empireLevels = 0;
					const auto& ownership = ownershipMap.at(type);

					// Send some owners to the capital, unless the building already is in it.
					// Local and capital owners would then be the same investor, written out twice.
					if (ownership.financialCenterFrac > 0 && subState->getHomeStateName() != country->getProcessedData().capitalStateName)
					{
						std::map<std::string, double> capitalWeights{{"local", 1 - ownership.financialCenterFrac}, {"capital", ownership.financialCenterFrac}};
						capitalLevels = apportionInvestors(levels, capitalWeights, capitalIOUs).at("capital");
					}

					// Send some owners to the empire
					if (ownership.colonialFrac > 0 && overlordTag != "" && overlordCapital != "")
					{
						std::map<std::string, double> imperialWeights{{"local", 1 - ownership.colonialFrac}, {"overlord", ownership.colonialFrac}};
						empireLevels = apportionInvestors(levels, imperialWeights, overlordIOUs).at("overlord");
					}

					if (levels - capitalLevels - empireLevels > 0)
					{
						building->addInvestor(levels - capitalLevels - empireLevels, type, subState->getHomeStateName(), country->getTag());
						investedLevels += levels - capitalLevels - empireLevels;
					}
					if (capitalLevels > 0)
					{
						building->addInvestor(capitalLevels, type, country->getProcessedData().capitalStateName, country->getTag());
						investedLevels += capitalLevels;
					}
					if (empireLevels > 0)
					{
						building->addInvestor(empireLevels, type, overlordCapital, overlordTag);
						investedLevels += empireLevels;
					}
				}
				investedBuildings += 1;
			}
		}
	}
	Log(LogLevel::Info) << "<> Pops invested in " << investedLevels << " shares of " << investedBuildings << " buildings world-wide.";
}

void V3::EconomyManager::setPMs() const
{
	const auto& realmGoods = gatherRealmGoods();
	for (const auto& country: centralizedCountries)
	{
		PMMapper.applyRules(*country, PMs, PMGroups, realmGoods.at(getRealm(*country)));

		// Gov Admin are special
		const auto& adminPMName = pickBureaucracyPM(*country);
		for (const auto& subState: country->getSubStates())
		{
			for (const auto& building: subState->getBuildings())
			{
				if (building->getName() == "building_government_administration")
					building->addPM(adminPMName);

				// Everything the rules didn't touch runs the most basic PM the country may legally run. We write these out explicitly,
				// so Vic3 never has to guess, and never guesses something we didn't check.
				for (const auto& PMGroupName: building->getPMGroups())
				{
					if (!PMGroups.contains(PMGroupName))
						continue;
					const auto& groupPMs = PMGroups.at(PMGroupName).getPMs();
					if (std::ranges::any_of(groupPMs, [&building](const std::string& PM) {
							 return building->getPMs().contains(PM);
						 }))
						continue;
					if (const auto& basicPM = pickBasicPM(*country, PMGroupName); basicPM)
						building->addPM(*basicPM);
				}
			}
		}
	}
}

std::map<std::string, std::set<std::string>> V3::EconomyManager::gatherRealmGoods() const
{
	std::map<std::string, std::set<std::string>> realmGoods;
	for (const auto& country: centralizedCountries)
	{
		const auto& production = estimateProduction(estimatePMs(*country));
		auto& goods = realmGoods[getRealm(*country)];
		for (const auto& subState: country->getSubStates())
			for (const auto& building: subState->getBuildings())
				if (const auto& worth = production.worth.find(building->getName()); building->getLevel() > 0 && worth != production.worth.end())
					for (const auto& good: worth->second | std::views::keys)
						goods.emplace(good);
	}
	return realmGoods;
}

std::string V3::EconomyManager::getRealm(const Country& country) const
{
	// Overlords have overlords of their own at times. Should they go in circles, we give up eventually.
	auto realm = country.getTag();
	auto overlord = country.getOverlord();
	for (size_t step = 0; !overlord.empty() && step < centralizedCountries.size(); ++step)
	{
		const auto& itr = std::ranges::find_if(centralizedCountries, [&overlord](const auto& candidate) {
			return candidate->getTag() == overlord;
		});
		if (itr == centralizedCountries.end())
			break;
		realm = overlord;
		overlord = (*itr)->getOverlord();
	}
	return realm;
}

std::optional<std::string> V3::EconomyManager::pickBasicPM(const Country& country, const std::string& PMGroupName) const
{
	// The first PM of a group is its most basic one. We take the first one we have the techs and laws for.
	const auto& PMGroupIter = PMGroups.find(PMGroupName);
	if (PMGroupIter == PMGroups.end())
		return std::nullopt;

	for (const auto& PMName: PMGroupIter->second.getPMs())
		if (isPMLegal(country, PMName))
			return PMName;
	return std::nullopt;
}

bool V3::EconomyManager::isPMLegal(const Country& country, const std::string& PMName) const
{
	const auto& PMIter = PMs.find(PMName);
	if (PMIter == PMs.end())
		return false;
	const auto& PM = PMIter->second;
	return country.hasAnyOfTech(PM.getUnlockingTechs()) && country.hasAnyOfLawUnlocking(PM.getUnlockingLaws()) &&
			 !country.hasAnyOfLawBlocking(PM.getBlockingLaws());
}

double V3::EconomyManager::getBaseSubStateWeight(const std::shared_ptr<SubState>& subState, const Configuration::ECONOMY economyType) const
{
	if (economyType == Configuration::ECONOMY::CivLevel)
	{
		// Score is based on population
		return subState->getSubStatePops().getPopCount();
	}
	if (economyType == Configuration::ECONOMY::DevPopVanilla)
	{
		// Score is based on Dev, penalized by unadjusted population
		return subState->getTotalDev() * getDensityFactor(subState->getTotalDev() / subState->getVanillaPopCount());
	}
	return 0;
}

std::vector<std::shared_ptr<V3::SubState>> V3::EconomyManager::prepareSubStatesByBudget(const std::shared_ptr<Country>& country,
	 const std::map<std::string, Law>& lawsMap) const
{
	// Copy substate vector. We will be sorting this one and removing finished substates until it is empty
	auto subStatesByBudget(country->getSubStates());
	std::sort(subStatesByBudget.begin(), subStatesByBudget.end(), SubState::greaterBudget);

	// Only buildings some sector of the national budget pays for are up for negotiation. Ports and administrations were placed
	// already, and whatever national_budget.txt leaves out we leave to the player.
	std::map<std::string, Building> negotiableBuildings;
	for (const auto& [buildingName, building]: buildings)
		if (nationalBudgets.getSectorName(buildingName))
			negotiableBuildings.emplace(buildingName, building);

	// Make buildings from template buildings
	// Only valid building will be added to the vector
	for (const auto& subState: subStatesByBudget)
	{
		subState->gatherPossibleBuildings(negotiableBuildings,
			 buildingGroups,
			 buildingTerrainModifiers,
			 buildingMapper,
			 lawsMap,
			 techMap.getTechs(),
			 stateTraits,
			 econDefines.getStateTraitStrength());
	}

	// For logging and possibly compensating purposes.
	/*
	const auto removedBudget =
		 std::accumulate(subStatesByBudget.begin(), subStatesByBudget.end(), 0, [this, lawsMap](const int sum, const std::shared_ptr<SubState>& substate) {
			 if (!substate->hasValidBuildings(buildingGroups, lawsMap, techMap.getTechs(), stateTraits))
			 {
				 return sum + substate->getCPBudget();
			 }
			 return sum;
		 });
	*/

	// Eliminate states with no building options
	std::erase_if(subStatesByBudget, [this, lawsMap](const std::shared_ptr<SubState>& subState) {
		return !subState->hasValidBuildings(buildingGroups, lawsMap, techMap.getTechs(), stateTraits);
	});

	return subStatesByBudget;
}

std::map<std::string, std::tuple<int, double>> V3::EconomyManager::estimatePMs(const Country& country) const
{
	auto estimatedPMs = PMMapper.estimatePMs(country, PMs, PMGroups, buildings);

	// Administrations aren't in the rules. Without this they'd count as running on no paper at all.
	const std::string administrationPMGroup = "pmg_base_building_government_administration";
	if (const auto& PMGroup = PMGroups.find(administrationPMGroup); PMGroup != PMGroups.end())
	{
		const auto& groupPMs = PMGroup->second.getPMs();
		if (const auto& PM = std::ranges::find(groupPMs, pickBureaucracyPM(country)); PM != groupPMs.end())
			estimatedPMs[administrationPMGroup] = {static_cast<int>(std::distance(groupPMs.begin(), PM)), 1.0};
	}
	return estimatedPMs;
}

V3::EconomyManager::Production V3::EconomyManager::estimateProduction(const std::map<std::string, std::tuple<int, double>>& estimatedPMs) const
{
	Production production;
	const auto& goodsMap = demand.getGoodsMap();
	const auto& foodPrices = getFoodPrices();
	for (const auto& [buildingName, building]: buildings)
	{
		// The treasury doesn't build barracks for the sake of what they'd sell.
		if (!nationalBudgets.getSectorName(buildingName) || buildingGroups.isGovernmentFunded(building.getBuildingGroup()))
			continue;
		BuildingResources resources;
		resources.evaluateResources(building.getPMGroups(), estimatedPMs, PMs, PMGroups);
		auto& worth = production.worth[buildingName];
		double mostWorth = 0;
		for (const auto& [good, amount]: resources.getOutputs())
			if (const auto& goodIter = goodsMap.find(good); goodIter != goodsMap.end() && amount > 0)
			{
				worth[good] = amount * goodIter->second.getBasePrice();
				mostWorth = std::max(mostWorth, worth.at(good));
			}

		// Byproducts don't make a supplier. Wheat farms with orchards grow a pinch of sugar, and a sugar shortage would bury us in wheat.
		for (const auto& [good, value]: worth)
			if (value >= mostWorth / 2)
				production.suppliers[good].emplace(buildingName, resources.getOutputs().at(good));

		double totalWorth = 0;
		double foodWorth = 0;
		for (const auto& [good, value]: worth)
		{
			totalWorth += value;
			if (foodPrices.contains(good))
				foodWorth += value;
		}
		if (foodWorth > 0 && foodWorth >= totalWorth / 2)
			production.food.emplace(buildingName, foodWorth);
	}
	return production;
}

bool V3::EconomyManager::buildSupplier(const std::vector<std::shared_ptr<SubState>>& subStates,
	 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
	 const std::map<std::string, Law>& lawsMap,
	 const Production& production,
	 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
	 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
	 const double defaultRatio,
	 MarketTracker& market) const
{
	// Builds one packet of suppliers for the first good our buildings are short of and someone here can make. Returns whether it did.
	for (const auto& [good, missing]: market.getBuildingShortages())
	{
		const auto& goodSuppliers = production.suppliers.find(good);
		if (goodSuppliers == production.suppliers.end())
			continue;

		const auto& offer = findBestSupplier(subStates, sectors, lawsMap, goodSuppliers->second, missing);
		if (!offer)
			continue; // Nobody can make it here. It has to come from abroad.

		const auto& sector = pickSupplierSector(*offer->building, sectors);
		buildBuilding(offer->building, offer->subState, sector, lawsMap, subStates, estimatedPMs, estimatedOwnershipFracs, defaultRatio, market, offer->levels);
		return true;
	}
	return false;
}

bool V3::EconomyManager::buildFoodSupplier(const std::vector<std::shared_ptr<SubState>>& subStates,
	 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
	 const std::map<std::string, Law>& lawsMap,
	 const Production& production,
	 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
	 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
	 const double defaultRatio,
	 MarketTracker& market) const
{
	const auto& foodPrices = getFoodPrices();
	const double missing = market.getMissingWorth(foodPrices, econDefines.getFoodCoverage());
	if (missing <= 0)
		return false;

	// Nobody wants to live on fish alone: the more of a food there already is, the less appealing it gets to make even more of it.
	const auto& foodNames = foodPrices | std::views::keys;
	const auto& shares = market.getMarketShare({foodNames.begin(), foodNames.end()});
	std::map<std::string, double> appeal;
	for (const auto& [buildingName, foodWorth]: production.food)
		for (const auto& [good, value]: production.worth.at(buildingName))
			if (const auto& share = shares.find(good); share != shares.end())
				appeal[buildingName] += (1 - share->second) * value / foodWorth;

	const auto& offer = findBestSupplier(subStates, sectors, lawsMap, production.food, missing, appeal);
	if (!offer)
		return false;

	// Half of what's needed at most, so that even a country with a single state gets to see what it has plenty of by now and grow something else.
	const int levels = (offer->levels + 1) / 2;
	const auto& sector = pickSupplierSector(*offer->building, sectors);
	buildBuilding(offer->building, offer->subState, sector, lawsMap, subStates, estimatedPMs, estimatedOwnershipFracs, defaultRatio, market, levels);
	return true;
}

std::map<std::string, double> V3::EconomyManager::getFoodPrices() const
{
	std::map<std::string, double> foodPrices;
	const auto& basicFood = demand.getPopneedsMap().find("popneed_basic_food");
	if (basicFood == demand.getPopneedsMap().end())
		return foodPrices;
	for (const auto& food: basicFood->second.getGoodsFulfillment() | std::views::keys)
		if (const auto& good = demand.getGoodsMap().find(food); good != demand.getGoodsMap().end())
			foodPrices.emplace(food, good->second.getBasePrice());
	return foodPrices;
}

std::optional<V3::EconomyManager::SupplierOffer> V3::EconomyManager::findBestSupplier(const std::vector<std::shared_ptr<SubState>>& subStates,
	 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
	 const std::map<std::string, Law>& lawsMap,
	 const std::map<std::string, double>& suppliers,
	 const double missing,
	 const std::map<std::string, double>& appeal) const
{
	std::optional<SupplierOffer> bestOffer;
	double bestScore = 0;
	for (const auto& subState: subStates)
		for (const auto& building: subState->getBuildings())
		{
			const auto& supplier = suppliers.find(building->getName());
			if (supplier == suppliers.end())
				continue;
			// Less than half a level's worth is left to trade.
			const int levels = static_cast<int>(std::round(missing / supplier->second));
			if (levels < 1 || !sectors.contains(*nationalBudgets.getSectorName(building->getName())))
				continue;

			const double weight = subState->calcBuildingWeight(*building,
				 buildingGroups,
				 buildingTerrainModifiers,
				 buildingMapper,
				 lawsMap,
				 techMap.getTechs(),
				 stateTraits,
				 econDefines.getStateTraitStrength());
			// Goods for the money, where the state would like it.
			const auto& factor = appeal.find(building->getName());
			const double score = weight * supplier->second / building->getConstructionCost() * (factor != appeal.end() ? factor->second : 1);
			if (score > bestScore)
			{
				bestOffer = {building, subState, levels};
				bestScore = score;
			}
		}
	return bestOffer;
}

std::shared_ptr<V3::Sector> V3::EconomyManager::pickSupplierSector(const Building& supplier,
	 const std::map<std::string, std::shared_ptr<Sector>>& sectors) const
{
	// The supplier's own sector pays while it can, then those national_budget.txt tells to, then whoever has the most.
	// Never the treasury's, those are for barracks and construction.
	const auto& ownSector = sectors.at(*nationalBudgets.getSectorName(supplier.getName()));
	if (ownSector->getCPBudget() >= supplier.getConstructionCost())
		return ownSector;

	std::map<std::string, std::shared_ptr<Sector>> supplierFunds;
	std::map<std::string, std::shared_ptr<Sector>> otherSectors;
	for (const auto& [name, sector]: sectors)
	{
		if (sector->isOwnBudgetOnly() || sector->getCPBudget() < supplier.getConstructionCost())
			continue;
		if (std::ranges::any_of(sector->getBuildings(), [this](const std::string& buildingName) {
				 const auto& building = buildings.find(buildingName);
				 return building != buildings.end() && buildingGroups.isGovernmentFunded(building->second.getBuildingGroup());
			 }))
			continue;
		if (sector->paysForSuppliers())
			supplierFunds.emplace(name, sector);
		else
			otherSectors.emplace(name, sector);
	}
	if (!supplierFunds.empty())
		return getSectorWithMostBudget(supplierFunds);
	if (!otherSectors.empty())
		return getSectorWithMostBudget(otherSectors);
	return ownSector; // Everyone's broke, so it goes into debt. The state's own budget still limits what gets built.
}

bool V3::EconomyManager::negotiateBuilding(const std::shared_ptr<SubState>& subState,
	 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
	 const std::map<std::string, Law>& lawsMap,
	 const std::vector<std::shared_ptr<SubState>>& subStates,
	 const Production& production,
	 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
	 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
	 const double defaultRatio,
	 MarketTracker& market) const
{
	// Whether or not the negotiation succeeds, a building MUST be built, unless the state has nothing left it may build. Returns whether one was.

	// Find the building the state wants most that is in the country budget
	subState->weightBuildings(buildingGroups,
		 buildingTerrainModifiers,
		 buildingMapper,
		 lawsMap,
		 techMap.getTechs(),
		 stateTraits,
		 econDefines.getStateTraitStrength());
	for (const auto& building: subState->getBuildings())
	{
		if (building->getWeight() < 0)
			continue; // invalid by now, no room left.

		const int baseCost = building->getConstructionCost();
		const auto& sector = nationalBudgets.getSectorName(building->getName());
		if (!sector)
		{
			continue; // silently skip buildings we're deliberately ignoring.
		}
		if (!sectors.contains(sector.value()))
		{
			Log(LogLevel::Error) << "Unknown Industrial Sector : " << sector.value() << ".";
			continue;
		}
		if (baseCost > sectors.at(sector.value())->getCPBudget())
		{
			continue;
		}

		// So we're a valid building in a valid sector and there is budget for us. Great!
		buildBuilding(building, subState, sectors.at(sector.value()), lawsMap, subStates, estimatedPMs, estimatedOwnershipFracs, defaultRatio, market);
		return true;
	}

	// Negotiation failed: the state picks its favorite of the buildings the biggest sector pays for, or whatever sells best if it has none,
	// and the biggest sector pays. Never one the treasury pays for: a sliver of a state with no land to farm would otherwise sink a whole
	// budget into construction sectors and barracks. Picking from the biggest sector first keeps the leftovers in their sectors,
	// instead of piling them all into everyone's favorite.
	if (sectors.empty())
		return false;
	const auto& biggestSector = getSectorWithMostBudget(sectors);
	if (const auto& favorite = pickFavoriteBuilding(*subState, *biggestSector, sectors, production, market); favorite)
	{
		buildBuilding(favorite, subState, biggestSector, lawsMap, subStates, estimatedPMs, estimatedOwnershipFracs, defaultRatio, market);
		return true;
	}

	// Only buildings the treasury pays for left? Then nothing gets built here.
	return false;
}

std::shared_ptr<V3::Building> V3::EconomyManager::pickFavoriteBuilding(const SubState& subState,
	 const Sector& biggestSector,
	 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
	 const Production& production,
	 const MarketTracker& market) const
{
	std::shared_ptr<Building> favorite;
	double favoriteScore = 0;
	for (const auto& building: subState.getBuildings())
	{
		if (building->getWeight() < 0 || buildingGroups.isGovernmentFunded(building->getBuildingGroup()))
			continue;
		const auto& sectorName = nationalBudgets.getSectorName(building->getName());
		if (sectorName == biggestSector.getName())
			return building;

		// Art academies and such are not what a country builds with money it had meant for something else.
		if (sectorName && sectors.contains(*sectorName) && sectors.at(*sectorName)->isOwnBudgetOnly())
			continue;

		// Logging camps and wharves fit nearly everywhere. Picked by weight alone, they'd swallow everyone's leftovers, wanted or not.
		if (const double score = building->getWeight() * calcDemandFactor(building->getName(), production, market); !favorite || score > favoriteScore)
		{
			favorite = building;
			favoriteScore = score;
		}
	}
	return favorite;
}

double V3::EconomyManager::calcDemandFactor(const std::string& buildingName, const Production& production, const MarketTracker& market)
{
	// How wanted the building's goods are, each counted by its worth. Buildings that sell nothing are neither here nor there.
	const auto& worth = production.worth.find(buildingName);
	if (worth == production.worth.end() || worth->second.empty())
		return 1;

	double totalWorth = 0;
	double wantedWorth = 0;
	for (const auto& [good, value]: worth->second)
	{
		totalWorth += value;
		wantedWorth += value * std::clamp(market.getDemandRatio(good), 0.1, 10.0);
	}
	return wantedWorth / totalWorth;
}

std::shared_ptr<V3::Sector> V3::EconomyManager::getSectorWithMostBudget(const std::map<std::string, std::shared_ptr<Sector>>& sectors)
{
	auto maxIter = std::max_element(sectors.begin(), sectors.end(), [](const auto& lhs, const auto& rhs) {
		return lhs.second->getCPBudget() < rhs.second->getCPBudget();
	});

	return maxIter->second;
}

void V3::EconomyManager::buildBuilding(const std::shared_ptr<Building>& building,
	 const std::shared_ptr<SubState>& subState,
	 const std::shared_ptr<Sector>& sector,
	 const std::map<std::string, Law>& lawsMap,
	 const std::vector<std::shared_ptr<SubState>>& subStates,
	 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
	 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
	 const double defaultRatio,
	 MarketTracker& market,
	 const int maxLevels) const
{
	// SUBSTATE MUST SPEND ITS CP OR WE GET INFINITE LOOPS
	// Spend sector CP if possible

	// Pick a packet size!
	const int p = std::min(
		 Packet(*building, sector->getCPBudget(), econDefines.getPacketFactor(), *subState, subStates, lawsMap, techMap.getTechs(), stateTraits, buildingGroups)
			  .getSize(),
		 maxLevels);

	int cost = building->getConstructionCost() * p;
	subState->spendCPBudget(cost);
	sector->spendCP(cost);
	building->setLevel(building->getLevel() + p);

	// If arable, decrease arable land. This does have a side effect of no arable building being able to use more than 50% of the arable land
	const auto& arables = subState->getHomeState()->getArableResources();
	if (const auto& isArable = std::ranges::find(arables, building->getName()); isArable != arables.end())
	{
		subState->setResource("bg_agriculture", subState->getResource("bg_agriculture") - p);
	}

	// Track Demand
	market.integrateBuilding(*building,
		 p,
		 defaultRatio,
		 estimatedPMs,
		 PMGroups,
		 PMs,
		 buildingGroups,
		 estimatedOwnershipFracs,
		 lawsMap,
		 techMap.getTechs(),
		 stateTraits,
		 popTypeLoader.getPopTypes(),
		 buildings,
		 subState);
}

void V3::EconomyManager::removeSubStateIfFinished(std::vector<std::shared_ptr<SubState>>& subStates,
	 const std::vector<std::shared_ptr<SubState>>::iterator& subState,
	 const std::map<std::string, Law>& lawsMap) const
{
	if (!subState->get()->hasValidBuildings(buildingGroups, lawsMap, techMap.getTechs(), stateTraits))
	{
		if (subStates.size() >= 2)
		{
			// Carry over budget to current highest budgeted state.
			subStates[0]->spendCPBudget(-subState->get()->getCPBudget());
		}
		subStates.erase(subState);
	}
}

std::map<std::string, int> V3::EconomyManager::apportionInvestors(const int levels,
	 const std::map<std::string, double>& investorWeights,
	 std::map<std::string, double>& investorIOUs) const
{
	int apportionedLevels = 0;
	std::priority_queue<std::tuple<double, std::string>> hamiltonQueue;
	std::map<std::string, int> investorLevels;

	// First apply IOUs so that minority owners still get buildings now and then.
	for (const auto& [investor, IOU]: investorIOUs)
	{
		if (!investorWeights.contains(investor))
		{
			continue;
		}

		if (IOU > 1)
		{
			investorLevels[investor] += 1;
			apportionedLevels += 1;
			investorIOUs[investor] -= 1;
		}

		if (apportionedLevels == levels)
		{
			break;
		}
	}
	const int repaidLevels = apportionedLevels;

	for (const auto& [investor, weight]: investorWeights)
	{
		const double weightedLevels = weight * (levels - repaidLevels);
		double apportionment;
		const double IOU = std::modf(weightedLevels, &apportionment);
		apportionedLevels += static_cast<int>(apportionment);
		investorLevels[investor] += static_cast<int>(apportionment);
		hamiltonQueue.emplace(IOU, investor);
	}
	while (apportionedLevels < levels)
	{
		const auto& [_, investor] = hamiltonQueue.top();
		investorLevels[investor] += 1;
		apportionedLevels += 1;
		hamiltonQueue.pop();
	}
	while (!hamiltonQueue.empty())
	{
		const auto& [IOU, investor] = hamiltonQueue.top();

		const auto& it = investorIOUs.find(investor);
		if (it == investorIOUs.end())
		{
			investorIOUs.emplace(investor, IOU);
		}
		else
		{
			it->second += IOU;
		}
		hamiltonQueue.pop();
	}
	return investorLevels;
}

std::map<std::string, std::map<std::string, double>> V3::EconomyManager::estimateInvestorBuildings(const Country& country) const
{
	std::map<std::string, std::map<std::string, double>> buildingInvestorEstimates;

	for (const auto& building: ownershipLoader.getBuildingSectorMap() | std::views::keys)
	{
		double totalWeight = 0;
		std::map<std::string, double> investorWeights;
		const auto& ownershipMap = ownershipLoader.getOwnershipsFromBuilding(building);

		for (const auto& [type, data]: ownershipMap)
		{
			if (data.recognized && !hasCapitalists(country))
			{
				continue;
			}

			totalWeight += data.weight;
			if (const auto& findIter = type.find("building"); findIter != std::string::npos)
				investorWeights[type] = data.weight;
		}
		for (const auto& type: investorWeights | std::views::keys)
		{
			investorWeights[type] /= totalWeight;
		}
		for (const auto& [type, weight]: investorWeights)
		{
			const auto& data = ownershipMap.at(type);
			buildingInvestorEstimates[building][type] = weight - weight * (data.colonialFrac + data.financialCenterFrac);
		}
	}
	return buildingInvestorEstimates;
}

std::map<std::string, double> V3::EconomyManager::calcInvestorFractions(const std::map<std::string, OwnershipData>& ownershipMap, const Country& country)
{
	std::map<std::string, double> investorWeights;

	double totalWeight = 0;
	for (const auto& [type, investorData]: ownershipMap)
	{
		if (investorData.recognized && !hasCapitalists(country))
		{
			continue;
		}

		investorWeights[type] = investorData.weight;
		totalWeight += investorData.weight;
	}

	// Turn weights into fractions
	for (const auto& type: investorWeights | std::views::keys)
	{
		investorWeights[type] /= totalWeight;
	}

	return investorWeights;
}

void V3::EconomyManager::loadTerrainModifierMatrices(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Loading Terrain Modifier Matrices.";

	TerrainModifierLoader terrainModifierLoader;
	terrainModifierLoader.loadTerrainModifiers(filePath / "configurables/economy/terrain_econ_modifiers.txt");

	stateTerrainModifiers = terrainModifierLoader.getTerrainStateModifiers();
	buildingTerrainModifiers = terrainModifierLoader.getTerrainBuildingModifiers();

	Log(LogLevel::Info) << "<> Loaded " << stateTerrainModifiers.size() << " state and " << buildingTerrainModifiers.size() << " building terrain modifiers.";
}

void V3::EconomyManager::loadStateTraits(const commonItems::ModFilesystem& modFS)
{
	Log(LogLevel::Info) << "-> Loading State Traits.";

	StateModifierLoader stateModifierLoader;
	stateModifierLoader.loadStateModifiers(modFS);
	stateTraits = stateModifierLoader.getStateModifiers();

	Log(LogLevel::Info) << "<> Loaded " << stateTraits.size() << " state traits.";
}

void V3::EconomyManager::loadBuildingInformation(const commonItems::ModFilesystem& modFS)
{
	Log(LogLevel::Info) << "-> Loading building information.";

	BuildingLoader buildingLoader;
	BuildingGroupLoader buildingGroupLoader;
	ProductionMethodLoader PMLoader;
	ProductionMethodGroupLoader PMGroupLoader;

	buildingLoader.loadBuildings(modFS);
	buildingGroupLoader.loadBuildingGroups(modFS);
	PMLoader.loadPMs(modFS);
	PMGroupLoader.loadPMGroups(modFS);

	buildings = buildingLoader.getBuildings();
	buildingGroups = buildingGroupLoader.getBuildingGroups();
	PMs = PMLoader.getPMs();
	PMGroups = PMGroupLoader.getPMGroups();

	Log(LogLevel::Info) << "<> Loaded " << buildings.size() << " buildings, " << buildingGroups.getBuildingGroupMap().size() << " building groups, "
							  << PMs.size() << " PMs and " << PMGroups.size() << " PM groups.";
}

void V3::EconomyManager::loadBuildingMappings(const std::filesystem::path& filePath)
{
	buildingMapper.loadBuildingMappings(filePath / "configurables/economy/buildings_map.txt");
}

void V3::EconomyManager::loadPMMappings(const std::filesystem::path& filePath)
{
	PMMapper.loadRules(filePath / "configurables/economy/production_method_rules.txt");
}

void V3::EconomyManager::loadEconDefines(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Loading economy defines.";

	econDefines.loadEconDefines(filePath / "configurables/economy/econ_defines.txt");

	Log(LogLevel::Info) << "<> Economy defines loaded.";
}

void V3::EconomyManager::loadNationalBudgets(const std::filesystem::path& filePath)
{
	nationalBudgets.loadNationalBudget(filePath / "configurables/economy/national_budget.txt");
	nationalBudgets.buildBuildingSectorMap();
}

void V3::EconomyManager::loadOwnerships(const std::filesystem::path& filePath)
{
	ownershipLoader.loadOwnership(filePath / "configurables/economy/ownership.txt");
}

void V3::EconomyManager::loadTechMap(const commonItems::ModFilesystem& modFS)
{
	techMap.loadTechs(modFS);
}

void V3::EconomyManager::loadDemand(const commonItems::ModFilesystem& modFS)
{
	demand.loadGoods(modFS);
	demand.loadPopNeeds(modFS);
	demand.loadBuyPackages(modFS);
}

void V3::EconomyManager::loadPopTypes(const commonItems::ModFilesystem& modFS)
{
	popTypeLoader.loadPopTypes(modFS);
}
