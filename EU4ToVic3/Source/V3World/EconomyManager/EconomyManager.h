#ifndef ECONOMY_MANAGER_H
#define ECONOMY_MANAGER_H
#include "Building/Building.h"
#include "Building/BuildingGroups.h"
#include "BuildingMapper/BuildingMapper.h"
#include "BuildingMapper/ProductionMethodMapper/ProductionMethodMapper.h"
#include "ClayManager/State/StateModifier.h"
#include "Configuration.h"
#include "CultureMapper/CultureDefinitionLoader/CultureDef.h"
#include "Demand/MarketTracker.h"
#include "EconomyManager/Building/ProductionMethods/ProductionMethod.h"
#include "EconomyManager/Building/ProductionMethods/ProductionMethodGroup.h"
#include "Loaders/BuildingLoader/OwnershipLoader/OwnershipLoader.h"
#include "Loaders/DefinesLoader/EconDefinesLoader.h"
#include "Loaders/DefinesLoader/Vic3DefinesLoader.h"
#include "Loaders/DemandLoader/DemandLoader.h"
#include "Loaders/NationalBudgetLoader/NationalBudgetLoader.h"
#include "Loaders/PopLoader/PopTypeLoader.h"
#include "Loaders/TechLoader/TechLoader.h"
#include "PoliticalManager/PoliticalManager.h"
#include "ReligionMapper/ReligionDefinitionLoader/ReligionDef.h"
#include <limits>

namespace mappers
{
class UnitTypeMapper;
} // namespace mappers
namespace V3
{
class Country;
class Sector;
struct MilitaryFormation;
class SuperRegion;
class VanillaBuildingLoader;
/*
 * PreReqs: Clay(Substates merged under the right country), Pops, Laws, Tech
 * all must be converted first.
 *
 *
 * Primarily handles buildings
 * 1. Load in centralized countries.
 * 2. Read in Mappers & Configs.
 * 3. Prepare country specific estimates. Ownership fractions, PMs used, PM fractions, etc.
 * 4. Bureaucracy! Have to handle it separate for game balance. Hand out generation that ~ matches need.
 * 4b. Ports! One per landmass of a country (ClayManager::designatePortSites), so no part of a market is cut off.
 * 5. For each centralized country get a CP budget based on fronter option.
 * 6. For each substate in a centralized country get a CP budget based on fronter option and terrain/state modifiers.
 * 6b. Dev push and vanilla go the other way: substates get their budgets from vanilla's industry, and countries have what their substates do.
 * 7. Figure out the "national budget" of each country using the sector blueprints in NationalBudgetLoader.
 * 7b. NationalBudget is a list of sectors like 30% Farming, 25% Light Industry, etc.
 * 7c. Each Sector has a list of buildings that fall under it.
 * 8. Each Substate scores buildings based on market demand, EU4 buildings, terrain, state modifiers, and other factors.
 * 8b. Only buildings that are valid (resource/tech-wise) are scored.
 * 9. A negotiation between the states and their country about what to build.
 * 9b. The state w/ the most CP asks to build it's highest scoring building.
 * 9c. The country says, that building is in sector A and as a country we have X CP to spend in that sector.
 * 9d. The state then builds as many buildings of that kind as it can, limited by capacity, packet size and sector CP.
 * 9e. Before every such turn, whatever the standing buildings lack gets its supplier first: administrations want paper, paper mills want wood.
 * 9f. A bunch of small details that make this flow until all CP is assigned. Repeat for each country.
 *
 * 9g. Naval administrations! Fleets are raised after the economy, and their crews need sailors.
 * 10. Now that buildings are built, we assign investors/owners using ownership sector blueprints
 * 11. Set Production Methods from a config file.
 *
 * This *should* give nice diverse, sensible, game-balanced economies while maintaining a reasonable configuration footprint.
 */
class EconomyManager
{
  public:
	EconomyManager() = default;
	void loadCentralizedStates(const std::map<std::string, std::shared_ptr<Country>>& countries);
	void loadMappersAndConfigs(const commonItems::ModFilesystem& modFS, const std::filesystem::path& filePath = "");

	void assignCountryCPBudgets(Configuration::ECONOMY economyType,
		 Configuration::STARTDATE startDate,
		 const DatingData& dateData,
		 const PoliticalManager& politicalManager,
		 bool vn = false) const;
	void assignSubStateCPBudgets(Configuration::ECONOMY economyType) const;
	// Economies by region: every state starts from what its vanilla buildings are worth. Dev push then pools the industry of each superregion
	// and states compete for it with what was invested in them in EU4. These replace the two above.
	[[nodiscard]] static bool isRegional(Configuration::ECONOMY economyType);
	void loadVanillaIndustry(const VanillaBuildingLoader& vanillaBuildings);
	void assignRegionalCPBudgets(Configuration::ECONOMY economyType,
		 Configuration::STARTDATE startDate,
		 const DatingData& dateData,
		 const std::map<std::string, std::shared_ptr<SuperRegion>>& superRegions) const;
	void balanceNationalBudgets() const;
	void buildBuildings(const std::map<std::string, Law>& lawsMap,
		 const std::map<std::string, mappers::CultureDef>& cultures,
		 const std::map<std::string, mappers::ReligionDef>& religions,
		 const Vic3DefinesLoader& defines) const;
	// Fleets can't leave port without sailors, and only naval administrations recruit those.
	void establishNavalAdministrations(const std::map<std::string, std::vector<MilitaryFormation>>& formations,
		 const mappers::UnitTypeMapper& unitTypeMapper) const;
	void investCapital(const std::map<std::string, std::shared_ptr<Country>>& countries) const;
	void setPMs() const;

