#ifndef NAME_LIST_MAPPING_H
#define NAME_LIST_MAPPING_H
#include "Parser.h"
#include <vector>

namespace mappers
{
class NameListMapping: commonItems::parser
{
  public:
	explicit NameListMapping(std::istream& theStream);

	[[nodiscard]] const auto& getCulture() const { return culture; }
	[[nodiscard]] const auto& getCultureGroup() const { return cultureGroup; }
	[[nodiscard]] const auto& getNamePools() const { return namePools; }
	[[nodiscard]] const auto& getVic3Cultures() const { return vic3Cultures; }

  private:
	void registerkeys();

	std::string culture;
	std::string cultureGroup;
	// More than one means we merge them.
	std::vector<std::string> namePools;
	std::vector<std::string> vic3Cultures;
};
} // namespace mappers

#endif // NAME_LIST_MAPPING_H