#ifndef EU4_COLONIAL_REGION_H
#define EU4_COLONIAL_REGION_H
#include "Parser.h"
#include <set>

namespace EU4
{
class ColonialRegion: commonItems::parser
{
  public:
	explicit ColonialRegion(std::istream& theStream);

	[[nodiscard]] const auto& getProvinces() const { return provinces; }
	[[nodiscard]] const auto& getNameKeys() const { return nameKeys; }

  private:
	void registerKeys();

	std::vector<int> provinces;
	std::set<std::string> nameKeys;
};
} // namespace EU4

#endif // EU4_COLONIAL_REGION_H