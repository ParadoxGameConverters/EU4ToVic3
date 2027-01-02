#include "MilitaryManager.h"
#include "ClayManager/ClayManager.h"
#include "ClayManager/State/SubState.h"
#include "CountryManager/EU4Country.h"
#include "Log.h"
#include "PoliticalManager/Country/Country.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "UnitTypeMapper/UnitTypeMapper.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <ranges>
#include <sstream>

namespace
{
const std::string artilleryCategory = "artillery"; // EU4's name for it. Vic3's types all end with the same word.

bool isIdentifierChar(const char c)
{
	return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == ':';
}

// Sums "key = { ... count = N ... }" blocks in script text, a block without a count being one. History files are full of ?= and
// scopes our parser has no business with, so we read them as text. With "mention" given, only blocks that mention it count.
int sumBlocks(const std::string& text, const std::string& key, const std::string& mention = {})
{
	auto total = 0;
	size_t position = 0;
	while ((position = text.find(key, position)) != std::string::npos)
	{
		const auto start = position;
		position += key.size();
		if (start > 0 && isIdentifierChar(text[start - 1]))
			continue;
		if (position < text.size() && isIdentifierChar(text[position]))
			continue;
		const auto brace = text.find_first_not_of(" \t\r\n=", position);
		if (brace == std::string::npos || text[brace] != '{' || text.find('=', position) > brace)
			continue;
		const auto end = text.find('}', brace);
		if (end == std::string::npos)
			break;
		const auto block = text.substr(brace + 1, end - brace - 1);
		position = end;
		if (block.find(mention) == std::string::npos)
			continue;
		auto count = 1;
		if (const auto countPos = block.find("count"); countPos != std::string::npos)
			if (const auto valuePos = block.find_first_not_of(" \t\r\n=", countPos + 5); valuePos != std::string::npos)
			{
				std::stringstream countStream(block.substr(valuePos));
				countStream >> count;
			}
		total += count;
	}
	return total;
}

std::string stripComments(const std::string& text)
{
	std::string stripped;
	stripped.reserve(text.size());
	auto inComment = false;
	for (const auto c: text)
	{
		if (c == '#')
			inComment = true;
		else if (c == '\n')
			inComment = false;
		if (!inComment)
			stripped += c;
	}
	return stripped;
}

// What the army law allows of a building in every state. Nothing if no law of ours says, and then there's nothing to hold us back.
std::optional<int> getLawCap(const V3::Country& country, const std::string& building, const std::map<std::string, V3::Law>& lawsMap)
{
	std::optional<int> cap;
	for (const auto& law: country.getProcessedData().laws)
		if (const auto& itr = lawsMap.find(law); itr != lawsMap.end() && itr->second.maxBuildingLevels.contains(building))
			cap = cap.value_or(0) + itr->second.maxBuildingLevels.at(building);
	return cap;
}

template <typename Key> double sumUp(const std::map<Key, double>& amounts)
{
	auto total = 0.0;
	for (const auto amount: amounts | std::views::values)
		total += amount;
	return total;
}

// Rounds amounts so they still add up to the rounded total. Largest remainders get the leftovers.
template <typename Key> std::map<Key, int> roundOff(const std::map<Key, double>& amounts)
{
	auto target = static_cast<int>(std::lround(sumUp(amounts)));

	std::map<Key, int> scaled;
	std::vector<std::pair<double, Key>> remainders;
	for (const auto& [key, exact]: amounts)
	{
		const auto whole = static_cast<int>(std::floor(exact));
		if (whole > 0)
			scaled[key] = whole;
		target -= whole;
		remainders.emplace_back(exact - whole, key);
	}
	std::ranges::stable_sort(remainders, [](const auto& a, const auto& b) {
		return a.first > b.first;
	});
	for (const auto& key: remainders | std::views::values)
	{
		if (target <= 0)
			break;
		++scaled[key];
		--target;
	}
	return scaled;
}

// How many Vic3 battalions or ships one of EU4's makes.
struct ForceRatios
{
	double artillery = 0;
	double otherRegiments = 0;
	double ships = 0;
};

using Regiments = std::map<std::tuple<std::string, std::string, bool>, int>; // (state, category, levy) -> count
using Battalions = std::map<std::tuple<std::string, std::string, bool>, double>;

Battalions scaleRegiments(const Regiments& regiments, const ForceRatios& ratios)
{
	Battalions battalions;
	for (const auto& [key, count]: regiments)
		battalions[key] = count * (std::get<1>(key) == artilleryCategory ? ratios.artillery : ratios.otherRegiments);
	return battalions;
}

// An army beyond the country's means would bankrupt it, so all of it shrinks alike. Returns how many battalions went home.
double trimToMeans(Battalions& battalions, const V3::Country& country, const std::optional<double>& battalionsPerMillion)
{
	if (!battalionsPerMillion)
		return 0;
	const auto total = sumUp(battalions);
	const auto affordable = std::ceil(country.getPopCount() / 1000000.0 * *battalionsPerMillion);
	if (total <= affordable)
		return 0;
	for (auto& amount: battalions | std::views::values)
		amount *= affordable / total;
	return total - affordable;
}

std::map<std::pair<std::string, std::string>, int> scaleShips(const std::map<std::pair<std::string, std::string>, int>& ships, const double ratio)
{
	std::map<std::pair<std::string, std::string>, double> scaled;
	for (const auto& [key, count]: ships)
		scaled[key] = count * ratio;
	return roundOff(scaled);
}

// Which strategic region a state is in. The answer takes a search through all of them and we ask a lot, so we remember.
class RegionFinder
{
  public:
	explicit RegionFinder(const V3::ClayManager& clayManager): clayManager(clayManager) {}

