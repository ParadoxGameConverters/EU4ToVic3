#include "PoliticalManager.h"

#include "ClayManager/ClayManager.h"
#include "ClayManager/State/Province.h"
#include "ClayManager/State/State.h"
#include "ClayManager/State/SubState.h"
#include "ColonialRegionMapper/ColonialRegionMapper.h"
#include "Configuration.h"
#include "Country/Country.h"
#include "CountryManager/EU4Country.h"
#include "CultureMapper/CultureMapper.h"
#include "DiplomacyParser/EU4Agreement.h"
#include "Loaders/CountryDefinitionLoader/CountryDefinitionLoader.h"
#include "Loaders/LawLoader/LawLoader.h"
#include "Loaders/LocLoader/LocalizationLoader.h"
#include "Log.h"
#include "Mappers/CountryMapper/CountryMapper.h"
#include "PopManager/PopManager.h"
#include "PopManager/Pops/Pop.h"
#include "TechValues/TechValues.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <ranges>

namespace
{
// Vic3 common/geographic_regions: geographic_region_new_world. Homesteading is only visible there (and to colonies);
// the old world gets the same law as Peasant Proprietorship.
const std::set<std::string> newWorldRegions = {"region_oceania",
	 "region_canada",
	 "region_atlantic_coast",
	 "region_pacific_coast",
	 "region_great_plains",
	 "region_central_america",
	 "region_brazil",
	 "region_la_plata",
	 "region_andes",
	 "region_gran_colombia",
	 "region_southern_africa"};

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

// The homeland state with most of the culture's people; on a tie the first by name, so every run founds the same.
std::string pickSecessionCapital(const std::vector<std::string>& homelandStates, const std::map<std::string, long long>& statePeople)
{
	auto capital = homelandStates.front();
	long long capitalPeople = -1;
	for (const auto& state: homelandStates)
	{
		const auto& peopleItr = statePeople.find(state);
		if (const auto people = peopleItr != statePeople.end() ? peopleItr->second : 0; people > capitalPeople)
		{
			capital = state;
			capitalPeople = people;
		}
	}
	return capital;
}

// All land provinces of the homeland states, also the parts nobody owns.
std::set<std::string> getHomelandProvinceIDs(const std::vector<std::string>& homelandStates, const V3::ClayManager& clayManager)
{
	std::set<std::string> provinceIDs;
	for (const auto& state: homelandStates)
		for (const auto& [provinceID, province]: clayManager.getStates().at(state)->getProvinces())
			if (province && !province->isSea() && !province->isLake())
				provinceIDs.emplace(provinceID);
	return provinceIDs;
}
} // namespace


void V3::PoliticalManager::initializeVanillaCountries(const commonItems::ModFilesystem& modFS, const commonItems::ModFilesystem& vanillaFS)
{
	Log(LogLevel::Info) << "-> Loading Vanilla Countries.";
	CountryDefinitionLoader definitionLoader;
	definitionLoader.loadCommonCountries(modFS);
	definitionLoader.reloadCommonCountries(vanillaFS);
	countries = definitionLoader.getCountries();
	Log(LogLevel::Info) << "<> " << countries.size() << " vanilla countries loaded.";

	Log(LogLevel::Info) << "-> Loading Vanilla Country Histories.";
	vanillaCountryHistoryLoader.loadVanillaCountryHistories(modFS);
	for (const auto& [tag, historyElements]: vanillaCountryHistoryLoader.getCountryHistoryElements())
		if (countries.contains(tag))
			countries.at(tag)->setVanillaHistoryElements(historyElements);
	Log(LogLevel::Info) << "<> " << vanillaCountryHistoryLoader.getCountryHistoryElements().size() << " vanilla country histories loaded.";

	Log(LogLevel::Info) << "-> Loading Vanilla Population Histories.";
	vanillaPopulationHistoryLoader.loadVanillaPopulationHistories(modFS);
	for (const auto& [tag, historyElements]: vanillaPopulationHistoryLoader.getPopulationHistoryElements())
		if (countries.contains(tag))
			countries.at(tag)->setVanillaPopulationElements(historyElements);
	Log(LogLevel::Info) << "<> " << vanillaCountryHistoryLoader.getCountryHistoryElements().size() << " vanilla country histories loaded.";

	Log(LogLevel::Info) << "-> Loading Vanilla Characters.";
	vanillaCharacterLoader.loadVanillaCharacters(modFS);
	for (const auto& [tag, historyElements]: vanillaCharacterLoader.getCharacterElements())
		if (countries.contains(tag))
			countries.at(tag)->setVanillaCharacterElements(historyElements);
	Log(LogLevel::Info) << "<> " << vanillaCharacterLoader.getCharacterElements().size() << " vanilla characters loaded.";

	Log(LogLevel::Info) << "-> Loading Vanilla Diplomacy.";
	vanillaDiplomacyLoader.loadVanillaDiplomacy(modFS);
	Log(LogLevel::Info) << "<> Loaded " << vanillaDiplomacyLoader.getAgreementEntries().size() << " vanilla agreements, "
							  << vanillaDiplomacyLoader.getRelationEntries().size() << " vanilla relations and " << vanillaDiplomacyLoader.getTruceEntries().size()
							  << " vanilla truces.";

	Log(LogLevel::Info) << "-> Loading Vanilla Diplomatic Plays.";
	vanillaDiplomaticPlayLoader.loadVanillaDiplomaticPlays(modFS);
	for (const auto& [tag, historyElements]: vanillaDiplomaticPlayLoader.getDiploPlayElements())
		if (countries.contains(tag))
			countries.at(tag)->setVanillaDiplomaticPlayElements(historyElements);
	Log(LogLevel::Info) << "<> " << vanillaDiplomaticPlayLoader.getDiploPlayElements().size() << " vanilla characters loaded.";
}

void V3::PoliticalManager::loadCountryMapper(const std::shared_ptr<mappers::CountryMapper>& theCountryMapper)
{
	countryMapper = theCountryMapper;
	for (const auto& countryTag: countries | std::views::keys)
		countryMapper->registerKnownVanillaV3Tag(countryTag);
}

