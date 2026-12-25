#ifndef EU4_AGREEMENT_H
#define EU4_AGREEMENT_H
#include "Date.h"
#include "Parser.h"

namespace EU4
{
class EU4Agreement: commonItems::parser
{
  public:
	EU4Agreement() = default;
	explicit EU4Agreement(std::istream& theStream);

	void setAgreementType(const std::string& _type) { agreementType = _type; }
	void setOriginTag(const std::string& tag) { originTag = tag; }
	void setTargetTag(const std::string& tag) { targetTag = tag; }
	void setDependency() { dependency = true; }

	[[nodiscard]] const auto& getAgreementType() const { return agreementType; }
	[[nodiscard]] const auto& getOriginTag() const { return originTag; }
	[[nodiscard]] const auto& getTargetTag() const { return targetTag; }
	[[nodiscard]] auto isDependency() const { return dependency; } // origin is the overlord, target the subject.
	[[nodiscard]] const auto& getStartDate() const { return startDate; }
	[[nodiscard]] const auto& getEndDate() const { return endDate; }

  private:
	void registerKeys();

	std::string agreementType;
	std::string originTag;
	std::string targetTag;
	bool dependency = false;
	date startDate;
	date endDate;
};
} // namespace EU4

#endif // EU4_AGREEMENT_H