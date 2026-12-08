#ifndef OUT_LOCALIZATIONS_H
#define OUT_LOCALIZATIONS_H
#include "CultureMapper/CultureDefinitionLoader/CultureDef.h"
#include "PoliticalManager/Country/Country.h"
#include "PoliticalManager/Diplomacy/PowerBloc.h"
#include "ReligionMapper/ReligionDefinitionLoader/ReligionDef.h"

namespace OUT
{
void exportCountryNamesAdjectivesAndFlavor(const std::filesystem::path& outputName,
	 const std::map<std::string, std::shared_ptr<V3::Country>>& countries,
	 const V3::LocalizationLoader& knownLocs);
void exportReligionLocs(const std::filesystem::path& outputName,
	 const std::map<std::string, mappers::ReligionDef>& religions,
	 const V3::LocalizationLoader& knownLocs);
void exportCultureLocs(const std::filesystem::path& outputName,
	 const std::map<std::string, mappers::CultureDef>& cultures,
	 const V3::LocalizationLoader& knownLocs);
void exportCharacterLocs(const std::filesystem::path& outputName,
	 const std::map<std::string, std::shared_ptr<V3::Country>>& countries,
	 const V3::LocalizationLoader& knownLocs);
void exportPowerBlocLocs(const std::filesystem::path& outputName, const std::vector<V3::PowerBloc>& powerBlocs);
void exportColonialRenameLocs(const std::filesystem::path& outputName, const std::map<std::string, std::string>& colonialRenames);

} // namespace OUT

#endif // OUT_LOCALIZATIONS_H