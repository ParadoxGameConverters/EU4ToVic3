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
bool isIdentifierChar(const char c)
{
	return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == ':';
}

// Sums "key = { ... count = N ... }" blocks in script text, a block without a count being one. History files are full of ?= and
// scopes our parser has no business with, so we read them as text.
int sumBlocks(const std::string& text, const std::string& key)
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
		auto count = 1;
		if (const auto countPos = block.find("count"); countPos != std::string::npos)
			if (const auto valuePos = block.find_first_not_of(" \t\r\n=", countPos + 5); valuePos != std::string::npos)
			{
				std::stringstream countStream(block.substr(valuePos));
				countStream >> count;
			}
		total += count;
		position = end;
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

// Scales counts by ratio and rounds them so they still add up to the rounded scaled total. Largest remainders get the leftovers.
// What the army law allows of a building in every state. Nothing if no law of ours says, and then there's nothing to hold us back.
std::optional<int> getLawCap(const V3::Country& country, const std::string& building, const std::map<std::string, V3::Law>& lawsMap)
{
	std::optional<int> cap;
	for (const auto& law: country.getProcessedData().laws)
		if (const auto& itr = lawsMap.find(law); itr != lawsMap.end() && itr->second.maxBuildingLevels.contains(building))
			cap = cap.value_or(0) + itr->second.maxBuildingLevels.at(building);
	return cap;
}

