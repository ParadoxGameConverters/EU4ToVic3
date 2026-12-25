#ifndef OUT_COMMON_COUNTRIES_H
#define OUT_COMMON_COUNTRIES_H
#include "Loaders/MajorFormablesLoader/MajorFormablesEntry.h"
#include "PoliticalManager/Country/Country.h"

namespace OUT
{
// Single country blocks, exposed for tests.
void outCommonCountry(std::ostream& output, const V3::Country& country);
void outHistoryCountry(std::ostream& output, const V3::Country& country);
void outStartingLiteracy(std::ostream& output, const V3::Country& country);
void outColonialRenameDecision(std::ostream& output, const std::string& tag, const std::string& colonialTag);

void exportCommonCountries(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries);
void exportHistoryCountries(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries);
void exportHistoryPopulations(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries);
void exportStartingLiteracies(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries);
void exportReleasables(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries);
void exportMajorFormables(const std::filesystem::path& outputName, const std::map<std::string, V3::MajorFormablesEntry>& formables);
void exportColonialRenameDecisions(const std::filesystem::path& outputName, const std::map<std::string, std::string>& colonialRenames);

} // namespace OUT

#endif // OUT_COMMON_COUNTRIES_H