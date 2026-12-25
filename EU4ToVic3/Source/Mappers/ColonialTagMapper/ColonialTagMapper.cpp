#include "ColonialTagMapper.h"
#include "ClayManager/ClayManager.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "PoliticalManager/Country/Country.h"
#include <ranges>

void mappers::ColonialTagMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Loading colonial tag mapping rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << colonialTagMappings.size() << " colonial tag rules loaded.";
}

void mappers::ColonialTagMapper::registerKeys()
{
	registerKeyword("link", [this](std::istream& theStream) {
		const auto mapping = ColonialTagMapping(theStream);
		knownColonialTags.emplace(mapping.getTag());
		colonialTagMappings.emplace_back(mapping);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::optional<std::string> mappers::ColonialTagMapper::matchColonialTag(const V3::Country& country,
	 const ColonialRegionMapper& colonialRegionMapper,
	 const V3::ClayManager& clayManager) const
{
	// Don't replace tags which are already defined as colonial tags!
	// We got those through name or tag matches so leave them as they are!
	if (knownColonialTags.contains(country.getTag()))
		return std::nullopt;

	const auto& candidates = getColonialTagCandidates(country, colonialRegionMapper, clayManager);
	if (candidates.empty())
		return std::nullopt;
	return candidates.front();
}

std::vector<std::string> mappers::ColonialTagMapper::getColonialTagCandidates(const V3::Country& country,
	 const ColonialRegionMapper& colonialRegionMapper,
	 const V3::ClayManager& clayManager) const
{
	std::vector<std::string> candidates;
	if (knownColonialTags.contains(country.getTag()))
		return candidates;

	for (const auto& mapping: colonialTagMappings)
		if (const auto& match = mapping.matchColonialTag(country, colonialRegionMapper, clayManager); match)
			addCandidate(candidates, *match);
	for (const auto& mapping: colonialTagMappings)
		if (const auto& match = mapping.matchColonialTagByLand(country, clayManager); match)
			addCandidate(candidates, *match);
	return candidates;
}

void mappers::ColonialTagMapper::addCandidate(std::vector<std::string>& candidates, const std::string& candidate)
{
	if (std::ranges::find(candidates, candidate) == candidates.end())
		candidates.emplace_back(candidate);
}