	[[nodiscard]] const std::optional<std::string>& getStrategicRegionName(const std::string& stateName)
	{
		if (const auto& itr = regions.find(stateName); itr != regions.end())
			return itr->second;
		return regions.emplace(stateName, clayManager.getParentRegionName(stateName)).first->second; // Our regions are Vic3's strategic regions.
	}

  private:
	const V3::ClayManager& clayManager;
	std::map<std::string, std::optional<std::string>> regions;
};

struct ForceCounters
{
	int battalions = 0;
	int ships = 0;
	int moved = 0;
	int conscripted = 0;
	int dropped = 0;
	int landlocked = 0;
	double unaffordable = 0;
};

// One country's states and the battalions placed in them while its forces are raised.
// A battalion needs a level of barracks (conscripts one of a conscription center) in its state, and the army law caps those levels
// in every state. Vic3 disbands whatever doesn't fit, so we fit it ourselves: first into our other states, nearest first, then
// into the conscript pool. Vic3 adds those levels on top of what our economy already built there, so the built ones count too.
class Garrison
{
  public:
	Garrison(const V3::Country& country, RegionFinder& regionFinder, const std::optional<int>& barrackCap, const std::optional<int>& conscriptCap):
		 regionFinder(regionFinder),
		 capital(country.getProcessedData().capitalStateName),
		 barrackCap(barrackCap),
		 conscriptCap(conscriptCap)
	{
		for (const auto& subState: country.getSubStates())
		{
			const auto& stateName = subState->getHomeStateName();
			ownedStates.emplace(stateName);
			if (subState->isCoastal())
				coastalStates.emplace(stateName);
			for (const auto& building: subState->getBuildings())
				if (building->getName() == "building_barrack")
					used[{stateName, false}] += building->getLevel();
				else if (building->getName() == "building_conscription_center")
					used[{stateName, true}] += building->getLevel();
		}
	}

	// Troops from land we no longer hold muster at the capital.
	[[nodiscard]] std::string stationedIn(const std::string& stateName) const
	{
		if (ownedStates.contains(stateName))
			return stateName;
		if (ownedStates.contains(capital))
			return capital;
		return {};
	}

	int place(const V3::CombatUnit& unit)
	{
		const auto& cap = unit.conscript ? conscriptCap : barrackCap;
		auto& taken = used[{unit.stateName, unit.conscript}];
		const auto fits = cap ? std::min(unit.count, std::max(0, *cap - taken)) : unit.count;
		if (fits > 0)
		{
			placed.emplace_back(V3::CombatUnit{unit.type, unit.stateName, unit.conscript, fits});
			taken += fits;
		}
		return unit.count - fits; // what's left over
	}