	[[nodiscard]] const auto& getCentralizedCountries() const { return centralizedCountries; }

  private:
	static double calculatePopDistanceFactor(int countryPopulation, double geoMeanPopulation);
	static double calculateDateFactor(Configuration::STARTDATE startDate, const DatingData& dateData);
	static std::map<std::string, double> calcInvestorFractions(const std::map<std::string, OwnershipData>& buildingOwnershipMap, const Country& country);

	// Budget fxns set weight for all countries, accumulates the total weight, and returns a modifier to the globalCP pool (if any).
	[[nodiscard]] std::pair<double, double> countryBudgetCalcs(Configuration::ECONOMY economyType) const; // Return total weight, any special factors
	[[nodiscard]] std::pair<double, double> civLevelCountryBudgets() const;
	[[nodiscard]] std::pair<double, double> devCountryBudgets() const;
	[[nodiscard]] double getBaseSubStateWeight(const std::shared_ptr<SubState>& subState, Configuration::ECONOMY economyType) const;

	[[nodiscard]] double calculateGeoMeanCentralizedPops() const;
	[[nodiscard]] std::string pickBureaucracyPM(const Country& country) const;
	[[nodiscard]] std::optional<std::string> pickBasicPM(const Country& country, const std::string& PMGroupName) const;
	[[nodiscard]] bool isPMLegal(const Country& country, const std::string& PMName) const;
	[[nodiscard]] double calculateGlobalPopFactor(const PoliticalManager& politicalManager) const;
	[[nodiscard]] double calculateTerrainMultiplier(const std::shared_ptr<SubState>& subState) const;
	[[nodiscard]] double calculateStateTraitMultiplier(const std::shared_ptr<SubState>& subState) const;
	[[nodiscard]] double getDensityFactor(double perCapitaDev) const;

	void establishBureaucracy(const Country& country, const std::map<std::string, Law>& lawsMap, const Vic3DefinesLoader& defines) const;
	void hardcodePorts(const Country& country) const;
	void integrateHardcodedBuildings(const Country& country,
		 double defaultRatio,
		 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
		 const std::map<std::string, Law>& lawsMap,
		 const std::map<std::string, PopType>& popTypes,
		 MarketTracker& market) const;
	void distributeBudget(double globalCP, double totalIndustryScore) const;

	// states vanilla left without industry -> what an average state around them has.
	[[nodiscard]] std::map<std::string, double> estimateMissingIndustry(const std::map<std::string, std::shared_ptr<SuperRegion>>& superRegions) const;
	[[nodiscard]] static double calculateStateShare(const SubState& subState);
	struct RegionalIndustry
	{
		std::shared_ptr<SubState> subState;
		double vanillaCP = 0;
		std::optional<double> investment; // per EU4 province
		double staffableCP = 0;				 // what there are people for
	};
	[[nodiscard]] double calculateIndustryCP(const RegionalIndustry& industry, double averageInvestment) const;
	[[nodiscard]] double findAverageInvestment(const std::vector<RegionalIndustry>& industries, double pool) const;

	[[nodiscard]] std::vector<std::shared_ptr<SubState>> prepareSubStatesByBudget(const std::shared_ptr<Country>& country,
		 const std::map<std::string, Law>& lawsMap) const;
	// What a level of each building makes, by the PMs we expect the country to run.
	struct Production
	{
		std::map<std::string, std::map<std::string, double>> suppliers; // good -> buildings it's a main product of -> amount
		std::map<std::string, std::map<std::string, double>> worth;		 // building -> goods it makes -> amount at base price
		std::map<std::string, double> food;										 // building that mostly feeds people -> food it makes at base price
	};
	[[nodiscard]] bool negotiateBuilding(const std::shared_ptr<SubState>& subState,
		 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
		 const std::map<std::string, Law>& lawsMap,
		 const std::vector<std::shared_ptr<SubState>>& subStates,
		 const Production& production,
		 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
		 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
		 double defaultRatio,
		 MarketTracker& marketTracker) const;
	[[nodiscard]] std::map<std::string, std::tuple<int, double>> estimatePMs(const Country& country) const;

