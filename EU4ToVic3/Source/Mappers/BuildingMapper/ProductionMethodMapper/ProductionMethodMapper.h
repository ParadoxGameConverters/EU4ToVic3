#ifndef PRODUCTION_METHOD_MAPPER_H
#define PRODUCTION_METHOD_MAPPER_H
#include "Parser.h"
#include "ProductionMethodMapping.h"
#include <filesystem>

namespace V3
{
class Building;
class ProductionMethodGroup;
class ProductionMethod;
class Country;
} // namespace V3
namespace mappers
{
using PmIndex = int;
using PmFraction = double;
using PmGroup = std::string;
class ProductionMethodMapper: commonItems::parser
{
  public:
	ProductionMethodMapper() = default;
	void loadRules(const std::filesystem::path& filePath);
	// Upgrades stop before a PM needing goods that aren't available. Without a list of those, everything is.
	void applyRules(const V3::Country& country,
		 const std::map<std::string, V3::ProductionMethod>& PMs,
		 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups,
		 const std::optional<std::set<std::string>>& availableGoods = std::nullopt) const;

	[[nodiscard]] const auto& getRules() const { return buildingToRules; }
	[[nodiscard]] const auto& getAdministrationCap() const { return administrationCap; } // the most advanced administration PM to run

	// demandEstimates helper
	[[nodiscard]] std::map<PmGroup, std::tuple<PmIndex, PmFraction>> estimatePMs(const V3::Country& country,
		 const std::map<std::string, V3::ProductionMethod>& PMs,
		 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups,
		 const std::map<std::string, V3::Building>& buildings) const;

  private:
	void registerKeys();

	// applyRules helpers
	[[nodiscard]] static std::set<std::string> getCountryBuildingTypes(const V3::Country& country);
	[[nodiscard]] static std::vector<std::shared_ptr<V3::Building>> getBuiltBuildings(const V3::Country& country, const std::string& buildingType);
	[[nodiscard]] static std::vector<std::shared_ptr<V3::Building>> pickBuildings(const std::vector<std::shared_ptr<V3::Building>>& buildings, double percent);
	[[nodiscard]] static std::vector<std::optional<size_t>> findLevelSums(const std::vector<std::shared_ptr<V3::Building>>& buildings, int totalLevels);
	[[nodiscard]] static int closestLevelSum(const std::vector<std::optional<size_t>>& lastBuildingPerSum, double target);
	[[nodiscard]] static std::vector<std::shared_ptr<V3::Building>> traceLevelSum(const std::vector<std::shared_ptr<V3::Building>>& buildings,
		 const std::vector<std::optional<size_t>>& lastBuildingPerSum,
		 int levelSum);
	[[nodiscard]] static std::optional<std::pair<std::string, std::string>> pickPM(const V3::Country& country,
		 const std::string& targetName,
		 const V3::Building& building,
		 const std::map<std::string, V3::ProductionMethod>& PMs,
		 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups,
		 const std::optional<std::set<std::string>>& availableGoods);
	[[nodiscard]] static std::tuple<PmIndex, PmFraction> estimateConfiguredPM(const std::string& PMGroup,
		 const std::vector<PMRule>& rules,
		 const V3::Country& country,
		 const std::map<std::string, V3::ProductionMethod>& PMs,
		 const std::map<std::string, V3::ProductionMethodGroup>& PMGroups);
	[[nodiscard]] static int upgradePMTechbound(const std::vector<std::string>& groupPMs,
		 const V3::Country& country,
		 const std::string& targetName,
		 const std::map<std::string, V3::ProductionMethod>& PMs,
		 const std::optional<std::set<std::string>>& availableGoods = std::nullopt);
	[[nodiscard]] static bool hasGoodsFor(const V3::ProductionMethod& PM,
		 const V3::ProductionMethod& basicPM,
		 const std::optional<std::set<std::string>>& availableGoods);
	[[nodiscard]] static int pickPMLawbound(const std::vector<std::string>& groupPMs,
		 const V3::Country& country,
		 const std::map<std::string, V3::ProductionMethod>& PMs);

	std::map<std::string, std::vector<PMRule>> buildingToRules; // building_name -> PMRules
	std::optional<std::string> administrationCap;
};
} // namespace mappers

#endif // PRODUCTION_METHOD_MAPPER_H