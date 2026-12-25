#ifndef SUBJECT_TYPE_LOADER_H
#define SUBJECT_TYPE_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <set>

/* Vic3's subject types (common/subject_types), by the name of their pact: subject_type_puppet is the puppet of history's
 * create_diplomatic_pact = { type = puppet }.
 */

namespace V3
{
class SubjectTypeLoader: commonItems::parser
{
  public:
	SubjectTypeLoader() = default;
	void loadSubjectTypes(const commonItems::ModFilesystem& modFS);
	void loadSubjectTypes(std::istream& theStream);

	[[nodiscard]] const auto& getSubjectTypes() const { return subjectTypes; }
	[[nodiscard]] bool isSubjectType(const std::string& type) const { return subjectTypes.contains(type); }

  private:
	void registerKeys();

	std::set<std::string> subjectTypes;
};
} // namespace V3

#endif // SUBJECT_TYPE_LOADER_H
