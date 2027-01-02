#ifndef MILITARY_MANAGER_H
#define MILITARY_MANAGER_H
#include "Loaders/LawLoader/Law.h"
#include "ModLoader/ModFilesystem.h"
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

/* Armies and fleets. EU4 keeps every regiment and ship with its owner and home province. We map each to a Vic3 combat unit or
 * ship type by its unit type (infantry, heavy_ship...) and its owner's technology, put regiments in the state of their home, and
 * scale it all down so the world holds as many battalions and ships as vanilla's 1836 does, and no more artillery. Countries whose
 * army is more than their people can support (battalions_per_million in unit_map.txt) raise only what they can, so the world ends
 * up with less.
 * Vic3 raises the barracks for combat units by itself, so military formations are all we write. One army per strategic region a
 * country has troops in, one fleet per country.
 */

namespace mappers
{
class ProvinceMapper;
class UnitTypeMapper;
} // namespace mappers
namespace V3
{
class ClayManager;
class Country;

struct CombatUnit
{
	std::string type;
	std::string stateName;
	bool conscript = false;
	int count = 0;
	bool operator==(const CombatUnit&) const = default;
};

struct MilitaryFormation
{
	bool fleet = false;
	std::string hqRegion;
	std::vector<CombatUnit> combatUnits; // armies
	std::map<std::string, int> ships;	 // fleets: ship type -> count
};

class MilitaryManager
{
  public:
	MilitaryManager() = default;

	// Battalions and ships in vanilla's history/military_formations. That's the world's size we aim for.
	void countVanillaForces(const commonItems::ModFilesystem& modFS);
	void countVanillaForces(std::istream& theStream);
	void setVanillaForces(const int battalions, const int ships, const int artillery = 0)
	{
		vanillaBattalions = battalions;
		vanillaArtillery = artillery;
		vanillaShips = ships;
	}

	void convertForces(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const ClayManager& clayManager,
		 const mappers::ProvinceMapper& provinceMapper,
		 const mappers::UnitTypeMapper& unitTypeMapper,
		 const std::map<std::string, Law>& lawsMap);

	// The steps of convertForces. Regiments and ships are tallied by V3 tag and the state of their home, then scaled and raised.
	// EU4 has no levies, but conscripts are where full barracks overflow to, so the flag stays.
	void addRegiments(const std::string& tag, const std::string& stateName, const std::string& category, bool levy, int count);
	void addShips(const std::string& tag, const std::string& stateName, const std::string& category, int count);
	void raiseForces(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const ClayManager& clayManager,
		 const mappers::UnitTypeMapper& unitTypeMapper,
		 const std::map<std::string, Law>& lawsMap);

	[[nodiscard]] auto getVanillaBattalions() const { return vanillaBattalions; }
	[[nodiscard]] auto getVanillaArtillery() const { return vanillaArtillery; } // also among battalions
	[[nodiscard]] auto getVanillaShips() const { return vanillaShips; }
	[[nodiscard]] const auto& getFormations() const { return formations; } // tag -> formations

  private:
	void countForces(const std::map<std::string, std::shared_ptr<Country>>& countries);

	int vanillaBattalions = 0;
	int vanillaArtillery = 0;
	int vanillaShips = 0;
	int eu4Regiments = 0;
	int eu4Artillery = 0;
	int eu4Ships = 0;
	std::map<std::string, std::map<std::tuple<std::string, std::string, bool>, int>> regiments; // tag -> (state, category, levy) -> count
	std::map<std::string, std::map<std::pair<std::string, std::string>, int>> ships;				  // tag -> (state, category) -> count

	std::map<std::string, std::vector<MilitaryFormation>> formations;
};
} // namespace V3

#endif // MILITARY_MANAGER_H
