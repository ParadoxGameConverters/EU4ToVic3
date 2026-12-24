#ifndef TREATY_H
#define TREATY_H
#include "Date.h"
#include <set>
#include <string>
#include <vector>

/* Vic3 1.15 treaties (common/history/treaties). Alliances, defensive pacts, guarantees and military access are no longer diplomatic pacts,
 * but articles of a treaty between two countries:
 *		create_treaty = {
 *			first_country = c:RUS second_country = c:AUS
 *			is_draft = no entered_into_force_on = 1815.10.26 binding_period = { years = 35 }
 *			articles_to_create = { { article = defensive_pact } { article = guarantee_independence source_country = c:AUS target_country = c:SIC } }
 *		}
 * Mutual articles bind both sides and have no source or target. Directed ones go from source to target. We give treaties no name, the
 * game's dynamic_treaty_names will come up with one.
 */

namespace V3
{
struct TreatyArticle
{
	std::string article;
	std::string source; // directed articles only
	std::string target;
	std::string state; // the state region a treaty_port is in. The article names the source's part of it, as vanilla's do.

	bool operator==(const TreatyArticle&) const = default;
};

struct Treaty
{
	std::string first;
	std::string second;
	date start_date;
	int bindingYears = 0;
	std::vector<TreatyArticle> articles;
	std::set<std::string> dlcFeatures; // if any article needs DLC, the treaty is only created with any one of these present.
};
} // namespace V3

#endif // TREATY_H