void V3::PoliticalManager::loadPopulationSetupMapperRules(const std::filesystem::path& filePath)
{
	populationSetupMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadIdeaEffectMapperRules(const std::filesystem::path& filePath)
{
	ideaEffectMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadTechSetupMapperRules(const std::filesystem::path& filePath)
{
	techSetupMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadCountryTierMapperRules(const std::filesystem::path& filePath)
{
	countryTierMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadLawMapperRules(const std::filesystem::path& filePath)
{
	lawMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadLawDefinitions(const commonItems::ModFilesystem& modFS)
{
	LawLoader loader;
	loader.loadLaws(modFS);
	lawMapper.loadLawDefinitions(loader.getLaws());
}

void V3::PoliticalManager::loadDiplomaticMapperRules(const std::filesystem::path& filePath)
{
	diplomaticMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadSubjectTypes(const commonItems::ModFilesystem& modFS)
{
	subjectTypeLoader.loadSubjectTypes(modFS);
}

void V3::PoliticalManager::loadSubjectTypes(std::istream& theStream)
{
	subjectTypeLoader.loadSubjectTypes(theStream);
}

void V3::PoliticalManager::loadTreatyArticles(const commonItems::ModFilesystem& modFS)
{
	treatyArticleLoader.loadTreatyArticles(modFS);
}

void V3::PoliticalManager::loadTreatyArticles(std::istream& theStream)
{
	treatyArticleLoader.loadTreatyArticles(theStream);
}

void V3::PoliticalManager::loadCharacterTraitMapperRules(const std::filesystem::path& filePath)
{
	characterTraitMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadPoliticalDefines(const std::filesystem::path& filePath)
{
	politicalDefines.loadPoliticalDefines(filePath);
}

void V3::PoliticalManager::loadPoliticalDefines(std::istream& theStream)
{
	politicalDefines.loadPoliticalDefines(theStream);
}

void V3::PoliticalManager::loadColonialTagMapperRules(const std::filesystem::path& filePath)
{
	colonialTagMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadSecessionNationMapperRules(const std::filesystem::path& filePath)
{
	secessionNationMapper.loadSecessionNations(filePath);
}

void V3::PoliticalManager::loadSecessionNationMapperRules(std::istream& theStream)
{
	secessionNationMapper.loadSecessionNations(theStream);
}

void V3::PoliticalManager::loadAIStrategies(const std::filesystem::path& filePath)
{
	aiStrategyMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::loadAISecretGoals(const std::filesystem::path& filePath)
{
	aiSecretGoalMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::importEU4Countries(const std::map<std::string, std::shared_ptr<EU4::Country>>& eu4Countries)
{
	Log(LogLevel::Info) << "-> Moving over EU4 Countries.";

	for (const auto& eu4country: eu4Countries | std::views::values)
	{
		auto v3Tag = countryMapper->assignV3TagToEU4Country(eu4country);

		std::shared_ptr<Country> country;
		if (countries.contains(v3Tag))
		{
			country = countries.at(v3Tag);
		}
		else
		{
			country = std::make_shared<Country>();
			country->setTag(v3Tag);
			countries.emplace(v3Tag, country);
		}

		country->setSourceCountry(eu4country);
	}

	Log(LogLevel::Info) << "<> Vic3 now has " << countries.size() << " known countries.";
}

void V3::PoliticalManager::generateDecentralizedCountries(const ClayManager& clayManager, const PopManager& popManager)
{
	Log(LogLevel::Info) << "-> Generating decentralized countries.";

	// How do we generate decentralized states? We look at states and their unowned substates.
	// Those substates with a particular culture are banded together and shoved into a new country.
	// If there's no demographic available (mapping from a wasteland or out of scope), we load
	// cultural information (not demographics!) from vanilla sources.

	auto sortedSubstates = sortSubStatesByCultures(clayManager, popManager);

	for (const auto& [culture, subStates]: sortedSubstates)
	{
		generateDecentralizedCountry(culture, subStates);
	}

	Log(LogLevel::Info) << "<> Generated " << sortedSubstates.size() << " decentralized countries.";
}

void V3::PoliticalManager::generateDecentralizedCountry(const std::string& culture, const std::vector<std::shared_ptr<SubState>>& subStates)
{
	auto v3tag = countryMapper->requestNewV3Tag();
	auto newCountry = std::make_shared<Country>();
	newCountry->setTag(v3tag);
	newCountry->setSubStates(subStates);
	ProcessedData data;
	data.cultures.emplace(culture);
	data.type = "decentralized";
	newCountry->setProcessedData(data);
	for (const auto& subState: newCountry->getSubStates())
		subState->setOwner(newCountry);

	countries.emplace(v3tag, newCountry);
	// ... fingers crossed?
}

V3::PoliticalManager::CulturalSubStates V3::PoliticalManager::sortSubStatesByCultures(const ClayManager& clayManager, const PopManager& popManager)
{
	CulturalSubStates culturalSubStates;

	for (const auto& [stateName, state]: clayManager.getStates())
	{
		for (const auto& subState: state->getSubStates())
		{
			if (subState->getOwner()) // don't need owned substates.
				continue;

			// Does this substate have a leading demographic? Or any demographic?
			std::string leadCulture;
			if (!subState->getDemographics().empty())
			{
				leadCulture = getDominantDemographic(subState->getDemographics());
			}
			else
			{
				// Ask popmanager for something vanillaish for the entire state (can't use our substates for this).
				leadCulture = popManager.getDominantDWCulture(stateName);
			}
			if (!culturalSubStates.contains(leadCulture))
				culturalSubStates.emplace(leadCulture, std::vector<std::shared_ptr<SubState>>{});
			culturalSubStates.at(leadCulture).push_back(subState);
		}
	}

	return culturalSubStates;
}

std::string V3::PoliticalManager::getDominantDemographic(const std::vector<Demographic>& demographics)
{
	std::map<std::string, double> cultureScores;

	for (const auto& demo: demographics)
	{
		if (cultureScores.contains(demo.culture))
			cultureScores.at(demo.culture) += demo.lowerRatio; // using lower ratio to represent farmers - the majority.
		else
			cultureScores.emplace(demo.culture, demo.lowerRatio);
	}

	const auto highest = std::max_element(std::begin(cultureScores), std::end(cultureScores), [](const auto& p1, const auto& p2) {
		return p1.second < p2.second;
	});

	return highest->first;
}

void V3::PoliticalManager::convertAllCountries(const ClayManager& clayManager,
	 mappers::CultureMapper& cultureMapper,
	 const mappers::ReligionMapper& religionMapper,
	 const EU4::CultureLoader& cultureLoader,
	 const EU4::ReligionLoader& religionLoader,
	 const LocalizationLoader& v3LocLoader,
	 const EU4::EU4LocalizationLoader& eu4LocLoader,
	 const bool downTiers,
	 const bool vn) const
{
	Log(LogLevel::Info) << "-> Converting countries.";

	for (const auto& [tag, country]: countries)
	{
		// this is a freshly-generated decentralized country with no source data whatsoever.
		if (!country->getVanillaData() && country->getProcessedData().type == "decentralized")
			country->generateDecentralizedData(v3LocLoader, eu4LocLoader);

		// this is a vic3-only (vanilla) country with no EU4 match. It's likely extinct.
		else if (country->getVanillaData() && !country->getSourceCountry())
			country->copyVanillaData(v3LocLoader, eu4LocLoader, vn);

		// otherwise, this is a regular imported EU4 country
		else if (country->getSourceCountry())
			country->convertFromEU4Country(clayManager,
				 cultureMapper,
				 religionMapper,
				 cultureLoader,
				 religionLoader,
				 ideaEffectMapper,
				 countryTierMapper,
				 downTiers,
				 vn);

		else
			Log(LogLevel::Warning) << "Country " << tag << " has no known sources! Not importing!";
	}
}

bool V3::PoliticalManager::isTagDecentralized(const std::string& v3Tag) const
{
	if (!countries.contains(v3Tag))
		return false;
	const auto& country = countries.at(v3Tag);

	// this means it's loaded from disk, and it's decentralized.
	if (country->getVanillaData() && (*country->getVanillaData()).type == "decentralized")
		return true;
	return false;
}

std::shared_ptr<V3::Country> V3::PoliticalManager::getCountry(const std::string& v3Tag) const
{
	if (countries.contains(v3Tag))
		return countries.at(v3Tag);
	return nullptr;
}

void V3::PoliticalManager::determineAndApplyWesternization(const mappers::CultureMapper& cultureMapper,
	 const mappers::ReligionMapper& religionMapper,
	 const Configuration::EUROCENTRISM eurocentrism,
	 const Configuration::STARTDATE startDate,
	 const DatingData& datingData)
{
	Log(LogLevel::Info) << "-> Determining Westernization.";
	double topTech = 0;
	double topInstitutions = 0;

	// Determine top tech/institutions.
	for (const auto& country: countries | std::views::values)
	{
		if (!country->getSourceCountry())
			continue; // we need only eu4 imports
		const auto& sourceCountry = country->getSourceCountry();
		if (sourceCountry->getProvinces().empty())
			continue; // dead nations are stuck.
		const auto totalTechs =
			 sourceCountry->getMilTech() + sourceCountry->getAdmTech() + sourceCountry->getDipTech() + country->getProcessedData().ideaEffect.getTechMod();
		if (totalTechs > topTech)
			topTech = totalTechs;
		const auto currInstitutions = sourceCountry->getNumEmbracedInstitutions();
		if (currInstitutions > topInstitutions)
			topInstitutions = currInstitutions;
	}

	// and distribute tech level.
	int civs = 0;
	int uncivs = 0;
	for (const auto& country: countries | std::views::values)
	{
		country->determineWesternizationWealthAndLiteracy(topTech,
			 topInstitutions,
			 cultureMapper,
			 religionMapper,
			 eurocentrism,
			 startDate,
			 datingData,
			 populationSetupMapper,
			 politicalDefines);

		// Bookkeeping.
		if (!country->getSubStates().empty())
		{
			if (country->getProcessedData().westernized)
				++civs;
			else
				++uncivs;
		}
	}
	Log(LogLevel::Info) << "<> There are " << civs << " westernized and " << uncivs << " unwesternized landed nations.";
}

void V3::PoliticalManager::limitCountries(const ClayManager& clayManager)
{
	const auto landed = std::ranges::count_if(countries | std::views::values, [](const auto& country) {
		return !country->getSubStates().empty();
	});
	const auto surplus = static_cast<int>(landed) - politicalDefines.getMostCountries();
	if (surplus <= 0)
		return;

	Log(LogLevel::Info) << "-> Merging decentralized countries, as Vic3 slows down with " << landed << " countries.";
	const auto merged = mergeNeighboringTribes(surplus, clayManager);
	Log(LogLevel::Info) << "<> Merged " << merged << " countries with their neighbors, " << landed - merged << " remain.";
}
std::map<std::string, std::string> V3::PoliticalManager::getTribalProvinces() const
{
	std::map<std::string, std::string> tribalProvinces;
	for (const auto& [tag, country]: countries)
	{
		if (country->getProcessedData().type != "decentralized")
			continue;
		for (const auto& subState: country->getSubStates())
			for (const auto& provinceID: subState->getProvinces() | std::views::keys)
				tribalProvinces.emplace(provinceID, tag);
	}
	return tribalProvinces;
}
std::vector<std::vector<std::shared_ptr<V3::SubState>>> V3::PoliticalManager::getSeparateLands(const Country& country, const ClayManager& clayManager)
{
	std::map<std::string, std::shared_ptr<SubState>> unvisited; // province, its substate
	for (const auto& subState: country.getSubStates())
		for (const auto& provinceID: subState->getProvinces() | std::views::keys)
			unvisited.emplace(provinceID, subState);

	std::vector<std::vector<std::shared_ptr<SubState>>> lands;
	for (const auto& firstSubState: country.getSubStates())
	{
		std::vector<std::shared_ptr<SubState>> land;
		std::vector queue = {firstSubState};
		while (!queue.empty())
		{
			const auto subState = queue.back();
			queue.pop_back();
			if (std::ranges::find(land, subState) != land.end())
				continue;
			// Provinces only leave the unvisited together with their entire substate, so this one is either all there or already in another land.
			const auto& provinces = subState->getProvinces();
			if (provinces.empty() || !unvisited.contains(provinces.begin()->first))
				continue;
			land.push_back(subState);
			for (const auto& provinceID: provinces | std::views::keys)
			{
				unvisited.erase(provinceID);
				for (const auto& neighborID: clayManager.getProvinceNeighbors(provinceID))
					if (const auto& neighbor = unvisited.find(neighborID); neighbor != unvisited.end() && neighbor->second != subState)
						queue.push_back(neighbor->second);
			}
		}
		if (!land.empty())
			lands.push_back(land);
	}
	return lands;
}
void V3::PoliticalManager::gatherScatteredTribes(const ClayManager& clayManager) const
{
	Log(LogLevel::Info) << "-> Gathering scattered decentralized countries.";
	auto counter = 0;
	auto tribalProvinces = getTribalProvinces();
	for (const auto& [tag, country]: countries)
	{
		if (country->getProcessedData().type != "decentralized" || country->humanPlayed())
			continue;
		const auto lands = getSeparateLands(*country, clayManager);
		if (lands.size() < 2)
			continue;

		// They stay where their capital is, or if they lost it, where most of them live.
		const auto home = std::ranges::max_element(lands, {}, [&country](const auto& land) {
			size_t provinces = 0;
			for (const auto& subState: land)
				provinces += subState->getProvinces().size();
			return std::pair(std::ranges::any_of(land,
										[&country](const auto& subState) {
											return subState->getHomeState() && subState->getHomeState()->getName() == country->getProcessedData().capitalStateName;
										}),
				 provinces);
		});

		auto keptSubStates = *home;
		for (auto land = lands.begin(); land != lands.end(); ++land)
		{
			if (land == home)
				continue;
			std::map<std::string, int> borders;
			for (const auto& subState: *land)
				for (const auto& provinceID: subState->getProvinces() | std::views::keys)
					for (const auto& neighborID: clayManager.getProvinceNeighbors(provinceID))
						if (const auto& neighbor = tribalProvinces.find(neighborID); neighbor != tribalProvinces.end() && neighbor->second != tag)
							++borders[neighbor->second];
			// Nobody can cut off an island, and colonized neighbors don't get anything for free.
			if (borders.empty())
			{
				keptSubStates.insert(keptSubStates.end(), land->begin(), land->end());
				continue;
			}

			const auto& [newOwnerTag, length] = *std::ranges::max_element(borders, {}, [](const auto& border) {
				return border.second;
			});
			const auto& newOwner = countries.at(newOwnerTag);
			for (const auto& subState: *land)
			{
				subState->setOwner(newOwner);
				newOwner->addSubState(subState);
				for (const auto& provinceID: subState->getProvinces() | std::views::keys)
					tribalProvinces.at(provinceID) = newOwnerTag;
			}
			++counter;
		}
		country->setSubStates(keptSubStates);
	}
	Log(LogLevel::Info) << "<> Left " << counter << " lands far from home to neighbors.";
}
int V3::PoliticalManager::mergeNeighboringTribes(const int surplus, const ClayManager& clayManager) const
{
	const auto tribalProvinces = getTribalProvinces();
	std::map<std::string, int> sizes;								  // tribe, provinces
	std::map<std::string, std::map<std::string, int>> borders; // tribe, its neighbors and how many provinces they touch with
	for (const auto& [provinceID, tag]: tribalProvinces)
	{
		++sizes[tag];
		borders.try_emplace(tag);
		for (const auto& neighborID: clayManager.getProvinceNeighbors(provinceID))
			if (const auto& neighbor = tribalProvinces.find(neighborID); neighbor != tribalProvinces.end() && neighbor->second != tag)
				++borders[tag][neighbor->second];
	}
	std::map<std::string, std::optional<std::string>> regions; // tribe, strategic region
	for (const auto& tag: sizes | std::views::keys)
		regions.emplace(tag, clayManager.getParentRegionName(countries.at(tag)->getProcessedData().capitalStateName));

	const auto getStanding = [this, &sizes](const std::string& tag) {
		return std::pair(countries.at(tag)->humanPlayed(), sizes.at(tag));
	};
	const auto areKin = [this](const std::string& tag, const std::string& otherTag) {
		const auto& cultures = countries.at(tag)->getProcessedData().cultures;
		const auto& otherCultures = countries.at(otherTag)->getProcessedData().cultures;
		return !cultures.empty() && !otherCultures.empty() && *cultures.begin() == *otherCultures.begin();
	};
	const auto shareRegion = [&regions](const std::string& tag, const std::string& otherTag) {
		return regions.at(tag) && regions.at(tag) == regions.at(otherTag);
	};
	const auto findPartner = [&](const std::string& tag) -> std::optional<std::string> {
		// Kin first, then others from the same region, then whoever shares the longest border.
		if (const auto& neighbors = borders.at(tag); !neighbors.empty())
			return std::ranges::max_element(neighbors, {}, [&](const auto& neighbor) {
				return std::tuple(areKin(tag, neighbor.first), shareRegion(tag, neighbor.first), neighbor.second);
			})->first;

		// Islanders only have other islanders nearby.
		std::vector<std::string> islanders;
		for (const auto& [otherTag, neighbors]: borders)
			if (otherTag != tag && neighbors.empty() && shareRegion(tag, otherTag))
				islanders.push_back(otherTag);
		if (islanders.empty())
			return std::nullopt;
		return *std::ranges::max_element(islanders, {}, [&](const auto& otherTag) {
			return std::pair(areKin(tag, otherTag), sizes.at(otherTag));
		});
	};

	auto merged = 0;
	while (merged < surplus)
	{
		// The smallest tribe goes first, so that no tribe outgrows the others. Players stay who they are.
		std::vector<std::string> tribes;
		for (const auto& tag: sizes | std::views::keys)
			if (!countries.at(tag)->humanPlayed())
				tribes.push_back(tag);
		std::ranges::stable_sort(tribes, {}, getStanding);
		std::optional<std::string> partner;
		const auto smallest = std::ranges::find_if(tribes, [&](const auto& tag) {
			partner = findPartner(tag);
			return partner.has_value();
		});
		if (smallest == tribes.end())
			break;

		const auto smallestLeads = getStanding(*smallest) > getStanding(*partner);
		const auto& leader = smallestLeads ? *smallest : *partner;
		const auto& follower = smallestLeads ? *partner : *smallest;

		mergeCountry(*countries.at(follower), countries.at(leader));
		sizes.at(leader) += sizes.at(follower);
		sizes.erase(follower);
		for (const auto& [neighbor, length]: borders.at(follower))
		{
			borders.at(neighbor).erase(follower);
			if (neighbor == leader)
				continue;
			borders.at(neighbor)[leader] += length;
			borders.at(leader)[neighbor] += length;
		}
		borders.erase(follower);
		++merged;
	}
	return merged;
}
void V3::PoliticalManager::mergeCountry(Country& follower, const std::shared_ptr<Country>& leader)
{
	for (const auto& subState: follower.getSubStates())
	{
		subState->setOwner(leader);
		leader->addSubState(subState);
	}
	follower.setSubStates({});
}

void V3::PoliticalManager::setupTech()
{
	Log(LogLevel::Info) << "-> Setting up tech for landed EU4 countries.";

	const TechValues techValues(countries);
	auto counter = 0;
	for (const auto& [tag, country]: countries)
	{
		if (!TechValues::isValidCountryForTechConversion(*country))
			continue;

		const auto productionScore = techValues.getProductionTechPercentile(tag);
		const auto militaryScore = techValues.getMilitaryTechPercentile(tag);
		const auto societyScore = techValues.getSocietyTechPercentile(tag);
		country->setTechs(techSetupMapper, productionScore, militaryScore, societyScore);
		country->setProductionTechPercentile(productionScore);
		++counter;
	}

	Log(LogLevel::Info) << "<> " << counter << " countries initialized.";
}

void V3::PoliticalManager::fitLawsToVic3Variants(Country& country, const ClayManager& clayManager)
{
	// Some Vic3 laws have a variant (a law with parent = ...) or a twin that replaces them for certain countries or parts of
	// the world. A law the country isn't permitted to hold is swapped by the game at start, with an error. We swap it here.
	const auto& data = country.getProcessedData();
	auto swap = [&country, &data](const std::string& from, const std::string& to) {
		if (!data.laws.contains(from))
			return;
		country.removeLaw(from);
		country.addLaw(to);
	};

	// Homesteading is for the new world and colonies, Peasant Proprietorship for the old world.
	if (data.laws.contains("law_homesteading") || data.laws.contains("law_peasant_proprietorship"))
	{
		const auto region = clayManager.getParentRegionName(data.capitalStateName);
		if (data.type == "colonial" || (region && newWorldRegions.contains(*region)))
			swap("law_peasant_proprietorship", "law_homesteading");
		else
			swap("law_homesteading", "law_peasant_proprietorship");
	}

	// Austria and the Danubian principalities have Manorialism instead of Serfdom, and Austria Crownland Diets instead of
	// Hereditary Bureaucrats.
	if (country.getTag() == "AUS" || data.cultures.contains("romanian"))
		swap("law_serfdom", "law_manorialism");
	if (country.getTag() == "AUS")
		swap("law_hereditary_bureaucrats", "law_crownland_diets");

	// Japanese countries have the Warrior Caste instead of Peasant Levies.
	if (data.cultures.contains("japanese"))
		swap("law_peasant_levies", "law_warrior_caste");

	// Chiefdom is for decentralized countries only.
	if (data.type != "decentralized")
		swap("law_chiefdom", "law_monarchy");
}

void V3::PoliticalManager::fitLawsToSubjects(Country& country)
{
	// The Danubian principalities under an overlord have the Organic Regulation instead of Oligarchy.
	if (country.getOverlord().empty() || !country.getProcessedData().cultures.contains("romanian") || !country.getProcessedData().laws.contains("law_oligarchy"))
		return;
	country.removeLaw("law_oligarchy");
	country.addLaw("law_organic_regulation");
}

void V3::PoliticalManager::fitLawsToFrontier(Country& country, const ClayManager& clayManager) const
{
	// Frontier Colonization takes a frontier: decentralized neighbors, and for anyone but colonial countries, next to a homeland of ours.
	// Without one the game wants No Colonial Affairs instead.
	const auto& data = country.getProcessedData();
	if (!data.laws.contains("law_frontier_colonization"))
		return;

	const auto isHomeland = [&data](const SubState& subState) {
		return subState.getHomeState() && std::ranges::any_of(data.cultures, [&subState](const auto& culture) {
			return subState.getHomeState()->getHomelands().contains(culture);
		});
	};

	const auto tribalProvinces = getTribalProvinces();
	for (const auto& subState: country.getSubStates())
	{
		if (data.type != "colonial" && !isHomeland(*subState))
			continue;
		for (const auto& provinceID: subState->getProvinces() | std::views::keys)
			for (const auto& neighborID: clayManager.getProvinceNeighbors(provinceID))
				if (tribalProvinces.contains(neighborID))
					return;
	}

	country.removeLaw("law_frontier_colonization");
	country.addLaw("law_no_colonial_affairs");
}

void V3::PoliticalManager::generateSecessionNations(const ClayManager& clayManager,
	 const mappers::CultureMapper& cultureMapper,
	 const LocalizationLoader& v3LocLoader,
	 const std::map<std::string, std::shared_ptr<EU4::Country>>& deadCountries)
{
	Log(LogLevel::Info) << "-> Founding nations for homelands nobody speaks for.";
	if (!countryMapper)
	{
		Log(LogLevel::Error) << "Founding secession nations without a country mapper? Can't hand out tags!";
		return;
	}

	const auto census = takeCultureCensus(clayManager);
	const auto culturesWithNations = getCulturesWithNations(cultureMapper);
	auto founded = 0;
	auto named = 0;
	for (const auto& [culture, homelandStates]: getHomelandStates(clayManager))
	{
		// A homeland nobody of that culture lives in any more has nobody to break away.
		if (culturesWithNations.contains(culture) || !census.people.contains(culture))
			continue;
		const auto& deadNation = findDeadNation(culture, cultureMapper.getCultureRecord(), deadCountries);
		foundSecessionNation(culture, homelandStates, deadNation, census, clayManager, cultureMapper, v3LocLoader);
		++founded;
		if (deadNation)
			++named;
	}

	Log(LogLevel::Info) << "<> Founded " << founded << " nations, " << named << " of them after a dead EU4 country.";
}

V3::PoliticalManager::CultureCensus V3::PoliticalManager::takeCultureCensus(const ClayManager& clayManager)
{
	CultureCensus census;
	for (const auto& [stateName, state]: clayManager.getStates())
		for (const auto& subState: state->getSubStates())
			for (const auto& pop: subState->getSubStatePops().getPops())
			{
				census.people[pop.getCulture()][stateName] += pop.getSize();
				census.religions[pop.getCulture()][pop.getReligion()] += pop.getSize();
				census.stateTotals[stateName] += pop.getSize();
			}
	return census;
}

std::set<std::string> V3::PoliticalManager::getCulturesWithNations(const mappers::CultureMapper& cultureMapper) const
{
	// Decentralized nations don't count, Vic3 won't rally behind them. Landless ones do if they can be released: Icelanders want an Iceland,
	// not a Scandinavia that can only be formed. Settlers have no old nation to bring back, so any landless one will do for a neoculture.
	std::set<std::string> cultures;
	for (const auto& country: countries | std::views::values)
	{
		if (country->getProcessedData().type == "decentralized")
			continue;
		const auto standsForAll = isLandedOrReleasable(*country);
		for (const auto& culture: country->getProcessedData().cultures)
			if (standsForAll || cultureMapper.isNeoCulture(culture))
				cultures.emplace(culture);
	}
	return cultures;
}

bool V3::PoliticalManager::isLandedOrReleasable(const Country& country) const
{
	// We make a landless country releasable if it has cores somewhere (see expandReleasablesFootprint), the game has its own list.
	return !country.getSubStates().empty() || !country.getUnownedCoreSubStates().empty() || releasablesLoader.getReleasables().contains(country.getTag());
}

std::map<std::string, std::vector<std::string>> V3::PoliticalManager::getHomelandStates(const ClayManager& clayManager)
{
	std::map<std::string, std::vector<std::string>> homelandStates;
	for (const auto& [stateName, state]: clayManager.getStates())
		for (const auto& culture: state->getHomelands())
			homelandStates[culture].push_back(stateName);
	return homelandStates;
}

std::shared_ptr<EU4::Country> V3::PoliticalManager::findDeadNation(const std::string& culture,
	 const std::map<std::string, std::set<std::string>>& cultureRecord,
	 const std::map<std::string, std::shared_ptr<EU4::Country>>& deadCountries)
{
	// A dead EU4 country whose primary culture became ours and nothing else. A culture that became others too could name a settler nation after
	// the old country. Of several, the grandest EU4 rank
	// wins, then the first tag. Nameless ones would lend us nothing.
	std::shared_ptr<EU4::Country> found;
	for (const auto& deadCountry: deadCountries | std::views::values)
	{
		if (!deadCountry || deadCountry->getAllNameLocalizations().empty())
			continue;
		const auto& recordItr = cultureRecord.find(deadCountry->getPrimaryCulture());
		if (recordItr == cultureRecord.end() || recordItr->second != std::set{culture})
			continue;
		if (!found || deadCountry->getGovernmentRank() > found->getGovernmentRank())
			found = deadCountry;
	}
	return found;
}

std::string V3::PoliticalManager::getSecessionTag(const std::shared_ptr<EU4::Country>& deadNation) const
{
	// A dead EU4 country's tag goes through country_mappings.txt like a living one's would. Not if a living EU4 country has its tag (and
	// mapping) now, and not onto a vanilla country nobody took: its definition still speaks for its own culture.
	if (!deadNation || countryMapper->getV3Tag(deadNation->getTag()))
		return countryMapper->requestNewV3Tag();
	const auto& tag = countryMapper->assignV3TagToEU4Country(deadNation);
	if (!countries.contains(tag))
		return tag;
	const auto& newTag = countryMapper->requestNewV3Tag();
	countryMapper->relink(deadNation->getTag(), tag, newTag);
	return newTag;
}

void V3::PoliticalManager::foundSecessionNation(const std::string& culture,
	 const std::vector<std::string>& homelandStates,
	 const std::shared_ptr<EU4::Country>& deadNation,
	 const CultureCensus& census,
	 const ClayManager& clayManager,
	 const mappers::CultureMapper& cultureMapper,
	 const LocalizationLoader& v3LocLoader)
{
	// The capital is the homeland state with most of its people; on a tie the first by name, so every run founds the same.
	const auto capital = pickSecessionCapital(homelandStates, census.people.at(culture));

	const auto tag = getSecessionTag(deadNation);
	auto country = std::make_shared<Country>();
	country->setTag(tag);

	ProcessedData data;
	data.cultures.emplace(culture);
	data.type = secessionNationMapper.getType(clayManager, capital);
	data.capitalStateName = capital;
	const auto& religions = census.religions.at(culture);
	data.religion = std::ranges::max_element(religions, [](const auto& lhs, const auto& rhs) {
		return lhs.second < rhs.second;
	})->first;
	country->setProcessedData(data);

	// Without a dead country to go by, the nation is named after its capital, and the culture is its adjective: Catalonia, Catalan.
	std::string adjective = culture;
	std::optional<commonItems::Color> color;
	if (const auto& defItr = cultureMapper.getV3CultureDefinitions().find(culture); defItr != cultureMapper.getV3CultureDefinitions().end())
	{
		color = defItr->second.color;
		if (const auto& locItr = defItr->second.locBlock.find("english"); locItr != defItr->second.locBlock.end())
			adjective = locItr->second;
	}
	if (const auto& loc = v3LocLoader.getLocForKey(culture, "english"); loc && !loc->empty())
		adjective = *loc;
	const auto& name = v3LocLoader.getLocForKey(capital, "english").value_or(capital);
	country->generateSecessionNationData(deadNation, countryTierMapper, homelandStates.size(), name, adjective, color);

	// Every homeland state goes with it as a whole when released, also the parts nobody owns.
	country->addUnownedProvinces(getHomelandProvinceIDs(homelandStates, clayManager));

	Log(LogLevel::Debug) << "Founded " << tag << " (" << country->getName("english") << ") for " << culture << ", " << data.type << ", capital " << capital
								<< ", " << homelandStates.size() << " homeland states" << (deadNation ? ", after dead EU4 " + deadNation->getTag() : "") << ".";
	countries.emplace(tag, country);
}

void V3::PoliticalManager::setupLaws(const mappers::CultureMapper& cultureMapper, const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Setting up laws for landed EU4 countries.";
	auto counter = 0;
	auto serf = 0;
	auto tenet = 0;
	auto home = 0;
	auto noschool = 0;
	auto relig = 0;
	auto priv = 0;
	auto univ = 0;
	for (const auto& country: countries | std::views::values)
	{
		if (!TechValues::isValidCountryForTechConversion(*country))
		{
			fitLawsToVic3Variants(*country, clayManager); // they may hold laws from elsewhere.
			continue;
		}

		// Who we are decides whether we have castes or an edo system (Vic3 1.15), and with them, law groups for them.
		country->determineSocialHierarchy(cultureMapper);

		// ORDER matters! We can set some laws without having other blocking them if we set them first.
		// We go by what's *important*. Political first!
		grantLawFromGroup("lawgroup_governance_principles", country);
		fitLawsToVic3Variants(*country, clayManager);
		// Theocracy leaves State Religion as the only church law, and State Religion rules out Public and Private Schools.
		// Settle the church before the schools, or the country ends up with no church law and schools it can't keep.
		if (country->getProcessedData().laws.contains("law_theocracy"))
			grantLawFromGroup("lawgroup_church_and_state", country);
		grantLawFromGroup("lawgroup_distribution_of_power", country);
		grantLawFromGroup("lawgroup_slavery", country);
		grantLawFromGroup("lawgroup_citizenship", country);
		if (country->getProcessedData().socialHierarchy == "british_indian_caste_system")
			grantLawFromGroup("lawgroup_caste_hegemony", country);
		if (country->getProcessedData().socialHierarchy == "edo_system")
			grantLawFromGroup("lawgroup_edo_social_system", country);
		grantLawFromGroup("lawgroup_education_system", country); // exception to the rule, education is important to block serfdoms and other problematic reforms.
		grantLawFromGroup("lawgroup_land_reform", country);
		fitLawsToVic3Variants(*country, clayManager);
		grantLawFromGroup("lawgroup_colonization", country);
		grantLawFromGroup("lawgroup_church_and_state", country);
		grantLawFromGroup("lawgroup_economic_system", country);
		lawMapper.freeTheSerfs(*country);
		grantLawFromGroup("lawgroup_bureaucracy", country);
		grantLawFromGroup("lawgroup_army_model", country);
		if (country->isCoastal()) // the game hides this group from the landlocked.
			grantLawFromGroup("lawgroup_navy_model", country);
		grantLawFromGroup("lawgroup_taxation", country);
		grantLawFromGroup("lawgroup_trade_policy", country);
		grantLawFromGroup("lawgroup_internal_security", country);
		grantLawFromGroup("lawgroup_migration", country);
		grantLawFromGroup("lawgroup_policing", country);
		grantLawFromGroup("lawgroup_rights_of_women", country);
		// Social LAST.
		grantLawFromGroup("lawgroup_labor_rights", country);
		grantLawFromGroup("lawgroup_labour_associations", country);
		grantLawFromGroup("lawgroup_childrens_rights", country);
		grantLawFromGroup("lawgroup_free_speech", country);
		grantLawFromGroup("lawgroup_health_system", country);
		grantLawFromGroup("lawgroup_welfare", country);
		fitLawsToVic3Variants(*country, clayManager);
		fitLawsToFrontier(*country, clayManager);
		++counter;

		// Laws are set, figure out which institutions our laws have
		setupInstitutions(country);

		// Some debugging logs to help with debugging on forums.
		if (country->getProcessedData().laws.contains("law_serfdom"))
		{
			serf++;
		}
		if (country->getProcessedData().laws.contains("law_tenant_farmers"))
			tenet++;
		if (country->getProcessedData().laws.contains("law_homesteading"))
			home++;
		if (country->getProcessedData().laws.contains("law_no_schools"))
			noschool++;
		if (country->getProcessedData().laws.contains("law_religious_schools"))
			relig++;
		if (country->getProcessedData().laws.contains("law_private_schools"))
			priv++;
		if (country->getProcessedData().laws.contains("law_public_schools"))
			univ++;
	}
	Log(LogLevel::Info) << "<> " << counter << " countries codified.";
	Log(LogLevel::Debug) << "<> " << serf << " serfdom, " << tenet << " tenant farmers, " << home << " homesteading.";
	Log(LogLevel::Debug) << "<> " << noschool << " no schooling, " << relig << " religious schools, " << priv << " private schools, " << univ
								<< " public schools.";
}

void V3::PoliticalManager::setupInstitutions(const std::shared_ptr<Country>& country) const
{
	for (const auto& law: country->getProcessedData().laws)
	{
		if (auto institution = lawMapper.getLaws().at(law).institution; !institution.empty())
		{
			if (institution == "institution_schools")
				country->addInstitution(institution, 3); // boost to max to generate starting literacy.
			else
				country->addInstitution(institution, 1); // otherwise don't.
		}
	}
}

void V3::PoliticalManager::grantLawFromGroup(const std::string& lawGroup, const std::shared_ptr<Country>& country) const
{
	if (const auto law = lawMapper.grantLawFromGroup(lawGroup, *country); law)
	{
		country->addLaw(*law);

		// Knowing what's discrimination level in a country is relevant when incorporating or not incorporating states.
		if (lawGroup == "lawgroup_citizenship")
		{
			ProcessedData::DISCRIMINATION_LEVEL discrimination;
			if (*law == "law_ethnostate")
				discrimination = ProcessedData::DISCRIMINATION_LEVEL::Ethnostate;
			else if (*law == "law_national_supremacy")
				discrimination = ProcessedData::DISCRIMINATION_LEVEL::National_Supremacy;
			else if (*law == "law_racial_segregation")
				discrimination = ProcessedData::DISCRIMINATION_LEVEL::Racial_Segregation;
			else if (*law == "law_cultural_exclusion")
				discrimination = ProcessedData::DISCRIMINATION_LEVEL::Cultural_Exclusion;
			else if (*law == "law_multicultural")
				discrimination = ProcessedData::DISCRIMINATION_LEVEL::Multicultural;
			else
				discrimination = ProcessedData::DISCRIMINATION_LEVEL::Unknown;

			country->setDiscriminationLevel(discrimination);
		}
	}
}

void V3::PoliticalManager::convertDiplomacy(const std::vector<EU4::EU4Agreement>& eu4Agreements, const date& conversionDate)
{
	Log(LogLevel::Info) << "-> Transcribing diplomatic agreements.";

	auto skippedSubjects = 0;
	auto skippedArticles = 0;

	// Subjects first. Treaties want to know who's whose subject.
	auto sortedAgreements = eu4Agreements;
	std::ranges::stable_partition(sortedAgreements, [this](const auto& agreement) {
		const auto& newType = diplomaticMapper.getAgreementType(agreement.getAgreementType());
		return newType && subjectTypeLoader.isSubjectType(*newType);
	});

	for (const auto& agreement: sortedAgreements)
	{
		const auto& EU4Tag1 = agreement.getOriginTag();
		auto ifV3Tag1 = countryMapper->getV3Tag(EU4Tag1);
		if (!ifV3Tag1)
			continue;
		auto V3Tag1 = *ifV3Tag1;

		const auto& EU4Tag2 = agreement.getTargetTag();
		auto ifV3Tag2 = countryMapper->getV3Tag(EU4Tag2);
		if (!ifV3Tag2)
			continue;
		auto V3Tag2 = *ifV3Tag2;

		const auto& country1 = countries.find(V3Tag1);
		const auto& country2 = countries.find(V3Tag2);
		if (country1 == countries.end())
		{
			Log(LogLevel::Warning) << "Vic3 country " << V3Tag1 << " used in diplomatic agreement doesn't exist";
			continue;
		}
		if (country2 == countries.end())
		{
			Log(LogLevel::Warning) << "Vic3 country " << V3Tag2 << " used in diplomatic agreement doesn't exist";
			continue;
		}

		// Don't create for/with nations that didn't survive province conversion!
		if (country1->second->getSubStates().empty())
			continue;
		if (country2->second->getSubStates().empty())
			continue;

		auto& r1 = country1->second->getRelation(V3Tag2); // relation TO target
		auto& r2 = country2->second->getRelation(V3Tag1); // relation TO source

		Agreement newAgreement;
		newAgreement.first = V3Tag1;
		newAgreement.second = V3Tag2;
		newAgreement.start_date = agreement.getStartDate();
		if (newAgreement.start_date.getYear() <= 1)
			newAgreement.start_date = conversionDate; // In case the save doesn't date it.

		// translate eu4 to vic3 agreement.
		if (const auto& newType = diplomaticMapper.getAgreementType(agreement.getAgreementType()); newType)
			newAgreement.type = *newType;

		// boost relations.
		const auto boost = diplomaticMapper.getRelationshipBoost(agreement.getAgreementType());
		r1.increaseRelations(boost);
		r2.increaseRelations(boost);

		// fix specifics
		if (agreement.getAgreementType() == "private_enterprise" && country2->second->getSourceCountry()->isTradeCompany())
		{
			// if this is a TC agreement, push everyone out of isolationism into mercantilism!
			country1->second->leaveIsolationism();
			country2->second->leaveIsolationism();
		}
		if (newAgreement.type == "vassal")
		{
			// Watch for westernization!
			if (country1->second->getProcessedData().type != "unrecognized")
				newAgreement.type = "puppet";
		}
		if (newAgreement.type == "puppet" || newAgreement.type == "dominion" || newAgreement.type == "colony")
		{
			// Watch for westernization!
			if (country1->second->getProcessedData().type == "unrecognized")
				newAgreement.type = "vassal";
		}
		if (newAgreement.type == "tributary")
		{
			// Watch for westernization!
			if (country1->second->getProcessedData().type != "unrecognized")
				newAgreement.type = "protectorate";
		}
		if (newAgreement.type == "protectorate" || newAgreement.type == "chartered_company")
		{
			// Watch for westernization!
			if (country1->second->getProcessedData().type == "unrecognized")
				newAgreement.type = "tributary";
		}
		/* if (newAgreement.type == "customs_union") // Obsoleted by the new "Power Bloc" system
		{
			// vic3 has this reversed
			newAgreement.first = V3Tag2;
			newAgreement.second = V3Tag1;

			// if someone's isolationist, bail.
			if (country1->second->getProcessedData().laws.contains("law_isolationism") || country2->second->getProcessedData().laws.contains("law_isolationism"))
				continue;
		}*/
		if (treatyArticleLoader.isTreatyArticle(newAgreement.type))
		{
			if (!addTreatyArticle(newAgreement))
				++skippedArticles;
			continue; // Treaties are no pacts.
		}

		if (subjectTypeLoader.isSubjectType(newAgreement.type) && (!canHoldSubjectPact(*country1->second) || !canHoldSubjectPact(*country2->second)))
		{
			// Vic3 1.15 subject types take no decentralized countries on either side, and breaks such pacts on day one.
			// Relations keep their boost.
			++skippedSubjects;
			continue;
		}

		if (subjectTypeLoader.isSubjectType(newAgreement.type))
		{
			// For subjects, set libertyDesire, reduced by 50 because Vic3 default is 50.
			newAgreement.libertyDesire = country2->second->getSourceCountry()->getLibertyDesire() - 50;
			// and record overlordship locally for further use.
			country2->second->setOverlord(V3Tag1);
			fitLawsToSubjects(*country2->second);
		}

		// store agreement
		if (!newAgreement.type.empty())
		{
			agreements.push_back(newAgreement);
		}

		// PU fix - having same fellow in a PU leads to a CTD, so file a flag to delete ruler in PUs.
		if (newAgreement.type == "personal_union")
		{
			country2->second->setDeleteRulerFlag();
		}
	}
	Log(LogLevel::Info) << "<> Transcribed " << agreements.size() << " agreements and " << treaties.size() << " treaties, skipped " << skippedSubjects
							  << " subject pacts with decentralized countries and " << skippedArticles << " treaty articles.";
}

bool V3::PoliticalManager::addTreatyArticle(const Agreement& agreement)
{
	const auto& country1 = countries.at(agreement.first);
	const auto& country2 = countries.at(agreement.second);

	// Alliances and their ilk end the moment one side becomes the other's subject, and subjects don't sign treaties of their own.
	if (!country1->getOverlord().empty() || !country2->getOverlord().empty())
		return false;
	// Decentralized nations do no diplomacy in Vic3. Whatever EU4 had them sign, they've forgotten.
	if (country1->getProcessedData().type == "decentralized" || country2->getProcessedData().type == "decentralized")
		return false;

	// We don't ask for international_relations. Whatever was signed in EU4 stands, and if the
	// game thinks the signatories are too backward for it, it'll dissolve the treaty on its own. Adds a bit of dynamism.

	const auto& articleRules = treatyArticleLoader.getTreatyArticles().at(agreement.type);
	TreatyArticle newArticle;
	newArticle.article = agreement.type;
	newArticle.state = agreement.state;
	if (!articleRules.isMutual()) // directed
	{
		newArticle.source = agreement.first;
		newArticle.target = agreement.second;
	}

	// One treaty per pair of countries, whichever way around.
	const auto pair = std::minmax(agreement.first, agreement.second);
	auto treatyItr = std::ranges::find_if(treaties, [&pair](const Treaty& treaty) {
		return std::minmax(treaty.first, treaty.second) == pair;
	});
	if (treatyItr == treaties.end())
	{
		Treaty newTreaty;
		newTreaty.first = agreement.first;
		newTreaty.second = agreement.second;
		newTreaty.start_date = agreement.start_date;
		newTreaty.bindingYears = diplomaticMapper.getTreatyBindingYears();
		treaties.emplace_back(newTreaty);
		treatyItr = std::prev(treaties.end());
	}
	auto& treaty = *treatyItr;

	if (std::ranges::find(treaty.articles, newArticle) != treaty.articles.end())
		return true; // Got that one already.

	// Mutually exclusive articles (mutual_exclusions in common/treaty_articles): the stronger one stays (article_strength in
	// diplomatic_map.txt).
	const auto& exclusions = articleRules.getMutualExclusions();
	for (const auto& article: treaty.articles)
		if (exclusions.contains(article.article) &&
			 diplomaticMapper.getArticleStrength(article.article) <= diplomaticMapper.getArticleStrength(newArticle.article))
			return false;
	std::erase_if(treaty.articles, [&exclusions](const TreatyArticle& article) {
		return exclusions.contains(article.article);
	});

	// Articles that exist only with some DLC (has_dlc_feature in common/treaty_articles), any one of the features will do. Vanilla wraps
	// such treaties in has_dlc_feature, and so do we.
	treaty.dlcFeatures.insert(articleRules.getDLCFeatures().begin(), articleRules.getDLCFeatures().end());
	if (agreement.start_date < treaty.start_date)
		treaty.start_date = agreement.start_date;
	treaty.articles.emplace_back(newArticle);
	return true;
}

void V3::PoliticalManager::createPowerBlocs()
{
	Log(LogLevel::Info) << "-> Creating Power Blocs.";

	// We ask if countries have subjects, and then make some determination based of their governing principles.
	// The major exception is HRE, which we utterly ignore in this context and throw them manually into separate power bloc.

	const auto chains = collectBlocChains();
	for (const auto& [overlord, subjects]: mergeBlocChains(chains))
		if (const auto& bloc = formPowerBloc(overlord, subjects, chains); bloc)
			powerBlocs.emplace_back(*bloc);
	Log(LogLevel::Info) << "<> Crafted " << powerBlocs.size() << " power blocs.";
	// Onto HRE.
}

V3::PoliticalManager::BlocChains V3::PoliticalManager::collectBlocChains() const
{
	BlocChains chains;
	auto blocSubjectTypes = subjectTypeLoader.getSubjectTypes();
	blocSubjectTypes.emplace("power_bloc");

	for (const auto& agreement: agreements)
	{
		// skip anything to do with HREmembers. They can't be members of any bloc but HRE. Their subjects also are NOT in HRE unless they are HREmembers.
		if (isInHRE(*countries.at(agreement.first)) || isInHRE(*countries.at(agreement.second)))
			continue;
		if (!blocSubjectTypes.contains(agreement.type))
			continue;

		chains.ownerSubjects[agreement.first].emplace(agreement.second);
		chains.subjectOwner.emplace(agreement.second, agreement.first);

		// We're effectively saying the block started existing when the owner got its first subject, whomever it was.
		const auto& [startDate, isNew] = chains.startDates.emplace(agreement.first, agreement.start_date);
		if (!isNew && startDate->second > agreement.start_date)
			startDate->second = agreement.start_date;
	}
	return chains;
}

bool V3::PoliticalManager::isInHRE(const Country& country)
{
	return country.getProcessedData().isHREmember || country.getProcessedData().isHREmperor;
}

std::map<std::string, std::set<std::string>> V3::PoliticalManager::mergeBlocChains(const BlocChains& chains)
{
	// For subject chains, we need to throw everything under the overlord, including the owners.
	// We'll be retaining the overlord's startDate of grabbing the original subject regardless of the subject's dates.
	std::map<std::string, std::set<std::string>> mergedOwnerSubjects;
	for (const auto& [owner, subjects]: chains.ownerSubjects)
	{
		const auto& overlord = chains.subjectOwner.find(owner);
		if (overlord == chains.subjectOwner.end())
		{
			mergedOwnerSubjects[owner].insert(subjects.begin(), subjects.end());
			continue;
		}
		// This nation is both a subject and an owner, possibly a colonial nation or PU having own vassals.
		// Throw both owner and its subjects under the overlord.
		mergedOwnerSubjects[overlord->second].emplace(owner);
		mergedOwnerSubjects[overlord->second].insert(subjects.begin(), subjects.end());
	}
	return mergedOwnerSubjects;
}

std::optional<V3::PowerBloc> V3::PoliticalManager::formPowerBloc(const std::string& overlord,
	 const std::set<std::string>& subjects,
	 const BlocChains& chains) const
{
	const auto& owner = countries.at(overlord);
	// Ignore dead people, and those somebody else leads. Their chain went to the top already.
	if (owner->getSubStates().empty() || !owner->getSourceCountry() || chains.subjectOwner.contains(overlord))
		return std::nullopt;

	// Overlord's block just wasn't good enough to become an actual block. This is fine.
	const auto& identity = pickBlocIdentity(*owner);
	if (!identity)
		return std::nullopt;

	if (!leaveIsolationismTogether(*owner, subjects))
		return std::nullopt;

	auto bloc = PowerBloc(overlord,
		 subjects,
		 *identity,
		 overlord + "_BLOC",
		 getBlocPrinciple(*identity),
		 owner->getProcessedData().color,
		 chains.startDates.at(overlord));

	// Let's briefly consider localization. In English only. Let's not even pretend we can dynamically generate bloc names for non-english.
	static const std::set<std::string> knownVic3Localizations =
		 {"braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"};
	const auto blocName = owner->getAdjective("english") + " " + generatePowerBlockSuffix(overlord, *identity);
	for (const auto& locLanguage: knownVic3Localizations)
		bloc.localizations.emplace(locLanguage, blocName);

	return bloc;
}

std::optional<std::string> V3::PoliticalManager::pickBlocIdentity(const Country& owner)
{
	// Are we, perchance, a revolutionary target?
	if (owner.getSourceCountry()->isRevolutionary())
		return "identity_ideological_union";
	if (!owner.getWasGP())
		return std::nullopt;

	// Great powers go by their government.
	static const std::map<std::string, std::string> identities = {{"native", "identity_military_treaty_organization"},
		 {"tribal", "identity_military_treaty_organization"},
		 {"monarchy", "identity_sovereign_empire"},
		 {"theocracy", "identity_religious"},
		 {"republic", "identity_trade_league"}};
	if (const auto& identity = identities.find(owner.getSourceCountry()->getGovernment()); identity != identities.end())
		return identity->second;
	return std::nullopt;
}

std::string V3::PoliticalManager::getBlocPrinciple(const std::string& identity)
{
	static const std::map<std::string, std::string> principles = {{"identity_ideological_union", "principle_creative_legislature_1"},
		 {"identity_military_treaty_organization", "principle_defensive_cooperation_1"},
		 {"identity_sovereign_empire", "principle_vassalization_1"},
		 {"identity_religious", "principle_divine_economics_1"},
		 {"identity_trade_league", "principle_internal_trade_1"}};
	return principles.at(identity);
}

bool V3::PoliticalManager::leaveIsolationismTogether(Country& owner, const std::set<std::string>& subjects) const
{
	// Fix leftover blockers.
	auto allAlive = true;
	owner.leaveIsolationism();
	for (const auto& tag: subjects)
	{
		const auto& subject = countries.at(tag);
		subject->leaveIsolationism();
		// Ignore dead people.
		if (subject->getSubStates().empty())
			allAlive = false;
	}
	return allAlive;
}

std::string V3::PoliticalManager::generatePowerBlockSuffix(const std::string& tag, const std::string& identity)
{
	std::vector<std::string> empireNames = {"Empire", "Imperium", "United Front", "Association", "Dominion", "Imperial Circle", "Grand Coalition", "Expanse"};
	std::vector<std::string> theocracyNames = {"Holy League", "Union", "Virtuous League", "Crusade", "League of the Faithful", "Harmony"};
	std::vector<std::string> republicanNames = {"Syndicate", "Convention", "Trade Pact", "Customs Group", "Financial Bloc", "Import Export"};
	std::vector<std::string> defensiveNames = {"Coalition", "Response Force", "Preventionist League", "Defensive Alliance", "Strategic Confederation"};
	std::vector<std::string> ideologicalNames = {"League for Truth", "Congress", "Normalization Pact", "Pacification League", "Convention"};
	std::string locSuffix;

	int pick = tag[0] * 23 + tag[1] * 13 + tag[2] * 7 + 11; // Why the hell not. I will die on this hill.

	if (identity == "identity_sovereign_empire")
		return empireNames[pick % static_cast<int>(empireNames.size())];
	if (identity == "identity_religious")
		return theocracyNames[pick % static_cast<int>(theocracyNames.size())];
	if (identity == "identity_trade_league")
		return republicanNames[pick % static_cast<int>(republicanNames.size())];
	if (identity == "identity_military_treaty_organization")
		return defensiveNames[pick % static_cast<int>(defensiveNames.size())];
	if (identity == "identity_ideological_union")
		return ideologicalNames[pick % static_cast<int>(ideologicalNames.size())];

	return "Joint Mass-Confederate Coalition of Force";
}

void V3::PoliticalManager::createHREPowerBloc(bool HREexists, bool decentralized)
{
	Log(LogLevel::Info) << "-> Creating HREBloc.";

	if (!HREexists)
	{
		Log(LogLevel::Info) << "<> No HREmperor detected.";
		return;
	}

	std::set<std::string> members;
	std::string emperor;

	for (const auto& [tag, country]: countries)
	{
		// Ignore dead people.
		if (country->getSubStates().empty())
			continue;

		if (country->getProcessedData().isHREmperor)
		{
			emperor = tag;
			continue;
		}
		if (country->getProcessedData().isHREmember)
		{
			members.emplace(tag);
		}
	}

	// A subject can't sit in the emperor's bloc while its overlord is outside it (Vic3 drops it with an error), so it follows the overlord.
	std::erase_if(members, [this, &members, &emperor](const std::string& tag) {
		const auto& overlord = countries.at(tag)->getOverlord();
		return !overlord.empty() && overlord != emperor && !members.contains(overlord);
	});

	if (members.empty())
	{
		Log(LogLevel::Info) << "<> No HRE members means no HRE.";
		return;
	}

	if (emperor.empty())
	{
		Log(LogLevel::Warning) << "<> HRE exists but no emperor? Bailing!";
		return;
	}

	const std::string identity = decentralized ? "identity_military_treaty_organization" : "identity_sovereign_empire";
	powerBlocs.emplace_back(PowerBloc(emperor,
		 members,
		 identity,
		 "HOLY_ROMAN_EMPIRE_BLOC",
		 getBlocPrinciple(identity),
		 commonItems::Color(std::array<int, 3>{150, 177, 161}),
		 date("962.2.2")));

	Log(LogLevel::Info) << "<> HREBloc created, " << members.size() << " members, emperor " << emperor << ".";
}

void V3::PoliticalManager::convertRivals()
{
	Log(LogLevel::Info) << "-> Transcribing rivalries.";
	auto counter = 0;

	for (const auto& [tag, country]: countries)
	{
		if (!country->getSourceCountry())
			continue;
		if (country->getSubStates().empty())
			continue;
		const auto& eu4Rivals = country->getSourceCountry()->getRivals();
		std::set<std::string> newRivals;
		for (const auto& rival: eu4Rivals)
		{
			if (!isEU4CountryConvertedAndLanded(rival))
				continue;

			const auto& rivalTag = countryMapper->getV3Tag(rival);
			const auto& rivalCountry = countries.at(*rivalTag);
			if (rivalCountry->getSubStates().empty())
				continue;

			auto& r1 = country->getRelation(*rivalTag);
			auto& r2 = rivalCountry->getRelation(tag);

			r1.increaseRelations(-100);
			r2.increaseRelations(-100);

			// only create an actual rivalry if it's a same-westernization country, or it'll autobreak at game start.
			// Vic3 1.15 also breaks rivalries at once when either side is decentralized or a subject (subjects can't run aggressive diplomacy).
			if (country->getProcessedData().westernized == rivalCountry->getProcessedData().westernized && canHoldRivalry(*country) &&
				 canHoldRivalry(*rivalCountry))
				newRivals.emplace(*rivalTag);
			++counter;
		}
		country->setRivals(newRivals); // rivals are one-way, but relations suck both ways.
	}
	Log(LogLevel::Info) << "<> Transcribed " << counter << " rivalries.";
}

bool V3::PoliticalManager::canHoldRivalry(Country& country)
{
	return country.getProcessedData().type != "decentralized" && country.getOverlord().empty();
}

bool V3::PoliticalManager::canHoldSubjectPact(const Country& country)
{
	return country.getProcessedData().type != "decentralized";
}

void V3::PoliticalManager::convertTruces(const date& lastEU4Date)
{
	Log(LogLevel::Info) << "-> Transcribing truces.";
	auto counter = 0;

	for (const auto& country: countries | std::views::values)
	{
		if (!country->getSourceCountry())
			continue;
		if (country->getSubStates().empty())
			continue;
		for (const auto& [target, relation]: country->getSourceCountry()->getRelations())
		{
			if (!relation.getTruceExpiry())
				continue;
			if (!isEU4CountryConvertedAndLanded(target))
				continue;
			const auto& targetTag = countryMapper->getV3Tag(target);

			auto nominalExpiry = *relation.getTruceExpiry();
			const int conversionDateDays = lastEU4Date.getYear() * 365 + lastEU4Date.getMonth() * 30 + lastEU4Date.getDay(); // approximating

			const auto remainingTruceDays = nominalExpiry.getYear() * 365 + nominalExpiry.getMonth() * 30 + nominalExpiry.getDay() - conversionDateDays;
			const auto remainingTruceMonths = static_cast<int>(std::round(static_cast<double>(remainingTruceDays) / 30.417)); // let's .. approximate.
			if (remainingTruceMonths <= 0)
				continue; // The truce ran out before the save's last day.

			country->addTruce(*targetTag, remainingTruceMonths);
			counter++;
		}
	}
	Log(LogLevel::Info) << "<> Transcribed " << counter << " truces.";
}

bool V3::PoliticalManager::isEU4CountryConvertedAndLanded(const std::string& eu4Tag) const
{
	const auto& targetTag = countryMapper->getV3Tag(eu4Tag);
	if (!targetTag)
		return false;
	if (!countries.contains(*targetTag))
		return false;
	const auto& targetCountry = countries.at(*targetTag);
	if (targetCountry->getSubStates().empty())
		return false;
	return true;
}

void V3::PoliticalManager::convertCharacters(const date& conversionDate,
	 Configuration::STARTDATE startDate,
	 const ClayManager& clayManager,
	 mappers::CultureMapper& cultureMapper,
	 const mappers::ReligionMapper& religionMapper,
	 const EU4::CultureLoader& cultureLoader,
	 const EU4::ReligionLoader& religionLoader)
{
	Log(LogLevel::Info) << "-> Importing Characters.";
	auto counter = 0;

	float ageShift = 0; // how much do we shift the character's ages forward? We don't want a bunch of 200-year olds.
	if (startDate == Configuration::STARTDATE::Vanilla)
		ageShift = date("1836.1.1").diffInYears(conversionDate);

	for (const auto& country: countries | std::views::values)
	{
		if (!TechValues::isValidCountryForTechConversion(*country))
			continue;
		country->convertCharacters(characterTraitMapper, ageShift, clayManager, cultureMapper, religionMapper, cultureLoader, religionLoader, conversionDate);
		country->electRuler(politicalDefines);
		counter += static_cast<int>(country->getProcessedData().characters.size());
	}
	Log(LogLevel::Info) << "<> Imported " << counter << " Characters. Some died along the way. We buried those.";
	Log(LogLevel::Debug) << "You won't find the corpses.";
}

void V3::PoliticalManager::attemptColonialTagReplacement(const mappers::ColonialRegionMapper& colonialRegionMapper, const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Attempting colonial tag replacement.";

	std::map<std::string, std::string> tagsToUpdate; // new->old
	std::set<std::string> reservedTags;					 // set aside for renamed colonies, see below.

	auto colonies = getReplaceableColonies();

	// Six colonies around Quebec can't all be Quebec. The biggest gets first pick, and the others take whatever fits them next.
	std::ranges::stable_sort(colonies, [](const auto& lhs, const auto& rhs) {
		return lhs.second->getSubStates().size() > rhs.second->getSubStates().size();
	});
	for (const auto& [tag, country]: colonies)
	{
		for (const auto& candidate: colonialTagMapper.getColonialTagCandidates(*country, colonialRegionMapper, clayManager))
		{
			if (!isValidForColonialReplacement(candidate) || tagsToUpdate.contains(candidate) || reservedTags.contains(candidate))
				continue;

			// A colony its player named, still under its overlord, is no longer Mexico or Peru, but whatever they called it. It keeps
			// its tag and its name, and Mexico waits for it: should it break free, a decision lets it become Mexico. Colonies that are
			// free already get Mexico right away, whatever they were called.
			if (country->getSourceCountry()->hasCustomName() && !country->getSourceCountry()->getOverLord().empty())
			{
				reservedTags.emplace(candidate);
				colonialRenames.emplace(tag, candidate);
			}
			else
			{
				tagsToUpdate.emplace(candidate, tag);
			}
			break;
		}
	}

	for (const auto& [replacement, tag]: tagsToUpdate)
		changeTag(replacement, tag);

	Log(LogLevel::Info) << "<> Swapped " << tagsToUpdate.size() << " of " << colonies.size() << " colonies for colonial tags, and set " << colonialRenames.size()
							  << " aside for renamed colonies.";
}

std::vector<std::pair<std::string, std::shared_ptr<V3::Country>>> V3::PoliticalManager::getReplaceableColonies() const
{
	std::vector<std::pair<std::string, std::shared_ptr<Country>>> colonies;
	for (const auto& [tag, country]: countries)
	{
		if (!TechValues::isValidCountryForTechConversion(*country))
			continue;
		if (!country->getSourceCountry()->isColony())
			continue;

		// focus only on CXX countries. On vic3 side as well! We don't want to delete canonical vic3 countries!
		const auto& eu4tag = country->getSourceCountry()->getTag();
		if (!eu4tag.starts_with("C") || !countryMapper->tagIsDynamic(eu4tag) || !countryMapper->tagIsDynamic(tag))
			continue;
		colonies.emplace_back(tag, country);
	}
	return colonies;
}

bool V3::PoliticalManager::isValidForColonialReplacement(const std::string& tag) const
{
	if (!countries.contains(tag))
		return true;
	if (!countries.at(tag)->getSourceCountry())
		return true;
	return false;
}

void V3::PoliticalManager::changeTag(const std::string& replacement, const std::string& tag)
{
	if (countries.contains(replacement))
		countries[replacement] = countries[tag];
	else
		countries.emplace(replacement, countries.at(tag));
	countries.erase(tag);

	countries[replacement]->setTag(replacement);

	countryMapper->relink(countries.at(replacement)->getSourceCountry()->getTag(), tag, replacement);
}

void V3::PoliticalManager::importVNColonialDiplomacy(const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Importing VN Colonial Diplomacy";
	auto counter = 0;

	for (const auto& colonyRule: clayManager.getVNColonialMapper().getVNColonies())
	{
		if (colonyRule.getSubjects().empty())
			continue;
		const auto& keyProvince = colonyRule.getKeyProvince();
		const auto keyOwnerTag = clayManager.getProvinceOwnerTag(keyProvince);
		if (!keyOwnerTag || !countries.contains(*keyOwnerTag))
			continue;
		const auto& keyOwner = countries.at(*keyOwnerTag);

		for (const auto& targetTag: colonyRule.getSubjects())
		{
			if (!countries.contains(targetTag))
				continue;
			const auto& target = countries.at(targetTag);

			auto& r1 = keyOwner->getRelation(targetTag);
			auto& r2 = target->getRelation(*keyOwnerTag);
			r1.increaseRelations(50);
			r2.increaseRelations(50);

			Agreement newAgreement;
			newAgreement.first = *keyOwnerTag;
			newAgreement.second = targetTag;
			newAgreement.type = colonyRule.getSubjectType();
			agreements.push_back(newAgreement);
			++counter;
		}
	}

	Log(LogLevel::Info) << "<> Imported " << counter << " subject agreements.";
}

int V3::PoliticalManager::getWorldPopCount() const
{
	auto theCountries = std::views::values(countries);
	return getCountriesPopCount({theCountries.begin(), theCountries.end()});
}

int V3::PoliticalManager::getCountriesPopCount(std::vector<std::shared_ptr<Country>> theCountries)
{
	return std::accumulate(theCountries.begin(), theCountries.end(), 0, [](int sum, const auto& country) {
		return sum + country->getPopCount();
	});
}

void V3::PoliticalManager::importVanillaDiplomacy()
{
	Log(LogLevel::Info) << "-> Importing VN Vanilla Diplomacy";
	auto agrCounter = 0;
	auto relCounter = 0;
	auto truCounter = 0;

	for (const auto& agreement: vanillaDiplomacyLoader.getAgreementEntries())
	{
		if (!isVanillaCountryAndLanded(agreement.getSourceTag()))
			continue;
		if (!isVanillaCountryAndLanded(agreement.getTargetTag()))
			continue;
		Agreement newAgreement;
		newAgreement.first = agreement.getSourceTag();
		newAgreement.second = agreement.getTargetTag();
		newAgreement.type = agreement.getAgreementType();
		agreements.push_back(newAgreement);
		++agrCounter;
	}

	for (const auto& relation: vanillaDiplomacyLoader.getRelationEntries())
	{
		if (!isVanillaCountryAndLanded(relation.getSourceTag()))
			continue;
		if (!isVanillaCountryAndLanded(relation.getTargetTag()))
			continue;
		auto& rel = countries.at(relation.getSourceTag())->getRelation(relation.getTargetTag());
		rel.setRelations(relation.getRelationValue());
		++relCounter;
	}

	for (const auto& truce: vanillaDiplomacyLoader.getTruceEntries())
	{
		if (!isVanillaCountryAndLanded(truce.getSourceTag()))
			continue;
		if (!isVanillaCountryAndLanded(truce.getTargetTag()))
			continue;
		countries.at(truce.getSourceTag())->addTruce(truce.getTargetTag(), truce.getDuration());
		++truCounter;
	}

	Log(LogLevel::Info) << "<> Imported " << agrCounter << " vanilla agreements, " << relCounter << " vanilla relations and " << truCounter
							  << " vanilla truces.";
}

bool V3::PoliticalManager::isVanillaCountryAndLanded(const std::string& tag) const
{
	if (!countries.contains(tag))
		return false;
	const auto& country = countries.at(tag);
	if (country->getSourceCountry())
		return false;
	if (country->getSubStates().empty())
		return false;
	return true;
}

void V3::PoliticalManager::injectDynamicCulturesIntoFormables(mappers::CultureMapper& cultureMapper,
	 const ClayManager& clayManager,
	 const EU4::CultureLoader& cultureLoader,
	 const EU4::ReligionLoader& religionLoader)
{
	Log(LogLevel::Info) << "-> Injecting dynamic cultures into formables.";
	auto counter = 0;
	const auto& related = cultureMapper.getRelatedCultures();

	// The difference between formables and releasables, is that formables never existed. No cores.

	for (const auto& country: countries | std::views::values)
	{
		if (!country->getSubStates().empty())
			continue; // only need dead people.
		if (!country->getUnownedCoreSubStates().empty())
			continue; // without cores.

		bool updated = false;
		auto data = country->getProcessedData();
		for (const auto& culture: country->getProcessedData().cultures)
		{
			if (!related.contains(culture))
				continue;
			for (const auto& relatedCulture: related.at(culture))
			{
				// We need its Vic3 equivalent, related stuff are eu4.
				const auto& cultureMatch = cultureMapper.cultureMatch(clayManager, cultureLoader, religionLoader, relatedCulture, "", "", "", false, false);
				// A culture nobody speaks anymore has no religion from the census, and Vic3 takes a country's religion from its
				// first culture, so it would leave the formable without one.
				const auto& definitions = cultureMapper.getV3CultureDefinitions();
				if (cultureMatch && definitions.contains(*cultureMatch) && !definitions.at(*cultureMatch).religion.empty())
				{
					data.cultures.insert(*cultureMatch);
				}
			}
			updated = true;
		}
		if (updated)
		{
			++counter;
			country->setProcessedData(data);
		}
	}
	Log(LogLevel::Info) << "<> Updated " << counter << " formable countries.";
}

void V3::PoliticalManager::expandReleasablesFootprint(const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Expanding Releasables footprint.";
	auto counter = 0;

	// For releasables that have cores on >60% state provinces, we want to release entire state, not just the provinces they owned.
	// Only reason for this is cleaner borders.

	for (const auto& country: countries | std::views::values)
	{
		bool expanded = false;
		// releasables own no states but have unowned cores somewhere.
		if (!country->getSubStates().empty() || country->getUnownedCoreSubStates().empty())
			continue;
		std::map<std::string, std::set<std::string>> stateProvinces;
		for (const auto& subState: country->getUnownedCoreSubStates())
		{
			if (!stateProvinces.contains(subState->getHomeStateName()))
				stateProvinces.emplace(subState->getHomeStateName(), std::set<std::string>{});
			auto stateProvinceIDs = subState->getProvinceIDs();
			stateProvinces.at(subState->getHomeStateName()).insert(stateProvinceIDs.begin(), stateProvinceIDs.end());
		}

		for (const auto& [stateName, provinces]: stateProvinces)
		{
			auto allProvinceIDs = clayManager.getStateProvinceIDs(stateName);
			if (static_cast<double>(provinces.size()) / static_cast<double>(allProvinceIDs.size()) > 0.6)
			{
				stateProvinces.at(stateName) = allProvinceIDs;
				expanded = true;
			}
		}
		for (const auto& provinces: stateProvinces | std::views::values)
			country->addUnownedProvinces(provinces);
		if (expanded)
			++counter;
	}
	Log(LogLevel::Info) << "<> Expanded " << counter << " releasables.";
}

void V3::PoliticalManager::alterReleasablesReligion()
{
	Log(LogLevel::Info) << "-> Altering Releasables state religions.";
	auto counter = 0;

	// Releasables are dead. We look at their core territories, make a census of their primary cultures' religions there,
	// and pick the dominant one.
	for (const auto& country: countries | std::views::values)
	{
		// releasables own no states but have unowned cores somewhere.
		if (!country->getSubStates().empty() || country->getUnownedCoreSubStates().empty())
			continue;

		// the census.
		const auto& stateCultures = country->getProcessedData().cultures;
		std::map<std::string, int> religionCounts;
		for (const auto& subState: country->getUnownedCoreSubStates())
			for (const auto& pop: subState->getSubStatePops().getPops())
				if (stateCultures.contains(pop.getCulture()) && !pop.getReligion().empty())
					religionCounts[pop.getReligion()] += pop.getSize();

		const auto sortedReligions = sortMap(religionCounts);
		if (sortedReligions.empty()) // possible with 0 pops, but bad. Not our problem, this is legitimate under "don't delete dead nations".
			continue;

		if (*sortedReligions.begin() == country->getProcessedData().religion)
			continue;

		country->setReligion(*sortedReligions.begin());
		++counter;
	}
	Log(LogLevel::Info) << "<> Updated religion for " << counter << " releasables.";
}

void V3::PoliticalManager::loadMajorFormables(const std::filesystem::path& filePath)
{
	majorFormablesLoader.loadMajorFormables(filePath);
}

void V3::PoliticalManager::alterMajorFormables()
{
	Log(LogLevel::Info) << "-> Altering Major Formables Requirements.";
	auto counter = 0;

	auto formables = majorFormablesLoader.getMajorFormables();
	for (auto& [tag, formable]: formables)
	{
		if (!countries.contains(tag))
			continue;
		const auto& cultures = countries.at(tag)->getProcessedData().cultures;
		bool altered = false;
		for (const auto& culture: cultures)
			if (!formable.getCultures().contains(culture))
			{
				altered = true;
				formable.addCulture(culture);
			}
		if (altered)
			++counter;
	}
	majorFormablesLoader.setFormables(formables);
	Log(LogLevel::Info) << "<> Altered " << counter << " major formables.";
}

void V3::PoliticalManager::loadIGIdeologiesMapperRules(const std::filesystem::path& filePath)
{
	igIdeologiesMapper.loadMappingRules(filePath);
}

void V3::PoliticalManager::alterIGIdeologies(const mappers::CultureMapper& cultureMapper,
	 const mappers::ReligionMapper& religionMapper,
	 const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Altering IG Ideologies.";
	auto counter = 0;
	for (const auto& country: countries | std::views::values)
	{
		const auto igMods = igIdeologiesMapper.getIGIdeologyMods(*country, cultureMapper, religionMapper, clayManager);
		if (!igMods.empty())
		{
			++counter;
			country->setIGIdeologyModifiers(igMods);
		}
	}
	Log(LogLevel::Info) << "<> " << counter << " countries had IGs altered.";
}

void V3::PoliticalManager::generateAIStrategies(const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Generating AI Strategies.";
	size_t counter = 0;

	for (const auto& country: countries | std::views::values)
	{
		if (!country->getSourceCountry() || country->getProcessedData().type == "decentralized" || country->getSubStates().empty())
			continue;

		country->setAdmStrategies(aiStrategyMapper.getAdmStrategies(*country, clayManager));
		country->setDipStrategies(aiStrategyMapper.getDipStrategies(*country, clayManager));
		country->setPolStrategies(aiStrategyMapper.getPolStrategies(*country, clayManager));

		counter += country->getProcessedData().admStrategies.size() + country->getProcessedData().dipStrategies.size() +
					  country->getProcessedData().polStrategies.size();
	}
	Log(LogLevel::Info) << "<> Generated a total of " << counter << " strategies.";
}

void V3::PoliticalManager::generateAISecretGoals(const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Generating AI Secret Goals.";
	auto counter = 0;

	std::vector<std::shared_ptr<Country>> neededCountries;

	for (const auto& country: countries | std::views::values)
	{
		if (!country->getSourceCountry() || country->getProcessedData().type == "decentralized" || country->getSubStates().empty())
			continue;
		neededCountries.emplace_back(country);
	}

	// O(n^2), but... no other way to do it.
	for (const auto& country: neededCountries)
		for (const auto& target: neededCountries)
		{
			if (country->getTag() == target->getTag())
				continue;
			if (const auto goal = aiSecretGoalMapper.matchSecretGoal(*country, *target, clayManager); goal)
			{
				country->addGoal(target->getTag(), *goal);
				++counter;
			}
		}

	Log(LogLevel::Info) << "<> Generated a total of " << counter << " secret goals.";
}

void V3::PoliticalManager::incorporateStates(const mappers::CultureMapper& cultureMapper, const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Incorporating States.";

	auto incorporated = 0;
	auto unIncorporated = 0;

	for (const auto& country: countries | std::views::values)
	{
		const auto capitalState = country->getProcessedData().capitalStateName;
		const auto capitalRegionName = clayManager.getParentRegionName(capitalState);

		for (const auto& subState: country->getSubStates())
		{
			// If the state is in same region as capital, incorporate.

			if (capitalRegionName)
			{
				const auto actualRegionName = clayManager.getParentRegionName(subState->getHomeStateName());
				if (*actualRegionName == *capitalRegionName)
				{
					subState->setIncorporated(true);
					++incorporated;
					continue;
				}
			}

			// Otherwise check if any of its homelands are not discriminated. If there's at least some accepted people (via homeland status), incorporate.

			bool match = false;
			for (const auto& culture: subState->getHomeState()->getHomelands())
			{
				if (!country->isCultureDiscriminated(culture, cultureMapper))
				{
					subState->setIncorporated(true);
					match = true;
					++incorporated;
					break;
				}
			}
			if (!match)
			{
				subState->setIncorporated(false);
				++unIncorporated;
			}
		}
	}

	Log(LogLevel::Info) << "<> Incorporated " << incorporated << " states, " << unIncorporated << " are unincorporated.";
}

bool V3::PoliticalManager::isTreatyPortSite(const SubState& subState)
{
	// A single-province state and a named port.
	if (subState.getProvinces().size() != 1 || !subState.getHomeState())
		return false;
	const auto& theProvince = subState.getProvinces().begin()->second;
	return theProvince && theProvince->isPort();
}

bool V3::PoliticalManager::bordersOwnLand(const Country& holder, const SubState& port, const ClayManager& clayManager)
{
	std::set<std::string> neighbors;
	for (const auto& provinceID: port.getProvinces() | std::views::keys)
		neighbors.merge(clayManager.getProvinceNeighbors(provinceID));

	return std::ranges::any_of(holder.getSubStates(), [&](const auto& subState) {
		return subState.get() != &port && std::ranges::any_of(subState->getProvinces() | std::views::keys, [&neighbors](const auto& provinceID) {
			return neighbors.contains(provinceID);
		});
	});
}

std::optional<std::string> V3::PoliticalManager::pickPortCeder(const Country& holder, const SubState& port)
{
	// Whoever holds most of the state around the port. Treaty ports open that country's market.
	std::shared_ptr<Country> ceder;
	size_t mostProvinces = 0;
	for (const auto& neighbor: port.getHomeState()->getSubStates())
	{
		const auto& owner = neighbor->getOwner();
		if (!owner || owner->getTag() == holder.getTag() || owner->getProcessedData().type == "decentralized")
			continue;
		if (neighbor->getProvinces().size() <= mostProvinces)
			continue;
		ceder = owner;
		mostProvinces = neighbor->getProvinces().size();
	}
	if (!ceder)
		return std::nullopt;
	return ceder->getTag();
}

void V3::PoliticalManager::designateTreatyPorts(const ClayManager& clayManager, const date& conversionDate)
{
	Log(LogLevel::Info) << "-> Designating Treaty Ports and Vacating Pops.";

	auto count = 0;

	for (const auto& country: countries | std::views::values)
	{
		const auto capitalRegionName = clayManager.getParentRegionName(country->getProcessedData().capitalStateName);

		for (const auto& subState: country->getSubStates())
		{
			// If the state is in same region as capital, skip!
			if (capitalRegionName && clayManager.getParentRegionName(subState->getHomeStateName()) == capitalRegionName)
				continue;

			if (!isTreatyPortSite(*subState))
				continue;
			// Vic3 kept the treaties of ports next to more of the holder's land, but didn't make those treaty ports.
			if (bordersOwnLand(*country, *subState, clayManager))
				continue;
			const auto ceder = pickPortCeder(*country, *subState);
			if (!ceder)
				continue;

			// Since 1.15 it takes a treaty with whoever the port was ceded by. The game ignores state_type = treaty_port.
			Agreement cession(*ceder, country->getTag(), "treaty_port", conversionDate);
			cession.state = subState->getHomeStateName();
			if (!treatyArticleLoader.isTreatyArticle(cession.type) || !addTreatyArticle(cession))
				continue;
			subState->setTreatyPort();
			subState->vacateTreatyPortPops();
			++count;
			Log(LogLevel::Debug) << country->getTag() << " holds a treaty port in " << cession.state << ", ceded by " << *ceder << ".";
		}
	}

	Log(LogLevel::Info) << "<> Designated " << count << " treaty ports.";
}

void V3::PoliticalManager::distributeColonialClaims(const ClayManager& clayManager)
{
	Log(LogLevel::Info) << "-> Distributing Colonial Claims.";
	auto colonialCounter = 0;
	auto destinyCounter = 0;

	// sort all states with decentralized nations in them into a registry.
	std::map<std::string, std::vector<std::shared_ptr<SubState>>> colonizableStates;
	// And also all substates in a colonial region regardless of ownership.
	std::map<std::string, std::vector<std::shared_ptr<SubState>>> manifestDestinyRegions;

	for (const auto& [stateName, state]: clayManager.getStates())
	{
		for (const auto& subState: state->getSubStates())
		{
			if (subState->getOwner()->getProcessedData().type == "decentralized")
			{

				if (!colonizableStates.contains(stateName))
					colonizableStates.emplace(stateName, std::vector<std::shared_ptr<SubState>>{});
				colonizableStates.at(stateName).emplace_back(subState);
			}

			if (const auto& regionName = clayManager.getParentRegionName(subState->getHomeStateName()); regionName)
			{
				if (!manifestDestinyRegions.contains(*regionName))
					manifestDestinyRegions.emplace(*regionName, std::vector<std::shared_ptr<SubState>>{});
				manifestDestinyRegions.at(*regionName).emplace_back(subState);
			}
		}
	}

	// Now, for all countries, that are colonial, if they have a state (presence) in one of these states, claim all the uncolonized substates in the region.
	// Also, for capital location, claim all substates in capital region.

	for (const auto& country: countries | std::views::values)
	{
		if (country->getProcessedData().type == "colonial") // this affects both indeps and deps, no worries.
		{
			std::set<std::string> statesToClaim;
			for (const auto& subState: country->getSubStates())
				statesToClaim.emplace(subState->getHomeStateName());

			const auto& capitalRegion = clayManager.getParentRegionName(country->getProcessedData().capitalStateName);

			// now for all subStates in that state, that contain uncolonized clay (in the registry above), file a claim.

			for (const auto& stateName: statesToClaim)
			{
				if (colonizableStates.contains(stateName))
				{
					for (const auto& subState: colonizableStates.at(stateName))
					{
						subState->addClaim(country->getTag());
						++colonialCounter;
					}
				}

				if (const auto& regionName = clayManager.getParentRegionName(stateName); regionName)
				{
					if (capitalRegion && *regionName == *capitalRegion)
					{
						for (const auto& subState: manifestDestinyRegions.at(*regionName))
						{
							subState->addClaim(country->getTag());
							++destinyCounter;
						}
					}
				}
			}
		}
	}

	Log(LogLevel::Info) << "<> Distributed " << colonialCounter << " colonial claims and " << destinyCounter << " manifest destiny claims.";
}
