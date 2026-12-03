#ifndef TRAIT_DEF_H
#define TRAIT_DEF_H
#include <string>

namespace mappers
{
struct TraitDef
{
	std::string name;
	bool isHeritage = false;
	bool isLanguage = false;
	bool isTradition = false;
	std::string traitGroup; // heritage_group_south_asian and the like.
};
} // namespace mappers

#endif // TRAIT_DEF_H
