#include "LawMapper.h"
#include "CommonRegexes.h"
#include "CountryManager/EU4Country.h"
#include "LawGroup.h"
#include "Log.h"
#include "PoliticalManager/Country/Country.h"
#include <algorithm>
#include <ranges>

namespace
{
std::vector<std::string> sortLaws(const std::map<std::string, std::pair<double, double>>& theMap)
{
	std::vector<std::string> sorted;

	std::vector<std::pair<std::string, std::pair<double, double>>> pairs;
	for (const auto& theElement: theMap)
		pairs.emplace_back(theElement);

	std::sort(pairs.begin(),
		 pairs.end(),
		 [=](const std::pair<std::string, std::pair<double, double>>& a, const std::pair<std::string, std::pair<double, double>>& b) {
			 if (a.second.first > b.second.first)
				 return true;
			 if (b.second.first > a.second.first)
				 return false;
			 // A draw goes to the less progressive law. We used to go the other way, and our countries ended up with laws they couldn't afford.
			 return a.second.second < b.second.second;
		 });

	for (const auto& key: pairs | std::views::keys)
		sorted.emplace_back(key);

	return sorted;
}
} // namespace


void mappers::LawMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Loading Law Mapping Rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << lawGroups.size() << " law groups loaded.";
}

void mappers::LawMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::LawMapper::registerKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& lawGroupName, std::istream& theStream) {
		lawGroups.emplace(lawGroupName, LawGroup(theStream).getLaws());
	});
}

std::optional<std::string> mappers::LawMapper::grantLawFromGroup(const std::string& lawGroup, const V3::Country& country) const
{
	if (!lawGroups.contains(lawGroup) || !country.getSourceCountry() || country.getSourceCountry()->getGovernment().empty())
		return std::nullopt;

	// prep all needed.
	const auto& form = country.getSourceCountry()->getGovernment();
	const auto& ideas = country.getSourceCountry()->getNationalIdeas();
	const auto& reforms = country.getSourceCountry()->getReforms();
	const auto& existingLaws = country.getProcessedData().laws;
	const auto& existingTechs = country.getProcessedData().techs;

	std::map<std::string, std::pair<double, double>> lawScores; // how strong selections are these laws. Law -> pair<score, progressiveness>.
	std::set<std::string> nonBlockedLaws;								// these laws are *not* a match but are not blocked. Used for fallbacks.

	// Roll through all laws and look for all matches - how well they fit.
	for (const auto& [lawName, lawMapping]: lawGroups.at(lawGroup))
	{
		// do we already have a law from this group? If so bail on everything!
		if (existingLaws.contains(lawName))
			return std::nullopt;

		if (!laws.contains(lawName))
		{
			Log(LogLevel::Warning) << "We're trying to map to law: " << lawName << " that has no definition! Skipping.";
			continue;
		}

		if (lawMapping.isAlwaysFor(country.getProcessedData().type) && !isLawBlocked(lawName, existingLaws, existingTechs))
			return lawName;

		const auto score = lawMapping.getScore(form, ideas, reforms);
		if (score > 0) // can't place laws with 0 score since they may be nominally incompatible with our country (monarchy instead of republic etc).
			lawScores.emplace(lawName, std::pair{score, laws.at(lawName).progressiveness});
		else if (score == 0.0 && !isLawBlocked(lawName, existingLaws, existingTechs))
			nonBlockedLaws.emplace(lawName); // we can use these is push comes to shove.
	}

	// then sort the lawScores, highest match first.
	const auto sortedLaws = sortLaws(lawScores);

	// iterating through these, go to first law that doesn't block and return that.
	for (const auto& lawName: sortedLaws)
	{
		if (isLawBlocked(lawName, existingLaws, existingTechs))
			continue;

		// we found a match.
		return lawName;
	}

	// failing all, well, look to "unselections" - laws that don't match at all but that aren't technically forbidden.
	// We used to pick the most progressive one. Too-progressive laws are what drove our countries into bankruptcy, with institutions
	// they couldn't pay for and industry their pops couldn't staff, so we pick the cheapest one instead: one that needs no institution
	// if at all possible, and the least progressive of those. No worries at picking ancient laws (slave trade and such) since law_map.txt
	// lists them only where they belong, and only listed laws are ever considered.
	if (const auto& cheapest = pickCheapestLaw(nonBlockedLaws); cheapest)
		return cheapest;

	Log(LogLevel::Debug) << "Zero law matches for " << country.getTag() << " in group: " << lawGroup;
	return std::nullopt;
}