	[[nodiscard]] std::vector<std::string> nearestStates(const std::string& origin) const
	{
		std::vector<std::string> nearest{origin};
		const auto& originRegion = regionFinder.getStrategicRegionName(origin);
		for (const auto sameRegion: {true, false})
			for (const auto& stateName: ownedStates)
				if (stateName != origin && (regionFinder.getStrategicRegionName(stateName) == originRegion) == sameRegion)
					nearest.emplace_back(stateName);
		return nearest;
	}

	// Ships berth at the nearest coast we hold, same region first. A fleet from an inland state (or an inland capital, for
	// ships of lost ports) would have no HQ and Vic3 would drop it.
	[[nodiscard]] std::string berthedIn(const std::string& stateName) const
	{
		if (stateName.empty())
			return {};
		for (const auto& candidate: nearestStates(stateName))
			if (coastalStates.contains(candidate))
				return candidate;
		return {};
	}

	[[nodiscard]] const auto& getPlaced() const { return placed; }

  private:
	RegionFinder& regionFinder;
	std::set<std::string> ownedStates;
	std::set<std::string> coastalStates; // Vic3 only bases a fleet in a region where we hold a coastal state.
	const std::string& capital;
	std::optional<int> barrackCap;
	std::optional<int> conscriptCap;
	std::map<std::pair<std::string, bool>, int> used; // (state, conscript) -> levels taken
	std::vector<V3::CombatUnit> placed;
};

// Places scaled regiments in their states and returns what didn't fit.
std::vector<V3::CombatUnit> placeRegiments(Garrison& garrison,
	 const std::map<std::tuple<std::string, std::string, bool>, int>& scaledRegiments,
	 const mappers::UnitTypeMapper& unitTypeMapper,
	 const std::set<std::string>& techs)
{
	std::vector<V3::CombatUnit> overflow;
	for (const auto& [key, count]: scaledRegiments)
	{
		const auto& [homeState, category, levy] = key;
		const auto stateName = garrison.stationedIn(homeState);
		const auto& type = unitTypeMapper.matchUnitType(category, techs);
		if (stateName.empty() || !type)
			continue;
		const V3::CombatUnit unit{*type, stateName, levy, count};
		if (const auto leftover = garrison.place(unit); leftover > 0)
			overflow.emplace_back(V3::CombatUnit{*type, stateName, levy, leftover});
	}
	return overflow;
}

// Fits an overflowing unit into our other states, nearest first, then into the conscript pool. Returns what fits nowhere.
int rehouse(Garrison& garrison, V3::CombatUnit unit, ForceCounters& counters)
{
	const auto origin = unit.stateName;
	const auto regular = !unit.conscript;
	for (const auto conscripted: {false, true})
	{
		if (conscripted && !regular)
			break; // A levy has nowhere else to go.
		const auto asConscript = !regular || conscripted;
		unit.conscript = asConscript;
		for (const auto& stateName: garrison.nearestStates(origin))
		{
			if (unit.count == 0)
				break;
			unit.stateName = stateName;
			const auto before = unit.count;
			unit.count = garrison.place(unit);
			if (conscripted)
				counters.conscripted += before - unit.count;
			else if (stateName != origin)
				counters.moved += before - unit.count;
		}
		if (unit.count == 0)
			break;
	}
	return unit.count;
}

std::map<std::string, V3::MilitaryFormation> formArmies(const std::vector<V3::CombatUnit>& placed, RegionFinder& regionFinder, ForceCounters& counters)
{
	std::map<std::string, V3::MilitaryFormation> armies; // by hq region
	for (const auto& unit: placed)
	{
		const auto& region = regionFinder.getStrategicRegionName(unit.stateName);
		if (!region)
			continue;
		auto& army = armies[*region];
		army.hqRegion = *region;
		const auto unitItr = std::ranges::find_if(army.combatUnits, [&](const auto& other) {
			return other.type == unit.type && other.stateName == unit.stateName && other.conscript == unit.conscript;
		});
		if (unitItr != army.combatUnits.end())
			unitItr->count += unit.count;
		else
			army.combatUnits.emplace_back(unit);
		counters.battalions += unit.count;
	}
	return armies;
}

// Nothing if the fleet has no ships or no HQ.
std::optional<V3::MilitaryFormation> formFleet(const Garrison& garrison,
	 const std::map<std::pair<std::string, std::string>, int>& scaledShips,
	 const mappers::UnitTypeMapper& unitTypeMapper,
	 const std::set<std::string>& techs,
	 RegionFinder& regionFinder,
	 ForceCounters& counters)
{
	V3::MilitaryFormation fleet;
	fleet.fleet = true;
	std::map<std::string, int> shipsByState;
	for (const auto& [key, count]: scaledShips)
	{
		const auto& [homeState, category] = key;
		const auto& type = unitTypeMapper.matchUnitType(category, techs);
		const auto stateName = garrison.berthedIn(garrison.stationedIn(homeState));
		if (!type)
			continue;
		if (stateName.empty())
		{
			counters.landlocked += count;
			continue;
		}
		fleet.ships[*type] += count;
		shipsByState[stateName] += count;
		counters.ships += count;
	}
	// The fleet sits where most of its ships came from.
	if (const auto& home = std::ranges::max_element(shipsByState,
			  {},
			  [](const auto& entry) {
				  return entry.second;
			  });
		 home != shipsByState.end())
		if (const auto& region = regionFinder.getStrategicRegionName(home->first); region)
			fleet.hqRegion = *region;
	if (fleet.ships.empty() || fleet.hqRegion.empty())
		return std::nullopt;
	return fleet;
}
} // namespace

