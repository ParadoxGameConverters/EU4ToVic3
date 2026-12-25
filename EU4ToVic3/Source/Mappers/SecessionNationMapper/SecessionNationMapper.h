#ifndef SECESSION_NATION_MAPPER_H
#define SECESSION_NATION_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <set>
#include <string>
#include <string_view>

/* secession_nations.txt: where the nations we found for secessions are recognized. Everywhere else they are unrecognized, never
 * decentralized: whoever just broke away is no tribe. From the file:
 *		recognized = { europe_strategic_regions }
 * Regions are strategic region files, strategic regions or states.
 */

namespace V3
{
class ClayManager;
}
namespace mappers
{
class SecessionNationMapper: commonItems::parser
{
  public:
	SecessionNationMapper() = default;
	void loadSecessionNations(const std::filesystem::path& filePath);
	void loadSecessionNations(std::istream& theStream);

	[[nodiscard]] const auto& getRecognizedRegions() const { return recognizedRegions; }

	[[nodiscard]] std::string_view getType(const V3::ClayManager& clayManager, const std::string& state) const;

  private:
	void registerKeys();

	std::set<std::string> recognizedRegions;
};
} // namespace mappers

#endif // SECESSION_NATION_MAPPER_H
