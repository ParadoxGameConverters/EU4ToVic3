#include "SkillMapping.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"
#include <algorithm>
#include <numeric>

mappers::SkillMapping::SkillMapping(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::SkillMapping::registerKeys()
{
	registerKeyword("sum", [this](std::istream& theStream) {
		sum = commonItems::getInt(theStream);
	});
	registerKeyword("prim", [this](std::istream& theStream) {
		primary = commonItems::getString(theStream);
	});
	registerKeyword("trait", [this](std::istream& theStream) {
		trait = commonItems::getString(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::optional<std::string> mappers::SkillMapping::matchTrait(const std::vector<int>& stats) const
{
	if (std::accumulate(stats.begin(), stats.end(), 0) < sum)
		return std::nullopt;
	if (primary && !primaryIsHighest(stats, *primary))
		return std::nullopt;
	return trait;
}

bool mappers::SkillMapping::primaryIsHighest(const std::vector<int>& stats, const std::string& primary)
{
	// Rulers have adm, dip and mil, generals and admirals fir, sho, man and sie, in that order. The primary one must beat all others outright.
	static const std::vector<std::string> rulerSkills = {"adm", "dip", "mil"};
	static const std::vector<std::string> leaderSkills = {"fir", "sho", "man", "sie"};
	for (const auto& skillNames: {rulerSkills, leaderSkills})
	{
		const auto& primaryItr = std::ranges::find(skillNames, primary);
		if (primaryItr == skillNames.end() || stats.size() != skillNames.size())
			continue;

		const auto primaryStat = stats[std::distance(skillNames.begin(), primaryItr)];
		return std::ranges::count_if(stats, [primaryStat](const int stat) {
			return stat >= primaryStat;
		}) == 1;
	}
	return false;
}
