#ifndef AI_SECRET_GOAL_MAPPING_H
#define AI_SECRET_GOAL_MAPPING_H
#include "Parser.h"

namespace V3
{
class ClayManager;
class Country;
} // namespace V3

namespace mappers
{
class AISecretGoalMapping: commonItems::parser
{
  public:
	AISecretGoalMapping() = default;
	explicit AISecretGoalMapping(std::istream& theStream);

	[[nodiscard]] bool matchGoal(const V3::Country& country, const V3::Country& target, const V3::ClayManager& clayManager) const;

  private:
	void registerKeys();

	[[nodiscard]] static bool capitalMatches(const V3::Country& country, const std::optional<std::string>& region, const V3::ClayManager& clayManager);
	[[nodiscard]] bool capitalSuperRegionsMatch(const V3::Country& country, const V3::Country& target, const V3::ClayManager& clayManager) const;
	[[nodiscard]] bool rankDifferenceMatches(const V3::Country& country, const V3::Country& target) const;
	[[nodiscard]] static std::optional<int> getRankDifference(const V3::Country& country, const V3::Country& target);
	[[nodiscard]] static bool overlordMatches(const V3::Country& overlord, const V3::Country& subject, const std::optional<bool>& wanted);
	[[nodiscard]] bool rivalMatches(const V3::Country& country, const V3::Country& target) const;
	[[nodiscard]] static bool greatPowerMatches(const V3::Country& country, const std::optional<bool>& wanted);
	[[nodiscard]] bool claimsMatch(const V3::Country& country, const V3::Country& target) const;
	[[nodiscard]] static bool isClaimedBy(const V3::Country& target, const std::string& claimant);
	[[nodiscard]] static bool isClaimedByAny(const V3::Country& target, const std::set<std::string>& claimants);
	[[nodiscard]] bool governmentFormMatches(const V3::Country& country, const V3::Country& target) const;
	[[nodiscard]] static std::optional<std::string> getGovernmentForm(const V3::Country& country);

	std::optional<std::string> capital;
	std::optional<std::string> targetCapital;
	std::optional<bool> targetCapitalDiffRegion;
	std::optional<int> targetRankLEQ;
	std::optional<int> targetRankGEQ;
	std::optional<bool> targetSubject;
	std::optional<bool> targetOverlord;
	std::optional<bool> targetRival;
	std::optional<bool> targetGP;
	std::optional<bool> gp;
	std::optional<bool> targetIsClaimed;
	std::optional<bool> targetIsClaimedByRival;
	std::optional<bool> govFormDiff;
};
} // namespace mappers

#endif // AI_SECRET_GOAL_MAPPING_H