	// realm (the tag of its topmost overlord) -> goods its buildings make. Subjects trade with their overlord.
	[[nodiscard]] std::map<std::string, std::set<std::string>> gatherRealmGoods() const;
	[[nodiscard]] std::string getRealm(const Country& country) const;
	[[nodiscard]] Production estimateProduction(const std::map<std::string, std::tuple<int, double>>& estimatedPMs) const;
	[[nodiscard]] bool buildSupplier(const std::vector<std::shared_ptr<SubState>>& subStates,
		 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
		 const std::map<std::string, Law>& lawsMap,
		 const Production& production,
		 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
		 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
		 double defaultRatio,
		 MarketTracker& marketTracker) const;
	// Builds one packet of farms, wharves and the like if people need more food than there is. Returns whether it did.
	[[nodiscard]] bool buildFoodSupplier(const std::vector<std::shared_ptr<SubState>>& subStates,
		 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
		 const std::map<std::string, Law>& lawsMap,
		 const Production& production,
		 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
		 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
		 double defaultRatio,
		 MarketTracker& marketTracker) const;
	[[nodiscard]] std::map<std::string, double> getFoodPrices() const;
	struct SupplierOffer
	{
		std::shared_ptr<Building> building;
		std::shared_ptr<SubState> subState;
		int levels = 0;
	};
	// Where to build what, out of suppliers (building -> what a level of it supplies), to get the most of what's missing for the money.
	// Appeal (building -> factor) sets suppliers apart that make different things.
	[[nodiscard]] std::optional<SupplierOffer> findBestSupplier(const std::vector<std::shared_ptr<SubState>>& subStates,
		 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
		 const std::map<std::string, Law>& lawsMap,
		 const std::map<std::string, double>& suppliers,
		 double missing,
		 const std::map<std::string, double>& appeal = {}) const;
	[[nodiscard]] std::shared_ptr<Sector> pickSupplierSector(const Building& supplier, const std::map<std::string, std::shared_ptr<Sector>>& sectors) const;
	[[nodiscard]] std::shared_ptr<Building> pickFavoriteBuilding(const SubState& subState,
		 const Sector& biggestSector,
		 const std::map<std::string, std::shared_ptr<Sector>>& sectors,
		 const Production& production,
		 const MarketTracker& marketTracker) const;
	[[nodiscard]] static double calcDemandFactor(const std::string& buildingName, const Production& production, const MarketTracker& marketTracker);
	[[nodiscard]] static std::shared_ptr<Sector> getSectorWithMostBudget(const std::map<std::string, std::shared_ptr<Sector>>& sectors);
	void buildBuilding(const std::shared_ptr<Building>& building,
		 const std::shared_ptr<SubState>& subState,
		 const std::shared_ptr<Sector>& sector,
		 const std::map<std::string, Law>& lawsMap,
		 const std::vector<std::shared_ptr<SubState>>& subStates,
		 const std::map<std::string, std::tuple<int, double>>& estimatedPMs,
		 const std::map<std::string, std::map<std::string, double>>& estimatedOwnershipFracs,
		 double defaultRatio,
		 MarketTracker& marketTracker,
		 int maxLevels = std::numeric_limits<int>::max()) const;
	void removeSubStateIfFinished(std::vector<std::shared_ptr<SubState>>& subStates,
		 const std::vector<std::shared_ptr<SubState>>::iterator& subState,
		 const std::map<std::string, Law>& lawsMap) const;

	[[nodiscard]] std::map<std::string, int> apportionInvestors(int levels,
		 const std::map<std::string, double>& investorWeights,
		 std::map<std::string, double>& investorIOUs) const;
	[[nodiscard]] std::map<std::string, std::map<std::string, double>> estimateInvestorBuildings(const Country& country) const;

	void loadTerrainModifierMatrices(const std::filesystem::path& filePath = "");
	void loadStateTraits(const commonItems::ModFilesystem& modFS);
	void loadBuildingInformation(const commonItems::ModFilesystem& modFS);
	void loadBuildingMappings(const std::filesystem::path& filePath = "");
	void loadPMMappings(const std::filesystem::path& filePath = "");
	void loadEconDefines(const std::filesystem::path& filePath = "");
	void loadNationalBudgets(const std::filesystem::path& filePath = "");
	void loadOwnerships(const std::filesystem::path& filePath = "");
	void loadTechMap(const commonItems::ModFilesystem& modFS);
	void loadDemand(const commonItems::ModFilesystem& modFS);
	void loadPopTypes(const commonItems::ModFilesystem& modFS);


	std::vector<std::shared_ptr<Country>> centralizedCountries;

	EconDefinesLoader econDefines;
	NationalBudgetLoader nationalBudgets;
	mappers::ProductionMethodMapper PMMapper;
	OwnershipLoader ownershipLoader;

	TechLoader techMap;

	std::map<std::string, StateModifier> stateTraits;
	std::map<std::string, double> stateTerrainModifiers;
	std::map<std::string, std::map<std::string, double>> buildingTerrainModifiers;

	mappers::BuildingMapper buildingMapper;
	std::map<std::string, Building> buildings;
	BuildingGroups buildingGroups;
	std::map<std::string, ProductionMethod> PMs;
	std::map<std::string, ProductionMethodGroup> PMGroups;

	DemandLoader demand;
	PopTypeLoader popTypeLoader;

	std::map<std::string, double> vanillaIndustry; // state -> CP its vanilla buildings are worth
};
} // namespace V3


#endif // ECONOMY_MANAGER_H