void mappers::LawMapper::freeTheSerfs(V3::Country& country) const
{
	// In vanilla serfs belong to traditionalists. Everyone else has at least tenant farmers.
	const auto& data = country.getProcessedData();
	if (!data.laws.contains("law_serfdom") || data.laws.contains("law_traditionalism"))
		return;
	country.removeLaw("law_serfdom");
	country.addLaw("law_tenant_farmers");

	// Serfdom ruled out Interventionism and Laissez-Faire. Now that it's gone, let the country pick its economy again.
	if (!lawGroups.contains("lawgroup_economic_system"))
		return;
	for (const auto& lawName: lawGroups.at("lawgroup_economic_system") | std::views::keys)
		country.removeLaw(lawName);
	if (const auto law = grantLawFromGroup("lawgroup_economic_system", country); law)
		country.addLaw(*law);
}

bool mappers::LawMapper::isLawBlocked(const std::string& lawName, const std::set<std::string>& existingLaws, const std::set<std::string>& existingTechs) const
{
	const auto& law = laws.at(lawName);

	// Blocking works both ways in Vic3: Public Schools disallow State Religion, so a country with Public Schools can't
	// take State Religion either, even though State Religion's own definition doesn't mention schools.
	for (const auto& existingLaw: existingLaws)
	{
		if (law.blockingLaws.contains(existingLaw))
			return true;
		if (laws.contains(existingLaw) && laws.at(existingLaw).blockingLaws.contains(lawName))
			return true;
	}

	// unlocking_laws from our own group are about enacting a law in-game (legacy slavery only comes after the slave trade). At game start
	// we set laws, we don't enact them, and a group holds one law only, so those can never be met and don't count. We never
	// handed out legacy slavery because of this.
	std::set<std::string> requiredLaws;
	for (const auto& requiredLaw: law.requiredLaws)
		if (!laws.contains(requiredLaw) || laws.at(requiredLaw).group != law.group)
			requiredLaws.emplace(requiredLaw);
	if (!requiredLaws.empty())
	{
		const bool match = std::ranges::any_of(requiredLaws.begin(), requiredLaws.end(), [existingLaws](const auto& law) {
			return existingLaws.contains(law);
		});
		if (!match)
			return true;
	}

	if (!law.requiredLawsOr.empty())
	{
		const bool match = std::ranges::any_of(law.requiredLawsOr.begin(), law.requiredLawsOr.end(), [existingLaws](const auto& law) {
			return existingLaws.contains(law);
		});
		if (!match)
			return true;
	}

	if (!law.requiredTechs.empty())
	{
		const bool match = std::ranges::any_of(law.requiredTechs.begin(), law.requiredTechs.end(), [existingTechs](const auto& tech) {
			return existingTechs.contains(tech);
		});
		if (!match)
			return true;
	}

	return false;
}

std::optional<std::string> mappers::LawMapper::pickCheapestLaw(const std::set<std::string>& nonBlockedLaws) const
{
	std::optional<std::string> cheapest;
	for (const auto& lawName: nonBlockedLaws)
	{
		if (!cheapest)
		{
			cheapest = lawName;
			continue;
		}
		const auto& law = laws.at(lawName);
		const auto& best = laws.at(*cheapest);
		const auto lawCosts = !law.institution.empty();
		const auto bestCosts = !best.institution.empty();
		if (lawCosts != bestCosts)
		{
			if (!lawCosts)
				cheapest = lawName;
			continue;
		}
		if (law.progressiveness < best.progressiveness)
			cheapest = lawName;
	}
	return cheapest;
}
