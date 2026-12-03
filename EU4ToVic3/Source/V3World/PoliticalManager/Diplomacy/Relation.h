#ifndef RELATION_H
#define RELATION_H
#include "CountryManager/CountryRelations/EU4Relations.h"
#include <algorithm>

namespace V3
{
class Relation
{
  public:
	Relation(std::string _target): target(std::move(_target)) {}
	Relation(std::string _target, const EU4::EU4RelationDetails& oldRelations): target(std::move(_target)), relations(oldRelations.getRelations()) {}

	void setLevel(int lvl);
	// Vic3 relations run from -100 to 100. Mutual EU4 rivals would otherwise stack to -200.
	void setRelations(int value) { relations = std::clamp(value, -100, 100); }
	void increaseRelations(int value) { relations = std::clamp(relations + value, -100, 100); }

	[[nodiscard]] const auto& getTarget() const { return target; }
	[[nodiscard]] auto getRelations() const { return relations; }

  private:
	std::string target;
	int relations = 0;
};
} // namespace V3

#endif // RELATIONS_H