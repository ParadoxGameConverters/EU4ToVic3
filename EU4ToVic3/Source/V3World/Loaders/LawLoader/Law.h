#ifndef LAW_H
#define LAW_H
#include <map>
#include <set>
#include <string>

namespace V3
{
struct Law
{
	std::string name;
	std::string group;
	std::string institution;
	std::string parent; // a flavor of another law (law_caesaropapism of law_state_religion), sharing its stances.
	int progressiveness = 0;
	double bureaucracyCostMult = 0;
	double workingAdultRatioAdd = 0;
	std::set<std::string> requiredTechs;
	std::set<std::string> requiredLaws;	  // unlocking_laws, any of them will do.
	std::set<std::string> requiredLawsOr; // requires_law_or, any of them will do. Vic3 1.15 has both.
	std::set<std::string> blockingLaws;
	std::map<std::string, int> maxBuildingLevels;
};
} // namespace V3
#endif // LAW_H