void V3::MilitaryManager::countVanillaForces(const commonItems::ModFilesystem& modFS)
{
	for (const auto& file: modFS.GetAllFilesInFolder("common/history/military_formations"))
	{
		if (file.extension() != ".txt")
			continue;
		std::ifstream theStream(file);
		countVanillaForces(theStream);
	}
	Log(LogLevel::Info) << "<> Vanilla fields " << vanillaBattalions << " battalions, " << vanillaArtillery << " of them artillery, and " << vanillaShips
							  << " ships.";
}

void V3::MilitaryManager::countVanillaForces(std::istream& theStream)
{
	std::stringstream buffer;
	buffer << theStream.rdbuf();
	const auto text = stripComments(buffer.str());
	vanillaBattalions += sumBlocks(text, "combat_unit");
	vanillaArtillery += sumBlocks(text, "combat_unit", artilleryCategory);
	vanillaShips += sumBlocks(text, "ship") + sumBlocks(text, "create_ship");
}

void V3::MilitaryManager::convertForces(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const ClayManager& clayManager,
	 const mappers::ProvinceMapper& provinceMapper,
	 const mappers::UnitTypeMapper& unitTypeMapper,
	 const std::map<std::string, Law>& lawsMap)
{
	Log(LogLevel::Info) << "-> Raising Armies and Fleets.";
	regiments.clear();
	ships.clear();

	// Where a home province is, in Vic3 terms. Many regiments share a home, so we remember.
	std::map<int, std::string> homeStates;
	const auto findHomeState = [&](const int homeID) -> std::string {
		if (const auto& itr = homeStates.find(homeID); itr != homeStates.end())
			return itr->second;
		std::string stateName;
		for (const auto& v3Province: provinceMapper.getV3Provinces(homeID))
			if (const auto& state = clayManager.getProvinceStateName(v3Province); state)
			{
				stateName = *state;
				break;
			}
		homeStates.emplace(homeID, stateName);
		return stateName;
	};

	for (const auto& [tag, country]: countries)
	{
		const auto& sourceCountry = country->getSourceCountry();
		if (!sourceCountry)
			continue;
		for (const auto& army: sourceCountry->getArmies())
			for (const auto& regiment: army.getRegiments())
			{
				const auto& category = regiment.getType(); // infantry, heavy_ship...
				if (!unitTypeMapper.getMappings().contains(category))
					continue;
				const auto stateName = findHomeState(regiment.getHome());
				if (army.getArmyFloats())
					addShips(tag, stateName, category, 1);
				else
					addRegiments(tag, stateName, category, false, 1);
			}
	}
	raiseForces(countries, clayManager, unitTypeMapper, lawsMap);
}

void V3::MilitaryManager::addRegiments(const std::string& tag, const std::string& stateName, const std::string& category, const bool levy, const int count)
{
	regiments[tag][{stateName, category, levy}] += count;
}

void V3::MilitaryManager::addShips(const std::string& tag, const std::string& stateName, const std::string& category, const int count)
{
	ships[tag][{stateName, category}] += count;
}

