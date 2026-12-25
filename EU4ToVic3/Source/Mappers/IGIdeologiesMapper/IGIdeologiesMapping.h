#ifndef IG_IDEOLOGIES_MAPPING_H
#define IG_IDEOLOGIES_MAPPING_H
#include "Parser.h"

namespace EU4
{
class Country;
} // namespace EU4

namespace V3
{
class Country;
class ClayManager;
} // namespace V3

namespace mappers
{
class CultureMapper;
class ReligionMapper;
struct IGIdeologyMod
{
	std::set<std::string> addedIdeologies;
	std::set<std::string> removedIdeologies;
};
class IGIdeologiesMapping: commonItems::parser
{
  public:
	IGIdeologiesMapping() = default;
	explicit IGIdeologiesMapping(std::istream& theStream);

	[[nodiscard]] std::map<std::string, IGIdeologyMod> alterIdeologyMods(const std::map<std::string, IGIdeologyMod>& incMods,
		 const V3::Country& country,
		 const CultureMapper& cultureMapper,
		 const ReligionMapper& religionMapper,
		 const V3::ClayManager& clayManager) const;

  private:
	void registerKeys();

	[[nodiscard]] bool matchCountry(const V3::Country& country,
		 const CultureMapper& cultureMapper,
		 const ReligionMapper& religionMapper,
		 const V3::ClayManager& clayManager) const;
	[[nodiscard]] bool cultureTraitsMatch(const V3::Country& country, const CultureMapper& cultureMapper) const;
	[[nodiscard]] bool religionTraitsMatch(const V3::Country& country, const ReligionMapper& religionMapper) const;
	[[nodiscard]] bool eu4ReligionAndGovernmentMatch(const EU4::Country& srcCountry) const;
	[[nodiscard]] bool standingMatches(const EU4::Country& srcCountry) const;
	[[nodiscard]] bool capitalMatches(const V3::Country& country, const V3::ClayManager& clayManager) const;
	[[nodiscard]] bool lawsMatch(const V3::Country& country) const;

	std::set<std::string> heritageTraits;
	std::set<std::string> languageTraits;
	std::set<std::string> traditionTraits;
	std::set<std::string> religionTraits;
	std::set<std::string> eu4Religions;
	std::set<std::string> eu4Govs;
	std::set<std::string> eu4Ideas;
	std::set<std::string> eu4Reforms;
	std::set<std::string> capitals;
	std::set<std::string> laws;
	std::optional<bool> colony;
	std::optional<bool> emperorOfChina;
	std::optional<bool> HREmperor;
	std::map<std::string, IGIdeologyMod> IGIdeologyMods; // ig, added and removed ideologies.
};
} // namespace mappers

#endif // IG_IDEOLOGIES_MAPPING_H
