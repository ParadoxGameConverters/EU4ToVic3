#ifndef BUILDING_COST
#define BUILDING_COST
#include "ConvenientParser.h"

namespace EU4
{
class BuildingCost: commonItems::convenientParser
{
  public:
	explicit BuildingCost(std::istream& theStream);

	[[nodiscard]] auto getCost() const { return cost; }
	[[nodiscard]] auto isManufactory() const { return manufactory; }

  private:
	void registerKeys();

	double cost = 0;
	bool manufactory = false;
};
} // namespace EU4

#endif // EU4