void V3::MilitaryManager::countForces(const std::map<std::string, std::shared_ptr<Country>>& countries)
{
	// Countries that came out of conversion without land raise nothing, so theirs don't dilute everybody else's.
	eu4Regiments = 0;
	eu4Artillery = 0;
	eu4Ships = 0;
	for (const auto& [tag, country]: countries)
	{
		if (country->getSubStates().empty())
			continue;
		if (const auto& itr = regiments.find(tag); itr != regiments.end())
			for (const auto& [key, count]: itr->second)
			{
				eu4Regiments += count;
				if (std::get<1>(key) == artilleryCategory)
					eu4Artillery += count;
			}
		if (const auto& itr = ships.find(tag); itr != ships.end())
			for (const auto count: itr->second | std::views::values)
				eu4Ships += count;
	}
}

void V3::MilitaryManager::raiseForces(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const ClayManager& clayManager,
	 const mappers::UnitTypeMapper& unitTypeMapper,
	 const std::map<std::string, Law>& lawsMap)
{
	formations.clear();
	countForces(countries);
	// Late EU4 armies are up to half artillery, vanilla's 1836 ones a fifteenth. Guns cost far more to keep than muskets, so the
	// world gets no more artillery than vanilla has, and infantry and cavalry make up the numbers.
	ForceRatios ratios;
	if (eu4Regiments > 0)
		ratios.artillery = static_cast<double>(vanillaBattalions) / eu4Regiments;
	if (eu4Artillery > 0)
		ratios.artillery = std::min(ratios.artillery, static_cast<double>(vanillaArtillery) / eu4Artillery);
	if (const auto eu4Others = eu4Regiments - eu4Artillery; eu4Others > 0)
		ratios.otherRegiments = (vanillaBattalions - eu4Artillery * ratios.artillery) / eu4Others;
	if (eu4Ships > 0)
		ratios.ships = static_cast<double>(vanillaShips) / eu4Ships;
	Log(LogLevel::Info) << "<> EU4 fields " << eu4Regiments << " regiments, " << eu4Artillery << " of them artillery, and " << eu4Ships << " ships, for "
							  << ratios.otherRegiments << " battalions per regiment, " << ratios.artillery << " per artillery regiment and " << ratios.ships
							  << " ships per ship.";

	RegionFinder regionFinder(clayManager);
	ForceCounters counters;
	for (const auto& [tag, country]: countries)
	{
		if (!regiments.contains(tag) && !ships.contains(tag))
			continue;
		const auto barrackCap = getLawCap(*country, "building_barrack", lawsMap);
		const auto conscriptCap = getLawCap(*country, "building_conscription_center", lawsMap);
		Garrison garrison(*country, regionFinder, barrackCap, conscriptCap);
		const auto& techs = country->getProcessedData().techs;

		if (regiments.contains(tag))
		{
			auto battalions = scaleRegiments(regiments.at(tag), ratios);
			counters.unaffordable += trimToMeans(battalions, *country, unitTypeMapper.getBattalionsPerMillion());
			for (const auto& unit: placeRegiments(garrison, roundOff(battalions), unitTypeMapper, techs))
				counters.dropped += rehouse(garrison, unit, counters);
		}

		const auto armies = formArmies(garrison.getPlaced(), regionFinder, counters);
		for (const auto& army: armies | std::views::values)
			formations[tag].emplace_back(army);

		if (ships.contains(tag))
			if (const auto& fleet = formFleet(garrison, scaleShips(ships.at(tag), ratios.ships), unitTypeMapper, techs, regionFinder, counters); fleet)
				formations[tag].emplace_back(*fleet);
	}
	Log(LogLevel::Info) << "<> Raised " << counters.battalions << " battalions and " << counters.ships << " ships for " << formations.size() << " countries.";
	Log(LogLevel::Info) << "<> Barracks were full for " << counters.moved + counters.conscripted + counters.dropped << " battalions: " << counters.moved
							  << " moved to other states, " << counters.conscripted << " made conscripts, " << counters.dropped << " fit nowhere.";
	Log(LogLevel::Info) << "<> " << std::lround(counters.unaffordable) << " battalions were more than their countries could pay for.";
	if (counters.landlocked > 0)
		Log(LogLevel::Info) << "<> " << counters.landlocked << " ships were disbanded, their countries hold no coast.";
}