template <typename Key> std::map<Key, int> scale(const std::map<Key, int>& counts, const double ratio)
{
	auto total = 0;
	for (const auto count: counts | std::views::values)
		total += count;
	auto target = static_cast<int>(std::lround(total * ratio));

	std::map<Key, int> scaled;
	std::vector<std::pair<double, Key>> remainders;
	for (const auto& [key, count]: counts)
	{
		const auto exact = count * ratio;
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
	Log(LogLevel::Info) << "<> Vanilla fields " << vanillaBattalions << " battalions and " << vanillaShips << " ships.";
}

void V3::MilitaryManager::countVanillaForces(std::istream& theStream)
{
	std::stringstream buffer;
	buffer << theStream.rdbuf();
	const auto text = stripComments(buffer.str());
	vanillaBattalions += sumBlocks(text, "combat_unit");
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

std::optional<std::string> V3::MilitaryManager::getStrategicRegionName(const ClayManager& clayManager, const std::string& stateName)
{
	if (const auto& itr = strategicRegions.find(stateName); itr != strategicRegions.end())
		return itr->second;
	const auto& region = clayManager.getParentRegionName(stateName); // Our regions are Vic3's strategic regions.
	strategicRegions.emplace(stateName, region);
	return region;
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
	eu4Ships = 0;
	for (const auto& [tag, country]: countries)
	{
		if (country->getSubStates().empty())
			continue;
		if (const auto& itr = regiments.find(tag); itr != regiments.end())
			for (const auto count: itr->second | std::views::values)
				eu4Regiments += count;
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
	const auto armyRatio = eu4Regiments > 0 ? static_cast<double>(vanillaBattalions) / eu4Regiments : 0.0;
	const auto navyRatio = eu4Ships > 0 ? static_cast<double>(vanillaShips) / eu4Ships : 0.0;
	Log(LogLevel::Info) << "<> EU4 fields " << eu4Regiments << " regiments and " << eu4Ships << " ships, for " << armyRatio << " battalions per regiment and "
							  << navyRatio << " ships per ship.";

	auto battalionCounter = 0;
	auto shipCounter = 0;
	auto movedCounter = 0;
	auto conscriptedCounter = 0;
	auto droppedCounter = 0;
	auto landlockedCounter = 0;
	for (const auto& [tag, country]: countries)
	{
		if (!regiments.contains(tag) && !ships.contains(tag))
			continue;
		std::set<std::string> ownedStates;
		std::set<std::string> coastalStates; // Vic3 only bases a fleet in a region where we hold a coastal state.
		// Vic3 adds a level of barracks (or conscription center) for every battalion, on top of what our economy already built there,
		// so those levels count against the law cap too.
		std::map<std::pair<std::string, bool>, int> used; // (state, conscript) -> levels taken
		for (const auto& subState: country->getSubStates())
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
		const auto& capital = country->getProcessedData().capitalStateName;
		const auto& techs = country->getProcessedData().techs;
		// Troops from land we no longer hold muster at the capital.
		const auto stationedIn = [&](const std::string& stateName) -> std::string {
			if (ownedStates.contains(stateName))
				return stateName;
			if (ownedStates.contains(capital))
				return capital;
			return {};
		};

		// A battalion needs a level of barracks (conscripts one of a conscription center) in its state, and the army law caps those levels
		// in every state. Vic3 disbands whatever doesn't fit, so we fit it ourselves: first into our other states, nearest first, then
		// into the conscript pool.
		const auto barrackCap = getLawCap(*country, "building_barrack", lawsMap);
		const auto conscriptCap = getLawCap(*country, "building_conscription_center", lawsMap);
		std::vector<CombatUnit> placed;
		const auto place = [&](const CombatUnit& unit) -> int {
			const auto& cap = unit.conscript ? conscriptCap : barrackCap;
			auto& taken = used[{unit.stateName, unit.conscript}];
			const auto fits = cap ? std::min(unit.count, std::max(0, *cap - taken)) : unit.count;
			if (fits > 0)
			{
				placed.emplace_back(CombatUnit{unit.type, unit.stateName, unit.conscript, fits});
				taken += fits;
			}
			return unit.count - fits; // what's left over
		};
		const auto nearestStates = [&](const std::string& origin) {
			std::vector<std::string> nearest{origin};
			const auto& originRegion = getStrategicRegionName(clayManager, origin);
			for (const auto sameRegion: {true, false})
				for (const auto& stateName: ownedStates)
					if (stateName != origin && (getStrategicRegionName(clayManager, stateName) == originRegion) == sameRegion)
						nearest.emplace_back(stateName);
			return nearest;
		};

		std::vector<CombatUnit> overflow;
		if (regiments.contains(tag))
			for (const auto& [key, count]: scale(regiments.at(tag), armyRatio))
			{
				const auto& [homeState, category, levy] = key;
				const auto stateName = stationedIn(homeState);
				const auto& type = unitTypeMapper.matchUnitType(category, techs);
				if (stateName.empty() || !type)
					continue;
				const CombatUnit unit{*type, stateName, levy, count};
				if (const auto leftover = place(unit); leftover > 0)
					overflow.emplace_back(CombatUnit{*type, stateName, levy, leftover});
			}
		for (auto unit: overflow)
		{
			const auto origin = unit.stateName;
			const auto regular = !unit.conscript;
			for (const auto conscripted: {false, true})
			{
				if (conscripted && !regular)
					break; // A levy has nowhere else to go.
				const auto asConscript = !regular || conscripted;
				unit.conscript = asConscript;
				for (const auto& stateName: nearestStates(origin))
				{
					if (unit.count == 0)
						break;
					unit.stateName = stateName;
					const auto before = unit.count;
					unit.count = place(unit);
					if (conscripted)
						conscriptedCounter += before - unit.count;
					else if (stateName != origin)
						movedCounter += before - unit.count;
				}
				if (unit.count == 0)
					break;
			}
			droppedCounter += unit.count;
		}

		std::map<std::string, MilitaryFormation> armies; // by hq region
		for (const auto& unit: placed)
		{
			const auto& region = getStrategicRegionName(clayManager, unit.stateName);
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
			battalionCounter += unit.count;
		}
		for (const auto& army: armies | std::views::values)
			formations[tag].emplace_back(army);

		// Ships berth at the nearest coast we hold, same region first. A fleet from an inland state (or an inland capital, for
		// ships of lost ports) would have no HQ and Vic3 would drop it.
		const auto berthedIn = [&](const std::string& stateName) -> std::string {
			if (stateName.empty())
				return {};
			for (const auto& candidate: nearestStates(stateName))
				if (coastalStates.contains(candidate))
					return candidate;
			return {};
		};

		if (ships.contains(tag))
		{
			MilitaryFormation fleet;
			fleet.fleet = true;
			std::map<std::string, int> shipsByState;
			for (const auto& [key, count]: scale(ships.at(tag), navyRatio))
			{
				const auto& [homeState, category] = key;
				const auto& type = unitTypeMapper.matchUnitType(category, techs);
				const auto stateName = berthedIn(stationedIn(homeState));
				if (!type)
					continue;
				if (stateName.empty())
				{
					landlockedCounter += count;
					continue;
				}
				fleet.ships[*type] += count;
				shipsByState[stateName] += count;
				shipCounter += count;
			}
			// The fleet sits where most of its ships came from.
			if (const auto& home = std::ranges::max_element(shipsByState,
					  {},
					  [](const auto& entry) {
						  return entry.second;
					  });
				 home != shipsByState.end())
				if (const auto& region = getStrategicRegionName(clayManager, home->first); region)
					fleet.hqRegion = *region;
			if (!fleet.ships.empty() && !fleet.hqRegion.empty())
				formations[tag].emplace_back(fleet);
		}
	}
	Log(LogLevel::Info) << "<> Raised " << battalionCounter << " battalions and " << shipCounter << " ships for " << formations.size() << " countries.";
	Log(LogLevel::Info) << "<> Barracks were full for " << movedCounter + conscriptedCounter + droppedCounter << " battalions: " << movedCounter
							  << " moved to other states, " << conscriptedCounter << " made conscripts, " << droppedCounter << " fit nowhere.";
	if (landlockedCounter > 0)
		Log(LogLevel::Info) << "<> " << landlockedCounter << " ships were disbanded, their countries hold no coast.";
}
